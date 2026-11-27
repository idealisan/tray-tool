#define NOMINMAX
#include <windows.h>
#include <shellapi.h>
#include <shlobj.h>
#include <objbase.h>

#include <algorithm>
#include <string>
#include <vector>

#include "Config.h"
#include "FolderCache.h"
#include "MenuBuilder.h"
#include "SettingsDialog.h"
#include "ShellMenu.h"

#pragma comment(lib, "User32.lib")
#pragma comment(lib, "Shell32.lib")
#pragma comment(lib, "Ole32.lib")

namespace
{
    constexpr UINT WM_TRAYICON = WM_APP + 1;

    constexpr UINT IDM_SETTINGS = 9001;
    constexpr UINT IDM_EXIT = 9002;

    HINSTANCE g_hInst = nullptr;
    HWND g_hwnd = nullptr;
    HICON g_trayIcon = nullptr;
    bool g_ownsTrayIcon = false;
    bool g_menuActive = false;
    bool g_shellMenuActive = false;
    HHOOK g_wheelHook = nullptr;

    std::vector<std::wstring> g_folders;

    // 原生菜单的模态循环不会自动处理鼠标滚轮。这里用线程级 WH_GETMESSAGE
    // 钩子把 WM_MOUSEWHEEL 转成等效的方向键消息，菜单即可滚动。
    LRESULT CALLBACK WheelHookProc(int code, WPARAM wParam, LPARAM lParam)
    {
        if (code >= 0 && wParam == HC_ACTION && g_menuActive)
        {
            auto* msg = reinterpret_cast<MSG*>(lParam);
            if (msg->message == WM_MOUSEWHEEL)
            {
                const int delta = GET_WHEEL_DELTA_WPARAM(msg->wParam);
                if (delta != 0)
                {
                    const WPARAM key = delta > 0 ? VK_UP : VK_DOWN;
                    const int clicks = std::min(std::abs(delta) / WHEEL_DELTA, 3);
                    for (int i = 0; i < std::max(clicks, 1); ++i)
                    {
                        PostMessage(msg->hwnd, WM_KEYDOWN, key, 0);
                        PostMessage(msg->hwnd, WM_KEYUP, key, 0);
                    }
                }
                return 1; // 吞掉滚轮消息，避免菜单同时滚动其它窗口
            }
        }
        return CallNextHookEx(g_wheelHook, code, wParam, lParam);
    }

    void InstallWheelHook()
    {
        if (!g_wheelHook)
            g_wheelHook = SetWindowsHookExW(WH_GETMESSAGE, WheelHookProc, nullptr,
                                            GetCurrentThreadId());
    }

    void RemoveWheelHook()
    {
        if (g_wheelHook)
        {
            UnhookWindowsHookEx(g_wheelHook);
            g_wheelHook = nullptr;
        }
    }

    NOTIFYICONDATAW MakeTrayData()
    {
        NOTIFYICONDATAW data{};
        data.cbSize = sizeof(data);
        data.hWnd = g_hwnd;
        data.uID = 1;
        return data;
    }

    void AddTrayIcon()
    {
        SHSTOCKICONINFO info{};
        info.cbSize = sizeof(info);
        if (SUCCEEDED(SHGetStockIconInfo(SIID_FOLDER, SHGSI_ICON | SHGSI_SMALLICON, &info)))
        {
            g_trayIcon = info.hIcon;
            g_ownsTrayIcon = true;
        }
        else
        {
            g_trayIcon = LoadIconW(nullptr, IDI_APPLICATION);
            g_ownsTrayIcon = false;
        }

        NOTIFYICONDATAW data = MakeTrayData();
        data.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
        data.uCallbackMessage = WM_TRAYICON;
        data.hIcon = g_trayIcon;
        wcscpy_s(data.szTip, L"文件夹快捷入口");
        Shell_NotifyIconW(NIM_ADD, &data);
    }

    void RemoveTrayIcon()
    {
        NOTIFYICONDATAW data = MakeTrayData();
        Shell_NotifyIconW(NIM_DELETE, &data);

        if (g_ownsTrayIcon && g_trayIcon)
            DestroyIcon(g_trayIcon);
        g_trayIcon = nullptr;
    }

    void OpenSettings()
    {
        std::vector<std::wstring> folders = g_folders;
        if (SettingsDialog::Show(g_hwnd, g_hInst, folders))
        {
            g_folders = folders;
            Config::SaveFolders(g_folders);
            FolderCache::SetFolders(g_folders); // 立即触发后台重建缓存
        }
    }

    void DispatchCommand(UINT id)
    {
        switch (id)
        {
        case IDM_SETTINGS:
            OpenSettings();
            return;

        case IDM_EXIT:
            PostQuitMessage(0);
            return;

        default:
            break;
        }

        if (const MenuBuilder::Item* item = MenuBuilder::Find(id))
            ShellMenu::Open(g_hwnd, item->path);
    }

    // 关键：弹出菜单前必须让拥有菜单的窗口真正进入前台，否则菜单会显示在
    // 其他窗口后面，且模态循环无法被外部点击解除，导致托盘图标“失灵”。
    void ActivateMenuOwner()
    {
        // 托盘小工具的标准做法：先把 owner 临时置顶并激活，菜单才会真正获得
        // 前台输入，外部点击才能结束 TrackPopupMenuEx 的模态循环。
        SetWindowPos(g_hwnd, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_SHOWWINDOW);
        SetForegroundWindow(g_hwnd);
        BringWindowToTop(g_hwnd);
    }

    void DeactivateMenuOwner()
    {
        SetWindowPos(g_hwnd, HWND_NOTOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE);
        ShowWindow(g_hwnd, SW_HIDE);
    }

    void ShowContentMenu(POINT pt)
    {
        if (g_menuActive)
            return;
        g_menuActive = true;

        HMENU menu = MenuBuilder::Build(g_folders);
        ActivateMenuOwner();

        const UINT cmd = TrackPopupMenuEx(menu, TPM_RETURNCMD | TPM_LEFTALIGN | TPM_TOPALIGN,
                                          pt.x, pt.y, g_hwnd, nullptr);
        DestroyMenu(menu);
        MenuBuilder::ReleaseBitmaps();
        g_menuActive = false;
        DeactivateMenuOwner();

        if (cmd != 0)
            DispatchCommand(cmd);

        // 确保菜单在外部点击时能正确关闭。
        PostMessageW(g_hwnd, WM_NULL, 0, 0);
    }

    void ShowPreferenceMenu(POINT pt)
    {
        if (g_menuActive)
            return;
        g_menuActive = true;

        HMENU menu = CreatePopupMenu();
        AppendMenuW(menu, MF_STRING, IDM_SETTINGS, L"偏好设置...");
        AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
        AppendMenuW(menu, MF_STRING, IDM_EXIT, L"退出");

        ActivateMenuOwner();
        const UINT cmd = TrackPopupMenuEx(menu, TPM_RETURNCMD | TPM_LEFTALIGN | TPM_TOPALIGN,
                                          pt.x, pt.y, g_hwnd, nullptr);
        DestroyMenu(menu);
        g_menuActive = false;
        DeactivateMenuOwner();

        if (cmd != 0)
            DispatchCommand(cmd);

        PostMessageW(g_hwnd, WM_NULL, 0, 0);
    }

    void HandleMenuRightClick(WPARAM wParam, LPARAM lParam)
    {
        // 系统右键菜单本身也会产生 WM_MENURBUTTONUP，避免递归弹出。
        if (g_shellMenuActive)
            return;

        const HMENU menu = reinterpret_cast<HMENU>(lParam);
        const int pos = static_cast<int>(wParam);
        const UINT id = GetMenuItemID(menu, pos);

        if (id == 0)
            return;

        const MenuBuilder::Item* item = MenuBuilder::Find(id);
        if (!item)
            return;

        g_shellMenuActive = true;
        POINT pt{};
        GetCursorPos(&pt);
        ShellMenu::Show(g_hwnd, item->path, pt);
        g_shellMenuActive = false;
    }

    LRESULT CALLBACK WindowProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
    {
        switch (msg)
        {
        case WM_TRAYICON:
            switch (LOWORD(lParam))
            {
            case WM_LBUTTONUP:
            {
                POINT pt{};
                GetCursorPos(&pt);
                ShowContentMenu(pt);
                return 0;
            }
            case WM_RBUTTONUP:
            {
                POINT pt{};
                GetCursorPos(&pt);
                ShowPreferenceMenu(pt);
                return 0;
            }
            default:
                break;
            }
            break;

        case WM_MENURBUTTONUP:
            HandleMenuRightClick(wParam, lParam);
            return 0;

        case WM_DESTROY:
            RemoveTrayIcon();
            PostQuitMessage(0);
            return 0;

        default:
            break;
        }

        return DefWindowProcW(hwnd, msg, wParam, lParam);
    }

    bool RegisterWindowClass()
    {
        WNDCLASSW wc{};
        wc.lpfnWndProc = WindowProc;
        wc.hInstance = g_hInst;
        wc.lpszClassName = L"TrayToolWindowClass";
        wc.style = CS_DBLCLKS;
        return RegisterClassW(&wc) != 0;
    }
}

int WINAPI wWinMain(HINSTANCE hInst, HINSTANCE, PWSTR, int)
{
    g_hInst = hInst;

    // 单实例检查。
    HANDLE mutex = CreateMutexW(nullptr, TRUE, L"Local\\TrayTool.SingleInstance");
    if (mutex && GetLastError() == ERROR_ALREADY_EXISTS)
    {
        MessageBoxW(nullptr, L"程序已在运行。", L"托盘文件夹工具", MB_OK | MB_ICONINFORMATION);
        CloseHandle(mutex);
        return 0;
    }

    // 让菜单位图尺寸按系统 DPI 缩放。
    SetProcessDPIAware();

    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);

    g_folders = Config::LoadFolders();
    FolderCache::SetFolders(g_folders);
    FolderCache::Start();

    if (!RegisterWindowClass())
    {
        FolderCache::Stop();
        CoUninitialize();
        if (mutex) CloseHandle(mutex);
        return 1;
    }

    // 创建一个 1x1、位于屏幕外的可见窗口：既能作为菜单 owner 获得前台权限，
    // 又不会干扰用户。隐藏窗口无法可靠地 SetForegroundWindow，曾导致菜单
    // 显示在其它窗口后面且模态循环卡死。
    g_hwnd = CreateWindowExW(WS_EX_TOOLWINDOW, L"TrayToolWindowClass", L"TrayTool", WS_POPUP,
                             -100, -100, 1, 1, nullptr, nullptr, hInst, nullptr);
    if (!g_hwnd)
    {
        FolderCache::Stop();
        CoUninitialize();
        if (mutex) CloseHandle(mutex);
        return 1;
    }

    AddTrayIcon();
    InstallWheelHook();

    MSG msg{};
    while (GetMessageW(&msg, nullptr, 0, 0) > 0)
    {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    RemoveWheelHook();
    FolderCache::Stop();
    CoUninitialize();
    if (mutex) CloseHandle(mutex);
    return static_cast<int>(msg.wParam);
}

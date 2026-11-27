#include <windows.h>
#include <shellapi.h>
#include <shlobj.h>
#include <objbase.h>

#include <string>
#include <vector>

#include "Config.h"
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

    std::vector<std::wstring> g_folders;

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

    void ShowContentMenu(POINT pt)
    {
        HMENU menu = MenuBuilder::Build(g_folders);
        SetForegroundWindow(g_hwnd);

        const UINT cmd = TrackPopupMenuEx(menu, TPM_RETURNCMD | TPM_LEFTALIGN | TPM_TOPALIGN,
                                          pt.x, pt.y, g_hwnd, nullptr);
        DestroyMenu(menu);
        MenuBuilder::ReleaseBitmaps();

        if (cmd != 0)
            DispatchCommand(cmd);

        // 确保菜单在外部点击时能正确关闭。
        PostMessageW(g_hwnd, WM_NULL, 0, 0);
    }

    void ShowPreferenceMenu(POINT pt)
    {
        HMENU menu = CreatePopupMenu();
        AppendMenuW(menu, MF_STRING, IDM_SETTINGS, L"偏好设置...");
        AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
        AppendMenuW(menu, MF_STRING, IDM_EXIT, L"退出");

        SetForegroundWindow(g_hwnd);
        const UINT cmd = TrackPopupMenuEx(menu, TPM_RETURNCMD | TPM_LEFTALIGN | TPM_TOPALIGN,
                                          pt.x, pt.y, g_hwnd, nullptr);
        DestroyMenu(menu);

        if (cmd != 0)
            DispatchCommand(cmd);

        PostMessageW(g_hwnd, WM_NULL, 0, 0);
    }

    void HandleMenuRightClick(WPARAM wParam, LPARAM lParam)
    {
        const HMENU menu = reinterpret_cast<HMENU>(lParam);
        const int pos = static_cast<int>(wParam);
        const UINT id = GetMenuItemID(menu, pos);

        if (id == 0)
            return;

        const MenuBuilder::Item* item = MenuBuilder::Find(id);
        if (!item)
            return;

        POINT pt{};
        GetCursorPos(&pt);
        ShellMenu::Show(g_hwnd, item->path, pt);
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

    if (!RegisterWindowClass())
    {
        CoUninitialize();
        if (mutex) CloseHandle(mutex);
        return 1;
    }

    g_hwnd = CreateWindowExW(0, L"TrayToolWindowClass", L"TrayTool", WS_POPUP,
                             0, 0, 0, 0, nullptr, nullptr, hInst, nullptr);
    if (!g_hwnd)
    {
        CoUninitialize();
        if (mutex) CloseHandle(mutex);
        return 1;
    }

    AddTrayIcon();

    MSG msg{};
    while (GetMessageW(&msg, nullptr, 0, 0) > 0)
    {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    CoUninitialize();
    if (mutex) CloseHandle(mutex);
    return static_cast<int>(msg.wParam);
}

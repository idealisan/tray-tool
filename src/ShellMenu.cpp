#include "ShellMenu.h"

#include <shlobj.h>
#include <shobjidl.h>
#include <shellapi.h>

#pragma comment(lib, "Shell32.lib")
#pragma comment(lib, "Ole32.lib")

namespace
{
    constexpr UINT IDM_SHELL_FIRST = 1;
    constexpr UINT IDM_SHELL_LAST = 0x7FFF;
}

namespace ShellMenu
{
    void Open(HWND owner, const std::wstring& path)
    {
        // ShellExecuteW 返回 HINSTANCE；值 <=32 表示失败。
        const HINSTANCE result = ShellExecuteW(owner, L"open", path.c_str(), nullptr, nullptr,
                                               SW_SHOWNORMAL);
        if (reinterpret_cast<INT_PTR>(result) <= 32)
            MessageBoxW(owner, (L"无法打开：\n" + path).c_str(), L"托盘文件夹工具",
                        MB_OK | MB_ICONERROR);
    }

    void Show(HWND owner, const std::wstring& path, POINT pt)
    {
        PIDLIST_ABSOLUTE pidl = nullptr;
        HRESULT hr = SHParseDisplayName(path.c_str(), nullptr, &pidl, 0, nullptr);
        if (FAILED(hr) || !pidl)
            return;

        IShellFolder* desktop = nullptr;
        hr = SHGetDesktopFolder(&desktop);
        if (SUCCEEDED(hr))
        {
            IContextMenu* contextMenu = nullptr;
            LPCITEMIDLIST child = pidl;
            hr = desktop->GetUIObjectOf(owner, 1, &child,
                                        IID_IContextMenu, nullptr,
                                        reinterpret_cast<void**>(&contextMenu));
            if (SUCCEEDED(hr))
            {
                HMENU menu = CreatePopupMenu();
                hr = contextMenu->QueryContextMenu(menu, 0, IDM_SHELL_FIRST, IDM_SHELL_LAST,
                                                   CMF_NORMAL);
                if (SUCCEEDED(hr))
                {
                    const int command = TrackPopupMenuEx(
                        menu, TPM_RETURNCMD | TPM_RIGHTBUTTON | TPM_LEFTALIGN | TPM_TOPALIGN,
                        pt.x, pt.y, owner, nullptr);

                    if (command >= static_cast<int>(IDM_SHELL_FIRST) &&
                        command <= static_cast<int>(IDM_SHELL_LAST))
                    {
                        CMINVOKECOMMANDINFOEX info{};
                        info.cbSize = sizeof(info);
                        info.fMask = CMIC_MASK_UNICODE | CMIC_MASK_PTINVOKE;
                        info.hwnd = owner;
                        info.lpVerb = MAKEINTRESOURCEA(command - IDM_SHELL_FIRST);
                        info.lpVerbW = MAKEINTRESOURCEW(command - IDM_SHELL_FIRST);
                        info.nShow = SW_SHOWNORMAL;
                        info.ptInvoke = pt;
                        contextMenu->InvokeCommand(reinterpret_cast<LPCMINVOKECOMMANDINFO>(&info));
                    }
                }
                DestroyMenu(menu);
                contextMenu->Release();
            }
            desktop->Release();
        }
        CoTaskMemFree(pidl);
    }
}

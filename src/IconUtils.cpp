#include "IconUtils.h"

#include <shellapi.h>
#include <shlobj.h>

#pragma comment(lib, "Shell32.lib")

namespace
{
    void GetMenuBitmapSize(int& cx, int& cy)
    {
        const DWORD dims = GetMenuCheckMarkDimensions();
        cx = LOWORD(dims);
        cy = HIWORD(dims);
        if (cx <= 0 || cy <= 0)
        {
            cx = 16;
            cy = 16;
        }
    }
}

namespace IconUtils
{
    HBITMAP CreateMenuBitmap(const std::wstring& path, bool isDirectory)
    {
        SHFILEINFOW info{};
        const UINT flags = SHGFI_ICON | SHGFI_SMALLICON |
                           (isDirectory ? SHGFI_USEFILEATTRIBUTES : 0);
        const DWORD_PTR result = SHGetFileInfoW(
            path.c_str(),
            isDirectory ? FILE_ATTRIBUTE_DIRECTORY : FILE_ATTRIBUTE_NORMAL,
            &info, sizeof(info), flags);

        HICON icon = (result != 0 && info.hIcon) ? info.hIcon : nullptr;
        if (!icon && isDirectory)
        {
            // 路径不可访问时再取一个通用文件夹图标。
            SHGetFileInfoW(L"", FILE_ATTRIBUTE_DIRECTORY, &info, sizeof(info),
                           SHGFI_ICON | SHGFI_SMALLICON | SHGFI_USEFILEATTRIBUTES);
            icon = info.hIcon;
        }
        if (!icon)
            return nullptr;

        int cx = 0;
        int cy = 0;
        GetMenuBitmapSize(cx, cy);

        HDC screenDC = GetDC(nullptr);
        HDC memDC = CreateCompatibleDC(screenDC);
        HBITMAP bitmap = CreateCompatibleBitmap(screenDC, cx, cy);

        if (bitmap)
        {
            const HGDIOBJ oldBitmap = SelectObject(memDC, bitmap);

            // 用菜单背景色填充，使图标边缘与原生菜单一致。
            const RECT rect{ 0, 0, cx, cy };
            const HBRUSH brush = CreateSolidBrush(GetSysColor(COLOR_MENU));
            FillRect(memDC, &rect, brush);
            DeleteObject(brush);

            DrawIconEx(memDC, 0, 0, icon, cx, cy, 0, nullptr, DI_NORMAL);
            SelectObject(memDC, oldBitmap);
        }

        DeleteDC(memDC);
        ReleaseDC(nullptr, screenDC);
        DestroyIcon(icon);
        return bitmap;
    }
}

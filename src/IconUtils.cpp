#include "IconUtils.h"

#include <shellapi.h>
#include <commctrl.h>

#include <algorithm>
#include <map>
#include <mutex>

#pragma comment(lib, "Shell32.lib")
#pragma comment(lib, "Comctl32.lib")

namespace
{
    constexpr DWORD MENU_ICON_FLAGS = SHGFI_SYSICONINDEX | SHGFI_SMALLICON;

    std::mutex g_cacheMutex;
    std::map<std::wstring, HBITMAP> g_cache;
    HIMAGELIST g_systemList = nullptr;

    HIMAGELIST GetSystemList()
    {
        if (g_systemList)
            return g_systemList;

        SHFILEINFOW info{};
        HIMAGELIST list = reinterpret_cast<HIMAGELIST>(
            SHGetFileInfoW(L"", FILE_ATTRIBUTE_DIRECTORY, &info, sizeof(info),
                           MENU_ICON_FLAGS | SHGFI_USEFILEATTRIBUTES));
        g_systemList = list;
        return list;
    }

    std::wstring MakeKey(const std::wstring& path, bool isDirectory)
    {
        if (isDirectory)
            return L"<dir>";

        const size_t slash = path.find_last_of(L"\\/");
        const std::wstring name = slash == std::wstring::npos ? path : path.substr(slash + 1);
        const size_t dot = name.find_last_of(L'.');
        return dot == std::wstring::npos ? L"<none>" : name.substr(dot);
    }

    int GetIconIndex(const std::wstring& key, bool isDirectory)
    {
        SHFILEINFOW info{};
        if (isDirectory)
        {
            SHGetFileInfoW(L"", FILE_ATTRIBUTE_DIRECTORY, &info, sizeof(info),
                           MENU_ICON_FLAGS | SHGFI_USEFILEATTRIBUTES);
        }
        else
        {
            // 用带该扩展名的假文件名查询，避免逐文件读取磁盘。
            const std::wstring fake = L"x" + key;
            SHGetFileInfoW(fake.c_str(), FILE_ATTRIBUTE_NORMAL, &info, sizeof(info),
                           MENU_ICON_FLAGS | SHGFI_USEFILEATTRIBUTES);
        }
        return info.iIcon;
    }

    HBITMAP DrawIndex(HIMAGELIST list, int index)
    {
        DWORD dims = GetMenuCheckMarkDimensions();
        int cx = LOWORD(dims);
        int cy = HIWORD(dims);
        if (cx <= 0 || cy <= 0)
        {
            cx = 16;
            cy = 16;
        }

        HDC screenDC = GetDC(nullptr);
        HDC memDC = CreateCompatibleDC(screenDC);
        HBITMAP bitmap = CreateCompatibleBitmap(screenDC, cx, cy);

        if (bitmap)
        {
            const HGDIOBJ old = SelectObject(memDC, bitmap);
            const RECT rect{ 0, 0, cx, cy };
            const HBRUSH brush = CreateSolidBrush(GetSysColor(COLOR_MENU));
            FillRect(memDC, &rect, brush);
            DeleteObject(brush);

            // 直接从 Explorer 的系统图像列表绘制，不复制 HICON。
            ImageList_Draw(list, index, memDC, 0, 0,
                           ILD_TRANSPARENT | (index < 0 ? 0 : 0));
            SelectObject(memDC, old);
        }

        DeleteDC(memDC);
        ReleaseDC(nullptr, screenDC);
        return bitmap;
    }
}

namespace IconUtils
{
    HBITMAP CreateMenuBitmap(const std::wstring& path, bool isDirectory)
    {
        const std::wstring key = MakeKey(path, isDirectory);

        {
            std::lock_guard<std::mutex> lock(g_cacheMutex);
            auto it = g_cache.find(key);
            if (it != g_cache.end())
                return it->second;
        }

        HIMAGELIST list = GetSystemList();
        if (!list)
            return nullptr;

        const int index = GetIconIndex(key, isDirectory);
        HBITMAP bitmap = DrawIndex(list, index);

        {
            std::lock_guard<std::mutex> lock(g_cacheMutex);
            auto it = g_cache.find(key);
            if (it != g_cache.end())
            {
                // 另一个线程已创建同类型位图，丢弃当前位图。
                if (bitmap)
                    DeleteObject(bitmap);
                return it->second;
            }
            g_cache[key] = bitmap;
        }

        return bitmap;
    }
}

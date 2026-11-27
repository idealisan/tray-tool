#include "MenuBuilder.h"
#include "IconUtils.h"

#include <algorithm>
#include <cwchar>

#pragma comment(lib, "User32.lib")

namespace
{
    constexpr int MAX_DEPTH = 8;
    constexpr int MAX_ITEMS_PER_FOLDER = 150;
    constexpr size_t MAX_LABEL = 80;

    std::vector<MenuBuilder::Item> g_items;      // 索引 + 1 即命令 ID
    std::vector<HBITMAP> g_bitmaps;

    std::wstring JoinPath(const std::wstring& dir, const std::wstring& name)
    {
        if (dir.empty())
            return name;
        if (dir.back() == L'\\' || dir.back() == L'/')
            return dir + name;
        return dir + L"\\" + name;
    }

    std::wstring LeafName(const std::wstring& path)
    {
        std::wstring p = path;
        while (!p.empty() && (p.back() == L'\\' || p.back() == L'/'))
            p.pop_back();

        const size_t pos = p.find_last_of(L"\\/");
        return pos == std::wstring::npos ? p : p.substr(pos + 1);
    }

    // 原生菜单把 & 当作助记符标记；用 && 转义以便原样显示。
    std::wstring EscapeLabel(const std::wstring& label)
    {
        std::wstring out;
        out.reserve(label.size() * 2);
        for (const wchar_t ch : label)
        {
            if (ch == L'&')
                out.push_back(L'&');
            out.push_back(ch);
        }
        return out;
    }

    std::wstring Truncate(std::wstring label)
    {
        if (label.size() > MAX_LABEL)
        {
            label.resize(MAX_LABEL - 1);
            label += L"…";
        }
        return label;
    }

    UINT AddItem(HMENU menu, const std::wstring& label, const std::wstring& path,
                 MenuBuilder::Kind kind, bool isDirectory)
    {
        if (g_items.size() >= 8000)
            return 0; // 保留 8000 以上给固定菜单 ID

        const UINT id = static_cast<UINT>(g_items.size()) + 1;
        g_items.push_back({ path, kind });

        const int pos = GetMenuItemCount(menu);
        const std::wstring text = Truncate(EscapeLabel(label));

        MENUITEMINFOW info{};
        info.cbSize = sizeof(info);
        info.fMask = MIIM_ID | MIIM_STRING | MIIM_STATE | MIIM_FTYPE;
        info.fType = MFT_STRING;
        info.fState = MFS_ENABLED;
        info.wID = id;
        info.dwTypeData = const_cast<wchar_t*>(text.c_str());
        info.cch = static_cast<UINT>(text.size());
        InsertMenuItemW(menu, pos, TRUE, &info);

        HBITMAP bitmap = IconUtils::CreateMenuBitmap(path, isDirectory);
        if (bitmap)
        {
            g_bitmaps.push_back(bitmap);
            SetMenuItemBitmaps(menu, pos, MF_BYPOSITION, bitmap, bitmap);
        }

        return id;
    }

    void AddDisabled(HMENU menu, const std::wstring& label)
    {
        AppendMenuW(menu, MF_STRING | MF_DISABLED | MF_GRAYED, 0,
                    Truncate(EscapeLabel(label)).c_str());
    }

    struct Entry
    {
        std::wstring name;
        std::wstring path;
        bool isDirectory;
    };

    std::vector<Entry> ListDirectory(const std::wstring& folder)
    {
        std::vector<Entry> entries;
        const std::wstring pattern = JoinPath(folder, L"*");
        WIN32_FIND_DATAW findData{};
        HANDLE handle = FindFirstFileW(pattern.c_str(), &findData);
        if (handle == INVALID_HANDLE_VALUE)
            return entries;

        do
        {
            if (wcscmp(findData.cFileName, L".") == 0 ||
                wcscmp(findData.cFileName, L"..") == 0)
                continue;

            const bool isDir = (findData.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
            entries.push_back({ findData.cFileName, JoinPath(folder, findData.cFileName), isDir });
        } while (FindNextFileW(handle, &findData));

        FindClose(handle);

        std::sort(entries.begin(), entries.end(), [](const Entry& a, const Entry& b) {
            if (a.isDirectory != b.isDirectory)
                return a.isDirectory;
            return CompareStringW(LOCALE_USER_DEFAULT, NORM_IGNORECASE,
                                  a.name.c_str(), -1, b.name.c_str(), -1) == CSTR_LESS_THAN;
        });

        return entries;
    }

    HMENU BuildFolderMenu(const std::wstring& folder, int depth)
    {
        HMENU menu = CreatePopupMenu();

        // 第一项固定为打开该文件夹本身，随后是目录内容。
        AddItem(menu, L"打开此文件夹", folder, MenuBuilder::Kind::Open, true);
        AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);

        const auto entries = ListDirectory(folder);
        if (entries.empty())
        {
            AddDisabled(menu, L"（空文件夹或无法读取）");
            return menu;
        }

        int shown = 0;
        for (const auto& entry : entries)
        {
            if (shown >= MAX_ITEMS_PER_FOLDER)
            {
                AddDisabled(menu, L"（更多项目未显示）");
                break;
            }

            if (entry.isDirectory && depth < MAX_DEPTH)
            {
                HMENU sub = BuildFolderMenu(entry.path, depth + 1);
                AddItem(menu, entry.name, entry.path, MenuBuilder::Kind::Open, true);
                // 把子菜单挂到刚插入的项上。
                const int pos = GetMenuItemCount(menu) - 1;
                MENUITEMINFOW info{};
                info.cbSize = sizeof(info);
                info.fMask = MIIM_SUBMENU;
                info.hSubMenu = sub;
                SetMenuItemInfoW(menu, pos, TRUE, &info);
            }
            else
            {
                AddItem(menu, entry.name, entry.path,
                        MenuBuilder::Kind::Open, entry.isDirectory);
            }
            ++shown;
        }

        return menu;
    }
}

namespace MenuBuilder
{
    HMENU Build(const std::vector<std::wstring>& folders)
    {
        ReleaseBitmaps();
        g_items.clear();

        HMENU root = CreatePopupMenu();

        if (folders.empty())
        {
            AddDisabled(root, L"尚未添加文件夹，请右键托盘图标进行设置");
        }
        else
        {
            for (const auto& folder : folders)
            {
                HMENU sub = BuildFolderMenu(folder, 1);
                AddItem(root, LeafName(folder), folder, Kind::Open, true);
                const int pos = GetMenuItemCount(root) - 1;
                MENUITEMINFOW info{};
                info.cbSize = sizeof(info);
                info.fMask = MIIM_SUBMENU;
                info.hSubMenu = sub;
                SetMenuItemInfoW(root, pos, TRUE, &info);
            }
        }

        AppendMenuW(root, MF_SEPARATOR, 0, nullptr);
        AppendMenuW(root, MF_STRING, 9001, L"偏好设置...");
        AppendMenuW(root, MF_STRING, 9002, L"退出");

        return root;
    }

    const Item* Find(UINT id)
    {
        if (id == 0 || id > g_items.size())
            return nullptr;
        return &g_items[id - 1];
    }

    void ReleaseBitmaps()
    {
        for (HBITMAP bitmap : g_bitmaps)
            DeleteObject(bitmap);
        g_bitmaps.clear();
    }
}

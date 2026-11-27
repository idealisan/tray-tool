#include "MenuBuilder.h"
#include "FolderCache.h"

#include <algorithm>
#include <cwchar>

#pragma comment(lib, "User32.lib")

namespace
{
    constexpr int MAX_DEPTH = 8;

    std::vector<MenuBuilder::Item> g_items; // 索引 + 1 即命令 ID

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
        constexpr size_t maxLabel = 80;
        if (label.size() > maxLabel)
        {
            label.resize(maxLabel - 1);
            label += L"…";
        }
        return label;
    }

    void AddItem(HMENU menu, const std::wstring& label, const std::wstring& path,
                 MenuBuilder::Kind kind, HBITMAP bitmap)
    {
        if (g_items.size() >= 8000)
            return; // 保留 8000 以上给固定菜单 ID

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

        // 位图由后台缓存持有，仅在此处借用，菜单销毁后不需要释放。
        if (bitmap)
            SetMenuItemBitmaps(menu, pos, MF_BYPOSITION, bitmap, bitmap);
    }

    void AddDisabled(HMENU menu, const std::wstring& label)
    {
        AppendMenuW(menu, MF_STRING | MF_DISABLED | MF_GRAYED, 0,
                    Truncate(EscapeLabel(label)).c_str());
    }

    HMENU BuildFolderMenu(const std::wstring& folder, int depth)
    {
        HMENU menu = CreatePopupMenu();

        AddItem(menu, L"打开此文件夹", folder, MenuBuilder::Kind::Open, nullptr);
        AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);

        const FolderCache::Snapshot snapshot = FolderCache::Get(folder);
        if (snapshot.entries.empty())
        {
            AddDisabled(menu, L"（正在后台读取文件夹…）");
            return menu;
        }

        for (const auto& entry : snapshot.entries)
        {
            if (entry.isDirectory && depth < MAX_DEPTH)
            {
                HMENU sub = BuildFolderMenu(entry.path, depth + 1);
                AddItem(menu, entry.name, entry.path, MenuBuilder::Kind::Open, entry.icon);
                const int pos = GetMenuItemCount(menu) - 1;
                MENUITEMINFOW info{};
                info.cbSize = sizeof(info);
                info.fMask = MIIM_SUBMENU;
                info.hSubMenu = sub;
                SetMenuItemInfoW(menu, pos, TRUE, &info);
            }
            else
            {
                AddItem(menu, entry.name, entry.path, MenuBuilder::Kind::Open, entry.icon);
            }
        }

        return menu;
    }
}

namespace MenuBuilder
{
    HMENU Build(const std::vector<std::wstring>& folders)
    {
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
                AddItem(root, LeafName(folder), folder, Kind::Open, nullptr);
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
        // 位图归后台缓存所有，此处无需释放。
    }
}

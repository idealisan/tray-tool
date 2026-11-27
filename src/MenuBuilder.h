#pragma once

#include <windows.h>

#include <string>
#include <vector>

namespace MenuBuilder
{
    enum class Kind
    {
        Open,       // 左键：用系统默认方式打开
        ShellMenu,  // 左键：弹出系统右键菜单（打开方式等）
    };

    struct Item
    {
        std::wstring path;
        Kind kind = Kind::Open;
    };

    // 根据当前文件夹列表构建原生 HMENU（级联、带图标，无自绘）。
    // 调用方负责 DestroyMenu；随后调用 ReleaseBitmaps 释放位图。
    HMENU Build(const std::vector<std::wstring>& folders);

    // 由命令 ID 查表（ID 从 1 开始，0 表示无）。
    const Item* Find(UINT id);

    // 保留接口兼容：位图现由后台缓存统一持有。
    void ReleaseBitmaps();
}

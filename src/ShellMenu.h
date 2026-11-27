#pragma once

#include <windows.h>

#include <string>

namespace ShellMenu
{
    // 在 pt 处显示 path 的系统右键菜单（IContextMenu），提供“打开方式”等动作。
    void Show(HWND owner, const std::wstring& path, POINT pt);

    // 用系统默认动作打开文件或文件夹。
    void Open(HWND owner, const std::wstring& path);
}

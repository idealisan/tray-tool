#pragma once

#include <windows.h>

#include <string>

namespace IconUtils
{
    // 把图标渲染成菜单位图。Win32 原生菜单的 SetMenuItemBitmaps 要求位图
    // 尺寸与 GetMenuCheckMarkDimensions 一致；这里按其尺寸缩放绘制。
    // 返回 nullptr 表示获取图标失败。
    HBITMAP CreateMenuBitmap(const std::wstring& path, bool isDirectory);
}

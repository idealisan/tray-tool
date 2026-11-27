#pragma once

#include <windows.h>

#include <string>
#include <vector>

namespace SettingsDialog
{
    // 模态显示“偏好设置”对话框。folders 传入当前列表，确定时被更新。
    // 返回 true 表示用户点击了“确定”。
    bool Show(HWND owner, HINSTANCE hInst, std::vector<std::wstring>& folders);
}

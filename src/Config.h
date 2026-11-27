#pragma once

#include <string>
#include <vector>

namespace Config
{
    // 配置文件位于 %APPDATA%\TrayTool\folders.txt，每行一个文件夹路径。
    std::wstring GetConfigPath();

    // 读取失败时返回空列表；不抛异常。
    std::vector<std::wstring> LoadFolders();

    // 写入失败时返回 false。
    bool SaveFolders(const std::vector<std::wstring>& folders);
}

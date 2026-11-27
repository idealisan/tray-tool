#include "Config.h"

#include <windows.h>
#include <shlobj.h>

#include <fstream>
#include <iterator>

#pragma comment(lib, "Shell32.lib")
#pragma comment(lib, "Ole32.lib")

namespace
{
    std::wstring GetAppDataDir()
    {
        wchar_t path[MAX_PATH] = {};
        if (SUCCEEDED(SHGetFolderPathW(nullptr, CSIDL_APPDATA, nullptr, 0, path)))
            return std::wstring(path);

        DWORD len = GetEnvironmentVariableW(L"APPDATA", path, MAX_PATH);
        return len > 0 ? std::wstring(path) : std::wstring();
    }
}

namespace Config
{
    std::wstring GetConfigPath()
    {
        std::wstring dir = GetAppDataDir();
        if (dir.empty())
            return L"folders.txt";

        dir += L"\\TrayTool";
        CreateDirectoryW(dir.c_str(), nullptr);
        return dir + L"\\folders.txt";
    }

    std::vector<std::wstring> LoadFolders()
    {
        std::vector<std::wstring> folders;

        // 文件编码为 UTF-16LE（带 BOM），在 Windows 上 wchar_t 即 UTF-16 单元。
        std::wifstream file(GetConfigPath(), std::ios::binary);
        if (!file)
            return folders;

        std::wstring content((std::istreambuf_iterator<wchar_t>(file)),
                             std::istreambuf_iterator<wchar_t>());

        size_t pos = 0;
        if (!content.empty() && content[0] == 0xFEFF)
            pos = 1; // 跳过 BOM

        while (pos < content.size())
        {
            size_t end = content.find(L'\n', pos);
            if (end == std::wstring::npos)
                end = content.size();

            std::wstring line = content.substr(pos, end - pos);
            if (!line.empty() && line.back() == L'\r')
                line.pop_back();

            if (!line.empty())
                folders.push_back(line);

            pos = end + 1;
        }

        return folders;
    }

    bool SaveFolders(const std::vector<std::wstring>& folders)
    {
        std::wstring content;
        content.reserve(64 * (folders.size() + 1));
        content.push_back(0xFEFF); // UTF-16LE BOM

        for (const auto& folder : folders)
        {
            content += folder;
            content += L"\r\n";
        }

        std::wofstream file(GetConfigPath(), std::ios::binary | std::ios::trunc);
        if (!file)
            return false;

        file.write(content.data(), static_cast<std::streamsize>(content.size()));
        file.flush();
        return file.good();
    }
}

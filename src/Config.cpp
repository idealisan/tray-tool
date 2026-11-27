#include "Config.h"

#include <windows.h>
#include <shlobj.h>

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

    // 用 Win32 文件 API 读写 UTF-16LE，避免 CRT locale 造成的中文乱码。
    bool ReadAllBytes(const std::wstring& path, std::wstring& out)
    {
        HANDLE file = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr,
                                  OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (file == INVALID_HANDLE_VALUE)
            return false;

        LARGE_INTEGER size{};
        if (!GetFileSizeEx(file, &size) || size.QuadPart < 0 ||
            size.QuadPart > 16 * 1024 * 1024)
        {
            CloseHandle(file);
            return false;
        }

        const DWORD bytes = static_cast<DWORD>(size.QuadPart);
        std::vector<char> buffer(bytes + sizeof(wchar_t), 0);
        DWORD read = 0;
        const bool ok = ReadFile(file, buffer.data(), bytes, &read, nullptr) != FALSE;
        CloseHandle(file);
        if (!ok || read == 0)
            return false;

        out.assign(reinterpret_cast<const wchar_t*>(buffer.data()), read / sizeof(wchar_t));
        return true;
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

        std::wstring content;
        if (!ReadAllBytes(GetConfigPath(), content))
            return folders;

        size_t pos = 0;
        if (!content.empty() && content[0] == 0xFEFF)
            pos = 1; // 跳过 UTF-16LE BOM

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

        HANDLE file = CreateFileW(GetConfigPath().c_str(), GENERIC_WRITE, 0, nullptr,
                                  CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (file == INVALID_HANDLE_VALUE)
            return false;

        DWORD written = 0;
        const BOOL ok = WriteFile(file, content.data(),
                                  static_cast<DWORD>(content.size() * sizeof(wchar_t)),
                                  &written, nullptr);
        CloseHandle(file);
        return ok != FALSE;
    }
}

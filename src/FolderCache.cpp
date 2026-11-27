#include "FolderCache.h"
#include "IconUtils.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cwchar>
#include <map>
#include <mutex>
#include <thread>

namespace
{
    constexpr int MAX_DEPTH = 8;
    constexpr int MAX_ITEMS_PER_FOLDER = 150;
    constexpr auto REFRESH_INTERVAL = std::chrono::seconds(15);

    std::mutex g_mutex;
    std::condition_variable g_cv;
    std::thread g_worker;
    std::atomic<bool> g_running{ false };
    bool g_stopRequested = false;
    bool g_scanRequested = true;

    std::vector<std::wstring> g_folders;
    std::map<std::wstring, FolderCache::Snapshot> g_snapshots;

    std::wstring JoinPath(const std::wstring& dir, const std::wstring& name)
    {
        if (dir.empty())
            return name;
        if (dir.back() == L'\\' || dir.back() == L'/')
            return dir + name;
        return dir + L"\\" + name;
    }

    struct EntryInfo
    {
        std::wstring name;
        std::wstring path;
        bool isDirectory;
    };

    std::vector<EntryInfo> ListDirectory(const std::wstring& folder)
    {
        std::vector<EntryInfo> entries;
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

        std::sort(entries.begin(), entries.end(), [](const EntryInfo& a, const EntryInfo& b) {
            if (a.isDirectory != b.isDirectory)
                return a.isDirectory;
            return CompareStringW(LOCALE_USER_DEFAULT, NORM_IGNORECASE,
                                  a.name.c_str(), -1, b.name.c_str(), -1) == CSTR_LESS_THAN;
        });
        return entries;
    }

    void ScanFolder(const std::wstring& folder, int depth,
                    std::map<std::wstring, FolderCache::Snapshot>& result)
    {
        if (depth > MAX_DEPTH)
            return;

        FolderCache::Snapshot snapshot;
        snapshot.stamp = GetTickCount64();

        const auto infos = ListDirectory(folder);
        int shown = 0;
        for (const auto& info : infos)
        {
            if (shown >= MAX_ITEMS_PER_FOLDER)
                break;

            FolderCache::Entry entry;
            entry.name = info.name;
            entry.path = info.path;
            entry.isDirectory = info.isDirectory;
            entry.icon = IconUtils::CreateMenuBitmap(info.path, info.isDirectory);
            snapshot.entries.push_back(entry);
            ++shown;
        }

        result[folder] = std::move(snapshot);

        // 后台预读子目录内容，确保用户展开任意层级时都无需等待。
        for (const auto& info : infos)
        {
            if (info.isDirectory && depth < MAX_DEPTH)
                ScanFolder(info.path, depth + 1, result);
        }
    }

    void WorkerLoop()
    {
        CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);

        while (true)
        {
            {
                std::unique_lock<std::mutex> lock(g_mutex);
                g_cv.wait_for(lock, REFRESH_INTERVAL, [] {
                    return g_stopRequested || g_scanRequested;
                });
                if (g_stopRequested)
                    break;
                g_scanRequested = false;
                // 扫描期间在自己的副本上进行，避免持锁做磁盘 I/O。
            }

            std::vector<std::wstring> folders;
            {
                std::lock_guard<std::mutex> lock(g_mutex);
                folders = g_folders;
            }

            std::map<std::wstring, FolderCache::Snapshot> result;
            for (const auto& folder : folders)
                ScanFolder(folder, 1, result);

            {
                std::lock_guard<std::mutex> lock(g_mutex);
                g_snapshots.swap(result);
            }
        }

        CoUninitialize();
    }
}

namespace FolderCache
{
    void Start()
    {
        if (g_running.exchange(true))
            return;
        g_stopRequested = false;
        g_scanRequested = true;
        g_worker = std::thread(WorkerLoop);
    }

    void Stop()
    {
        if (!g_running.exchange(false))
            return;
        {
            std::lock_guard<std::mutex> lock(g_mutex);
            g_stopRequested = true;
        }
        g_cv.notify_all();
        if (g_worker.joinable())
            g_worker.join();
    }

    void SetFolders(const std::vector<std::wstring>& folders)
    {
        {
            std::lock_guard<std::mutex> lock(g_mutex);
            g_folders = folders;
            g_scanRequested = true;
        }
        g_cv.notify_all();
    }

    Snapshot Get(const std::wstring& folder)
    {
        std::lock_guard<std::mutex> lock(g_mutex);
        auto it = g_snapshots.find(folder);
        if (it == g_snapshots.end())
            return Snapshot{};
        return it->second; // 拷贝 vector<Entry>（只含字符串与位图句柄，开销很小）
    }
}

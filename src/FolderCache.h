#pragma once

#include <windows.h>

#include <memory>
#include <string>
#include <vector>

// 文件夹内容的后台内存缓存：工作线程周期性扫描所有已配置文件夹，
// 把目录结构和菜单位图提前准备好；UI 线程弹出菜单时只读缓存，不做磁盘 I/O。
namespace FolderCache
{
    struct Entry
    {
        std::wstring name;
        std::wstring path;
        bool isDirectory = false;
        HBITMAP icon = nullptr; // 由缓存持有，菜单只借用
    };

    struct Snapshot
    {
        std::vector<Entry> entries;
        ULONGLONG stamp = 0; // GetTickCount64
    };

    void Start();
    void Stop();

    // 更新需要缓存的文件夹列表，并立即触发一次后台扫描。
    void SetFolders(const std::vector<std::wstring>& folders);

    // 返回快照副本（线程安全）。未准备好时返回空 entries。
    Snapshot Get(const std::wstring& folder);
}

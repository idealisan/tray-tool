# 托盘文件夹工具 — 设计与使用说明

## 目标

一个常驻 Windows 托盘区的 C++ 小工具。用户预先配置一个或多个文件夹，
左键点击托盘图标即以 Win32 原生级联菜单展示这些文件夹的内容，可快速打开
文件或目录；对菜单项右键则调用系统右键菜单，提供“打开方式”等更多操作。

## 使用方式

- **左键单击 / 双击托盘图标**：弹出级联菜单。
  - 每个已配置文件夹为一级子菜单；子菜单第一项为“打开此文件夹”，其后是
    目录内容（文件夹在前、文件在后，按名称排序）。
  - 单击菜单项：用系统默认程序打开对应文件/文件夹。
  - **右键单击菜单项**：弹出该系统项目的原生右键菜单（`IContextMenu`），
    可使用“打开方式”等动作。
- **右键单击托盘图标**：显示偏好设置菜单（“偏好设置...”/“退出”）。
- **偏好设置对话框**：列出、添加（系统文件夹选择器）、删除要使用的文件夹；
  “确定”后写入配置文件并立即生效。

## 技术方案

- 纯 Win32 SDK，无第三方依赖，仅链接 `user32` / `shell32` / `ole32`。
- 菜单使用原生 `CreatePopupMenu` / `InsertMenuItemW` / `TrackPopupMenuEx`，
  **不启用自绘**（不处理 `WM_MEASUREITEM` / `WM_DRAWITEM`），
  **不使用 Windows 11 新版菜单 API**。
- 菜单项图标通过 `SetMenuItemBitmaps` 设置；图标由 `SHGetFileInfo` 取得，
  并按 `GetMenuCheckMarkDimensions` 缩放到原生菜单位图尺寸。
- 系统右键菜单由 `IContextMenu::QueryContextMenu` + `InvokeCommand` 实现。
- 单一实例：命名互斥量 `Local\TrayTool.SingleInstance`。
- 配置存储：`%APPDATA%\TrayTool\folders.txt`，UTF-16LE（带 BOM），每行一个路径。
- 健壮性：递归深度上限 8 层、每个文件夹菜单最多 150 项、路径名做 `&` 转义与截断。

## 构建

使用 Visual Studio 2022 打开 `tray-tool.sln`，选择 Debug/Release、Win32/x64 编译即可。
输出目录为 `bin/<平台>/<配置>/`，中间文件位于 `tmp/obj/`。

## 已知限制

- 原生菜单的位图尺寸受系统 check-mark 尺寸限制，图标会按该尺寸缩放显示。
- 单个文件夹下项目过多时只显示前 150 项，避免菜单过长。

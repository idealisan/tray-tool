package main

import "github.com/egoist/mygo"

// buildContentMenu builds a cascading menu of folders and files, entirely
// from the cached snapshot, so no disk I/O happens here. It deliberately
// contains no app items such as settings or quit.
func buildContentMenu(cache *folderCache, folders []string, icons *menuState, open func(string)) *mygo.Menu {
	var buildFolder func(path string, depth int, seen map[string]bool) []*mygo.MenuItem
	buildFolder = func(path string, depth int, seen map[string]bool) []*mygo.MenuItem {
		items := []*mygo.MenuItem{}
		if seen[path] || depth > maxDepth {
			return items
		}
		seen[path] = true
		defer delete(seen, path)

		for _, e := range cache.Get(path) {
			target := e.path
			item := &mygo.MenuItem{
				Label: e.name,
				Icon:  icons.iconFor(e),
				Click: func(*mygo.MenuItem, *mygo.Window) { open(target) },
			}
			if e.isDir {
				item.Submenu = buildFolder(e.path, depth+1, seen)
			}
			items = append(items, item)
		}
		return items
	}

	root := make([]*mygo.MenuItem, 0, len(folders))
	for _, folder := range folders {
		root = append(root, &mygo.MenuItem{
			Label:   leafName(folder),
			Icon:    icons.folderIcon,
			Submenu: buildFolder(folder, 1, make(map[string]bool)),
			Click:   func(*mygo.MenuItem, *mygo.Window) { open(folder) },
		})
	}
	if len(folders) == 0 {
		root = append(root, &mygo.MenuItem{Label: "尚未添加文件夹，请右键托盘图标进行设置", Disabled: true})
	}
	return mygo.NewMenu(root)
}

// buildPreferenceMenu is the menu shown on right-click of the tray icon.
func buildPreferenceMenu(settings func(), quit func()) *mygo.Menu {
	return mygo.NewMenu([]*mygo.MenuItem{
		{Label: "偏好设置...", Click: func(*mygo.MenuItem, *mygo.Window) { settings() }},
		mygo.Separator(),
		{Label: "退出", Click: func(*mygo.MenuItem, *mygo.Window) { quit() }},
	})
}

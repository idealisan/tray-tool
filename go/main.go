package main

import (
	"log"

	"github.com/egoist/mygo"
	"github.com/egoist/mygo/ui"
)

type app struct {
	folders    []string
	cache      *folderCache
	icons      *menuState
	iconWorker *iconWorker
	tray       *mygo.Tray
	settings   *settingsUI
}

func main() {
	detachConsole()

	a := &app{}
	a.folders = loadFolders()

	mygo.App.WhenReady(func() {
		a.cache = newFolderCache(a.folders)
		a.icons = newMenuState()
		a.iconWorker = newIconWorker(a.cache, a.icons)

		a.settings = newSettingsUI(func(folders []string) {
			a.folders = folders
			if err := saveFolders(folders); err != nil {
				log.Println("save folders:", err)
			}
			a.cache.SetFolders(folders)
		})
		a.settings.win = mygo.NewWindow(mygo.WindowOptions{
			Title:   "偏好设置",
			Width:   420,
			Height:  360,
			Hidden:  true,
			Content: ui.View(a.settings.view),
		})
		a.settings.win.OnClose(func(e *mygo.CloseEvent) {
			e.PreventDefault()
			a.settings.win.Hide()
		})

		tray, err := mygo.NewTray(mygo.TrayOptions{
			Icon:    makeTrayPNG(),
			ToolTip: "文件夹快捷入口",
		})
		if err != nil {
			log.Println("tray:", err)
			return
		}
		a.tray = tray

		// Windows: left click fires OnClick and does NOT open a menu, right
		// click fires OnRightClick and opens the menu if one is set. We install
		// the wanted menu for each click, pop it up, then clear it so the next
		// click is delivered to the handler again.
		tray.OnClick(func() {
			tray.SetMenu(buildContentMenu(a.cache, a.folders, a.icons,
				func(path string) {
					if err := mygo.Shell.OpenPath(path); err != nil {
						log.Println("open:", err)
					}
				},
			))
			tray.PopUpMenu()
			tray.SetMenu(nil)
		})
		tray.OnRightClick(func() {
			tray.SetMenu(buildPreferenceMenu(a.openSettings, mygo.App.Quit))
			tray.PopUpMenu()
			tray.SetMenu(nil)
		})
	})

	if err := mygo.App.Run(); err != nil {
		log.Fatal(err)
	}
}

func (a *app) openSettings() {
	a.settings.Open(a.folders)
}

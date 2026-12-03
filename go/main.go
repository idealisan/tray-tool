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
	iconWorker   *iconWorker
	tooltipWorker *tooltipWorker
	tray         *mygo.Tray
	settings   *settingsUI
	popup      *popupMenu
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
		a.tooltipWorker = newTooltipWorker(tray, a.cache, func() []string { return a.folders })

		// The content menu is a self-drawn native-UI flyout so it supports
		// mouse-wheel scrolling, per-row context menus and drag & drop.
		a.popup = newPopupMenu(a, tray)

		// Windows: left click fires OnClick, right click fires OnRightClick
		// and, if a menu is set, opens it. We never set a tray menu, so both
		// clicks are delivered to our handlers.
		tray.OnClick(func() { a.popup.Toggle() })
		tray.OnRightClick(func() {
			tray.SetMenu(buildPreferenceMenu(a.openSettings, mygo.App.Quit))
			tray.PopUpMenu()
			tray.SetMenu(nil)
		})

		// A tray icon alone does not keep an app alive; keep the app running
		// when the flyout or settings window closes.
		mygo.App.OnWindowAllClosed(func() {})
	})

	if err := mygo.App.Run(); err != nil {
		log.Fatal(err)
	}
}

func (a *app) openSettings() {
	a.settings.Open(a.folders)
}

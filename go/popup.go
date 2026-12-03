package main

import (
	"fmt"
	"path/filepath"

	"github.com/egoist/mygo"
	"github.com/egoist/mygo/ui"
)

// popupMenu is a self-drawn menu (mygo native UI) anchored to the tray icon.
// It supports mouse-wheel scrolling, per-row context menus and dropping
// folders from Explorer, none of which the native tray menu supports.
type popupMenu struct {
	win      *mygo.Window
	app      *app
	rows     []popupRow
	current  string
	selected int
	list     ui.ListState
}

func newPopupMenu(a *app, tray *mygo.Tray) *popupMenu {
	p := &popupMenu{app: a, selected: -1}
	p.list.Selected = &p.selected
	p.list.Key = func(i int) any { return p.rows[i].path }

	p.win = mygo.NewFlyout(mygo.FlyoutOptions{
		Tray:      tray,
		Placement: mygo.PlacementBottom,
		Gap:       6,
		Width:     340,
		Height:    200,
		Focusable: true,
		Hidden:    true,
		Shadow:    true,
		Content:   ui.View(p.view),
	})

	// Critical: a Focusable flyout closes itself on outside click / focus
	// loss, and Close destroys the window. Prevent it and hide instead, so
	// the next tray click can show it again.
	p.win.OnClose(func(e *mygo.CloseEvent) {
		e.PreventDefault()
		p.win.Hide()
	})
	return p
}

func (p *popupMenu) Toggle() {
	if p.win.IsVisible() {
		p.win.Hide()
		return
	}
	p.current = ""
	p.refresh()
	p.win.Show()
	p.win.Focus()
}

func (p *popupMenu) refresh() {
	p.rows = buildPopupRows(p.app.cache, p.app.folders, p.current)
	p.selected = -1

	// Grow the window with the number of rows, up to a limit; beyond that
	// the list scrolls with the wheel.
	height := 70 + len(p.rows)*30
	if height < 160 {
		height = 160
	}
	if height > 560 {
		height = 560
	}
	p.win.SetSize(340, height)
}

func (p *popupMenu) navigate(path string) {
	if path == "" || path == p.current {
		return
	}
	// Clicking a file opens it; folders navigate into the menu.
	isDir := false
	for _, row := range p.rows {
		if row.path == path {
			isDir = row.isDir
			break
		}
	}
	if !isDir {
		if err := mygo.Shell.OpenPath(path); err != nil {
			logPrint("open:", err)
		}
		p.win.Hide()
		return
	}
	p.current = path
	p.refresh()
}

func (p *popupMenu) view(c *ui.Context) {
	if c.Shortcut(0, ui.KeyEscape) {
		p.win.Hide()
	}
	t := c.Theme()

	// Fill gives the column the flyout's height, so Grow(1) on the list
	// has a bounded height to scroll within.
	ui.Column(c).Fill().Gap(4).Padding(6).Children(func() {
		if p.current != "" {
			ui.Text(c, p.current).TextColor(t.TextMuted).SingleLine()
		}

		list := ui.List(c, &p.list, len(p.rows)).Grow(1)
		list.Rows(func(row ui.ListRow) {
			item := p.rows[row.Index]
			ui.Row(c).Height(30).PaddingX(8).Gap(8).
				ContextMenu(func(m *ui.Menu) { p.contextMenu(m, item) }).
				Children(func() {
					name := item.name
					if item.isDir {
						name = "📁 " + name
					} else {
						name = "📄 " + name
					}
					ui.Text(c, name).Grow(1).SingleLine()
					if item.isDir && item.count > 0 {
						ui.Text(c, fmt.Sprintf("(%d)", item.count)).TextColor(t.TextMuted)
					}
				})
		})
		if p.selected >= 0 && p.selected < len(p.rows) {
			// 单击选中文件夹即可进入；双击/回车打开文件或进入文件夹。
			if list.Changed() && p.rows[p.selected].isDir {
				p.navigate(p.rows[p.selected].path)
			}
			if list.Submitted() {
				p.navigate(p.rows[p.selected].path)
			}
		}

		// Dropping folders from Explorer onto the menu adds them.
		dropZone := ui.Row(c).Height(28).PaddingX(8)
		if dropZone.FileDragOver() {
			dropZone.Background(t.Accent)
		}
		if files := dropZone.DroppedFiles(); files != nil {
			p.app.addFolders(files)
			p.current = ""
			p.refresh()
		}
		ui.Text(c, "可将文件夹拖放到此处添加").TextColor(t.TextMuted)

		// Indexing status line, so the popup also tells the user progress.
		indexing, scanned, total, _ := p.app.cache.Status()
		if indexing {
			ui.Text(c, fmt.Sprintf("正在建立索引 %d/%d（列表边看边更新）", scanned, total)).
				TextColor(t.TextMuted)
		} else if total > 0 {
			ui.Text(c, fmt.Sprintf("索引就绪 (%d)", total)).TextColor(t.TextMuted)
		}
	})
}

func (p *popupMenu) contextMenu(m *ui.Menu, item popupRow) {
	if m.Item("打开").Chosen() {
		if err := mygo.Shell.OpenPath(item.path); err != nil {
			logPrint("open:", err)
		}
	}
	if m.Item("打开方式...").Chosen() {
		if err := openWith(item.path); err != nil {
			logPrint("open with:", err)
		}
	}
	if m.Item("在文件夹中显示").Chosen() {
		mygo.Shell.ShowItemInFolder(item.path)
	}
	if m.Item("复制路径").Chosen() {
		mygo.Clipboard.WriteText(item.path)
	}
	m.Separator()
	if m.Item("上级目录").Disabled(!item.isDir || item.path == p.current).Chosen() {
		p.navigate(filepath.Dir(item.path))
	}
}

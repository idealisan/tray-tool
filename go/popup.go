package main

import (
	"fmt"
	"path/filepath"

	"github.com/egoist/mygo"
	"github.com/egoist/mygo/ui"
	"github.com/egoist/mygo/transfer"
)

// popupMenu is a self-drawn menu (mygo native UI) anchored to the tray icon.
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

	// A Focusable flyout closes itself on outside click; Close destroys the
	// window, so prevent it and hide instead, keeping it reusable.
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

// maxHeight returns the height available up to the top of the screen.
func (p *popupMenu) maxHeight() int {
	bounds := p.app.tray.Bounds()
	if bounds.Y > 100 {
		return bounds.Y - 12
	}
	displays := mygo.Screen.Displays()
	if len(displays) > 0 {
		return displays[0].WorkArea.Height - 40
	}
	return 800
}

func (p *popupMenu) refresh() {
	p.rows = buildPopupRows(p.app.cache, p.app.folders, p.current)
	p.selected = -1

	// Grow to fit the rows, up to the top of the screen (no smaller cap).
	height := 80 + len(p.rows)*30
	if height < 180 {
		height = 180
	}
	if top := p.maxHeight(); height > top {
		height = top
	}
	p.win.SetSize(340, height)
}

func (p *popupMenu) goUp() {
	if p.current == "" {
		return
	}
	p.current = filepath.Dir(p.current)
	p.refresh()
}

func (p *popupMenu) navigate(path string) {
	if path == "" || path == p.current {
		return
	}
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

	ui.Column(c).Fill().Gap(4).Padding(6).Children(func() {
		// Fixed navigation header: no path, just a "back" button.
		if ui.Button(c, "← 返回上一层").Disabled(p.current == "").Clicked() {
			p.goUp()
		}

		list := ui.List(c, &p.list, len(p.rows)).Grow(1)
		list.Rows(func(row ui.ListRow) {
			item := p.rows[row.Index]
			rowEl := ui.Row(c).Height(30).PaddingX(8).Gap(8)

			// Native OS context menu (Explorer's own verbs).
			if rowEl.RightClicked() {
				nativeContextMenuAsync(p.win.NativeHandle(), item.path)
			}

			// Drag this item out to other apps as a real file/folder (CF_HDROP).
			if data, err := transfer.FileData(item.path); err == nil {
				rowEl = rowEl.DragData(data)
			}

			rowEl.Children(func() {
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
			if list.Changed() && p.rows[p.selected].isDir {
				p.navigate(p.rows[p.selected].path)
			}
			if list.Submitted() {
				p.navigate(p.rows[p.selected].path)
			}
		}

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

		indexing, scanned, total, _ := p.app.cache.Status()
		if indexing {
			ui.Text(c, fmt.Sprintf("正在建立索引 %d/%d（列表边看边更新）", scanned, total)).
				TextColor(t.TextMuted)
		} else if total > 0 {
			ui.Text(c, fmt.Sprintf("索引就绪 (%d)", total)).TextColor(t.TextMuted)
		}
	})
}

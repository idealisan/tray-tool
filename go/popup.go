package main

import (
	"fmt"

	"github.com/egoist/mygo"
	"github.com/egoist/mygo/ui"
)

// popupMenu is a self-drawn menu (mygo native UI) anchored to the tray icon.
type popupMenu struct {
	win     *mygo.Window
	app     *app
	rows    []popupRow
	current string
	stack   []string // folders visited before current, for going back
	list    ui.ListState
}

func newPopupMenu(a *app, tray *mygo.Tray) *popupMenu {
	p := &popupMenu{app: a}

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
	p.stack = nil
	p.refresh()
	p.win.Show()
	p.win.Focus()
}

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
	if len(p.stack) == 0 {
		p.current = ""
		p.refresh()
		return
	}
	last := len(p.stack) - 1
	p.current = p.stack[last]
	p.stack = p.stack[:last]
	p.refresh()
}

func (p *popupMenu) openItem(path string, isDir bool) {
	if isDir {
		p.stack = append(p.stack, p.current)
		p.current = path
		p.refresh()
		return
	}
	if err := mygo.Shell.OpenPath(path); err != nil {
		logPrint("open:", err)
	}
	p.win.Hide()
}

func (p *popupMenu) view(c *ui.Context) {
	if c.Shortcut(0, ui.KeyEscape) {
		p.win.Hide()
	}
	t := c.Theme()

	ui.Column(c).Fill().Gap(4).Padding(6).Children(func() {
		if ui.Button(c, "← 返回上一层").Disabled(p.current == "").Clicked() {
			p.goUp()
		}

		ui.List(c, &p.list, len(p.rows)).Grow(1).Rows(func(r ui.ListRow) {
			item := p.rows[r.Index]
			path := item.path
			isDir := item.isDir

			// One rectangle: icon on the left, text on the right.
			row := ui.Row(c).Height(30).PaddingX(8).Gap(8)
			if r.Hovered() {
				row.Background(ui.RGBA(0, 0, 0, 24)) // 浅灰色悬停背景
			}
			if row.RightClicked() {
				nativeContextMenuAsync(p.win.NativeHandle(), path)
			}
			if row.Clicked() {
				p.openItem(path, isDir)
			}
			row.Children(func() {
				icon := "📄"
				if isDir {
					icon = "📁"
				}
				ui.Text(c, icon)
				ui.Text(c, item.name).Grow(1).SingleLine()
			})
		})

		drop := ui.Row(c).Height(24).PaddingX(8)
		if files := drop.DroppedFiles(); files != nil {
			p.app.addFolders(files)
			p.current = ""
			p.refresh()
		}
		ui.Text(c, "拖放文件夹到此处添加").TextColor(t.TextMuted)

		indexing, scanned, total, _ := p.app.cache.Status()
		if indexing {
			ui.Text(c, fmt.Sprintf("正在建立索引 %d/%d", scanned, total)).TextColor(t.TextMuted)
		} else if total > 0 {
			ui.Text(c, fmt.Sprintf("索引就绪 (%d)", total)).TextColor(t.TextMuted)
		}
	})
}

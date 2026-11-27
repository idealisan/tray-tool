package main

import (
	"github.com/egoist/mygo"
	"github.com/egoist/mygo/ui"
)

// settingsUI is the state of the preferences window.
type settingsUI struct {
	win     *mygo.Window
	folders []string
	selected int
	list    ui.ListState
	onSave  func([]string)
}

func newSettingsUI(onSave func([]string)) *settingsUI {
	s := &settingsUI{selected: -1, onSave: onSave}
	s.list.Selected = &s.selected
	s.list.Label = func(row int) string { return s.folders[row] }
	return s
}

func (s *settingsUI) view(c *ui.Context) {
	t := c.Theme()
	ui.Column(c).Gap(12).Padding(16).Children(func() {
		ui.Text(c, "已选择的文件夹（左键托盘图标可展开其内容）：").TextColor(t.TextMuted)

		ui.List(c, &s.list, len(s.folders), func(i int) {
			ui.Text(c, s.folders[i]).Padding(6, 8)
		}).Grow(1).MinHeight(160)

		if s.selected < 0 || s.selected >= len(s.folders) {
			ui.Text(c, "未选择文件夹").TextColor(t.TextMuted)
		} else {
			ui.Text(c, s.folders[s.selected]).TextColor(t.TextMuted).SingleLine()
		}

		ui.Row(c).Gap(8).Children(func() {
			if ui.Button(c, "添加...").Clicked() {
				s.addFolders()
			}
			if ui.Button(c, "删除").Disabled(s.selected < 0 || s.selected >= len(s.folders)).Clicked() {
				s.removeSelected()
			}
			ui.Spacer(c)
			if ui.Button(c, "取消").Clicked() {
				s.win.Hide()
			}
			if ui.PrimaryButton(c, "确定").Clicked() {
				if s.onSave != nil {
					s.onSave(append([]string(nil), s.folders...))
				}
				s.win.Hide()
			}
		})
	})
}

func (s *settingsUI) addFolders() {
	folders, err := mygo.Dialog.Open(mygo.OpenDialogOptions{
		Parent:    s.win,
		Title:     "选择文件夹",
		Directory: true,
		Multiple:  true,
	})
	if err != nil || len(folders) == 0 {
		return
	}
	for _, folder := range folders {
		exists := false
		for _, existing := range s.folders {
			if existing == folder {
				exists = true
				break
			}
		}
		if !exists {
			s.folders = append(s.folders, folder)
		}
	}
}

func (s *settingsUI) removeSelected() {
	if s.selected >= 0 && s.selected < len(s.folders) {
		s.folders = append(s.folders[:s.selected], s.folders[s.selected+1:]...)
		s.selected = -1
	}
}

func (s *settingsUI) Open(folders []string) {
	s.folders = append([]string(nil), folders...)
	s.selected = -1
	s.win.Show()
	s.win.Focus()
}

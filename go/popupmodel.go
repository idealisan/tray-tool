package main

import (
	"path/filepath"
	"sort"
	"strings"
)

// popupRow is one row of the self-drawn popup menu.
type popupRow struct {
	name    string
	path    string
	isDir   bool
	count   int // number of children (folders only for dirs)
	hasKids bool
}

// buildPopupRows flattens the cached folder tree into rows for ui.List.
// It only reads the in-memory cache.
func buildPopupRows(cache *folderCache, folders []string, current string) []popupRow {
	var rows []popupRow

	if current == "" {
		for _, folder := range folders {
			entries := cache.Get(folder)
			count := 0
			for _, e := range entries {
				if e.isDir {
					count++
				}
			}
			rows = append(rows, popupRow{
				name: leafName(folder), path: folder, isDir: true,
				count: count, hasKids: count > 0,
			})
		}
		sort.Slice(rows, func(i, j int) bool {
			return strings.ToLower(rows[i].name) < strings.ToLower(rows[j].name)
		})
		return rows
	}

	rows = append(rows, popupRow{name: "..", path: filepath.Dir(current), isDir: true})
	for _, e := range cache.Get(current) {
		count := 0
		if e.isDir {
			for _, child := range cache.Get(e.path) {
				if child.isDir {
					count++
				}
			}
		}
		rows = append(rows, popupRow{
			name: e.name, path: e.path, isDir: e.isDir,
			count: count, hasKids: e.isDir && count > 0,
		})
	}
	return rows
}

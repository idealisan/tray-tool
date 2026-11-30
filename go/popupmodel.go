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
	depth   int
	hasKids bool
}

// buildPopupRows flattens the cached folder tree into rows for ui.List.
// It only reads the in-memory cache. "up" rows let the user navigate back.
func buildPopupRows(cache *folderCache, folders []string, current string) []popupRow {
	var rows []popupRow

	if current == "" {
		// Root: show configured folders first.
		for _, folder := range folders {
			rows = append(rows, popupRow{
				name: leafName(folder), path: folder, isDir: true, depth: 0,
				hasKids: len(cache.Get(folder)) > 0,
			})
		}
		sort.Slice(rows, func(i, j int) bool {
			return strings.ToLower(rows[i].name) < strings.ToLower(rows[j].name)
		})
		return rows
	}

	rows = append(rows, popupRow{name: "..", path: filepath.Dir(current), isDir: true, depth: -1})
	for _, e := range cache.Get(current) {
		rows = append(rows, popupRow{
			name: e.name, path: e.path, isDir: e.isDir, depth: 0,
			hasKids: e.isDir && len(cache.Get(e.path)) > 0,
		})
	}
	return rows
}

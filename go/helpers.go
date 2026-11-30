package main

import (
	"log"
	"os"
	"path/filepath"
)

func logPrint(v ...any) { log.Println(v...) }

// addFolders adds folders (ignoring duplicates and files) and persists.
func (a *app) addFolders(paths []string) {
	changed := false
	for _, path := range paths {
		info, err := os.Stat(path)
		if err != nil || !info.IsDir() {
			continue
		}
		exists := false
		for _, existing := range a.folders {
			if existing == path {
				exists = true
				break
			}
		}
		if !exists {
			a.folders = append(a.folders, filepath.Clean(path))
			changed = true
		}
	}
	if changed {
		if err := saveFolders(a.folders); err != nil {
			logPrint("save folders:", err)
		}
		a.cache.SetFolders(a.folders)
	}
}

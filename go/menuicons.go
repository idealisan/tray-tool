package main

import (
	"os"
	"path/filepath"
	"strings"
	"sync"

	"github.com/egoist/mygo"
)

// menuState holds menu icons decoded by mygo. Icons are produced in the
// background and only read when a menu is built, so opening a menu never
// touches the disk or the shell icon cache.
type menuState struct {
	mu         sync.RWMutex
	folderIcon *mygo.MenuIcon
	fileIcon   *mygo.MenuIcon
	typeIcons  map[string]*mygo.MenuIcon
}

func newMenuState() *menuState {
	s := &menuState{typeIcons: make(map[string]*mygo.MenuIcon)}
	// Generate the generic icons up front (two icons only).
	s.addFolderIcon()
	s.addFileIcon()
	return s
}

func (s *menuState) addFolderIcon() {
	if home, err := os.UserHomeDir(); err == nil {
		if data, err := mygo.Shell.FileIcon(home, 32); err == nil {
			if mi, err := mygo.NewMenuIcon(data, false); err == nil {
				s.mu.Lock()
				s.folderIcon = mi
				s.mu.Unlock()
				return
			}
		}
	}
	if mi, err := mygo.NewMenuIcon(systemIconPNG("", true), false); err == nil {
		s.mu.Lock()
		s.folderIcon = mi
		s.mu.Unlock()
	}
}

func (s *menuState) addFileIcon() {
	if data, err := mygo.Shell.TypeIcon(".txt", 32); err == nil {
		if mi, err := mygo.NewMenuIcon(data, false); err == nil {
			s.mu.Lock()
			s.fileIcon = mi
			s.mu.Unlock()
			return
		}
	}
	if mi, err := mygo.NewMenuIcon(systemIconPNG("x.txt", false), false); err == nil {
		s.mu.Lock()
		s.fileIcon = mi
		s.mu.Unlock()
	}
}

// iconFor only reads the cache; it never calls into the shell.
func (s *menuState) iconFor(e entry) *mygo.MenuIcon {
	s.mu.RLock()
	defer s.mu.RUnlock()

	if e.isDir {
		return s.folderIcon
	}
	ext := strings.ToLower(filepath.Ext(e.name))
	if ext == "" {
		return s.fileIcon
	}
	if icon, ok := s.typeIcons[ext]; ok {
		return icon
	}
	return s.fileIcon
}

// hasIcon reports whether the cache already has an icon for ext.
func (s *menuState) hasIcon(ext string) bool {
	s.mu.RLock()
	defer s.mu.RUnlock()
	_, ok := s.typeIcons[ext]
	return ok
}

// generateIcon produces one extension's icon on the main thread (mygo
// requires it) and stores it in the cache. Called by the background worker.
func (s *menuState) generateIcon(ext string) {
	var mi *mygo.MenuIcon
	mygo.RunOnMain(func() {
		if data, err := mygo.Shell.TypeIcon(ext, 32); err == nil {
			mi, _ = mygo.NewMenuIcon(data, false)
		}
	})
	if mi != nil {
		s.mu.Lock()
		s.typeIcons[ext] = mi
		s.mu.Unlock()
	}
}

// collectExtensions gathers the distinct extensions present in the cache.
func collectExtensions(cache *folderCache) []string {
	seen := make(map[string]bool)
	cache.mu.RLock()
	defer cache.mu.RUnlock()
	for _, entries := range cache.entries {
		for _, e := range entries {
			if e.isDir {
				continue
			}
			ext := strings.ToLower(filepath.Ext(e.name))
			if ext != "" && !seen[ext] {
				seen[ext] = true
			}
		}
	}
	result := make([]string, 0, len(seen))
	for ext := range seen {
		result = append(result, ext)
	}
	return result
}

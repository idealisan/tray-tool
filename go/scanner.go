package main

import (
	"os"
	"path/filepath"
	"sort"
	"strings"
	"sync"
	"time"
)

const (
	maxDepth        = 8
	maxItemsPerDir  = 150
	refreshInterval = 15 * time.Second
)

type entry struct {
	name  string
	path  string
	isDir bool
}

// folderCache is a snapshot of a folder's children, prepared in the
// background so opening the tray menu never touches the disk.
type folderCache struct {
	mu      sync.RWMutex
	folders []string
	entries map[string][]entry
	stop    chan struct{}
	done    chan struct{}
}

func newFolderCache(folders []string) *folderCache {
	c := &folderCache{
		folders: append([]string(nil), folders...),
		entries: make(map[string][]entry),
		stop:    make(chan struct{}),
		done:    make(chan struct{}),
	}
	go c.loop()
	return c
}

func (c *folderCache) SetFolders(folders []string) {
	c.mu.Lock()
	c.folders = append([]string(nil), folders...)
	c.mu.Unlock()
	c.rescan()
}

func (c *folderCache) Close() {
	close(c.stop)
	<-c.done
}

func (c *folderCache) Get(folder string) []entry {
	c.mu.RLock()
	defer c.mu.RUnlock()
	return append([]entry(nil), c.entries[folder]...)
}

func (c *folderCache) loop() {
	defer close(c.done)
	ticker := time.NewTicker(refreshInterval)
	defer ticker.Stop()

	c.rescan()
	for {
		select {
		case <-c.stop:
			return
		case <-ticker.C:
			c.rescan()
		}
	}
}

func (c *folderCache) rescan() {
	c.mu.RLock()
	folders := append([]string(nil), c.folders...)
	c.mu.RUnlock()

	result := make(map[string][]entry)
	for _, folder := range folders {
		scanFolder(folder, maxDepth, result)
	}

	c.mu.Lock()
	c.entries = result
	c.mu.Unlock()
}

func scanFolder(folder string, depth int, result map[string][]entry) {
	if depth <= 0 {
		return
	}

	items, err := os.ReadDir(folder)
	if err != nil {
		return
	}

	sort.Slice(items, func(i, j int) bool {
		a, b := items[i], items[j]
		if a.IsDir() != b.IsDir() {
			return a.IsDir()
		}
		return strings.ToLower(a.Name()) < strings.ToLower(b.Name())
	})

	entries := make([]entry, 0, min(len(items), maxItemsPerDir))
	var subDirs []string
	for _, item := range items {
		if len(entries) >= maxItemsPerDir {
			break
		}
		full := filepath.Join(folder, item.Name())
		isDir := item.IsDir()
		entries = append(entries, entry{name: item.Name(), path: full, isDir: isDir})
		if isDir && depth > 1 {
			subDirs = append(subDirs, full)
		}
	}

	result[folder] = entries
	for _, sub := range subDirs {
		scanFolder(sub, depth-1, result)
	}
}

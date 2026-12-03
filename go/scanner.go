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

// folderCache is a snapshot of folders prepared in the background so
// opening the popup never touches the disk. It also tracks indexing
// progress for the tray tooltip.
type folderCache struct {
	mu       sync.RWMutex
	folders  []string
	entries  map[string][]entry
	stop     chan struct{}
	done     chan struct{}
	req      chan struct{}
	indexing bool
	scanned  int
	total    int
	lastScan time.Time
}

func newFolderCache(folders []string) *folderCache {
	c := &folderCache{
		folders: append([]string(nil), folders...),
		entries: make(map[string][]entry),
		stop:    make(chan struct{}),
		done:    make(chan struct{}),
		req:     make(chan struct{}, 1),
	}
	go c.loop()
	return c
}

func (c *folderCache) SetFolders(folders []string) {
	c.mu.Lock()
	c.folders = append([]string(nil), folders...)
	c.mu.Unlock()
	select {
	case c.req <- struct{}{}:
	default:
	}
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

// Has reports whether the folder has been scanned at least once.
func (c *folderCache) Has(folder string) bool {
	c.mu.RLock()
	defer c.mu.RUnlock()
	_, ok := c.entries[folder]
	return ok
}

// Status reports indexing progress for the tooltip.
func (c *folderCache) Status() (indexing bool, scanned, total int, last time.Time) {
	c.mu.RLock()
	defer c.mu.RUnlock()
	return c.indexing, c.scanned, c.total, c.lastScan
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
		case <-c.req:
			c.rescan()
		}
	}
}

func (c *folderCache) rescan() {
	c.mu.RLock()
	folders := append([]string(nil), c.folders...)
	c.mu.RUnlock()

	// Build a plan of directories so progress can be reported.
	var plan []string
	var collect func(path string, depth int)
	collect = func(path string, depth int) {
		if depth > maxDepth {
			return
		}
		plan = append(plan, path)
		items, err := os.ReadDir(path)
		if err != nil {
			return
		}
		for _, item := range items {
			if item.IsDir() && depth < maxDepth {
				collect(filepath.Join(path, item.Name()), depth+1)
			}
		}
	}
	for _, folder := range folders {
		collect(folder, 1)
	}

	c.mu.Lock()
	c.indexing = true
	c.scanned = 0
	c.total = len(plan)
	c.entries = make(map[string][]entry, len(plan))
	c.mu.Unlock()

	result := make(map[string][]entry, len(plan))
	for i, dir := range plan {
		result[dir] = listDirectory(dir)
		c.mu.Lock()
		c.entries = result
		c.scanned = i + 1
		c.mu.Unlock()
	}

	c.mu.Lock()
	c.indexing = false
	c.lastScan = time.Now()
	c.mu.Unlock()
}

func listDirectory(folder string) []entry {
	items, err := os.ReadDir(folder)
	if err != nil {
		return nil
	}

	sort.Slice(items, func(i, j int) bool {
		a, b := items[i], items[j]
		if a.IsDir() != b.IsDir() {
			return a.IsDir()
		}
		return strings.ToLower(a.Name()) < strings.ToLower(b.Name())
	})

	entries := make([]entry, 0, min(len(items), maxItemsPerDir))
	for _, item := range items {
		if len(entries) >= maxItemsPerDir {
			break
		}
		full := filepath.Join(folder, item.Name())
		entries = append(entries, entry{name: item.Name(), path: full, isDir: item.IsDir()})
	}
	return entries
}

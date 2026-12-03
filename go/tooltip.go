package main

import (
	"fmt"
	"time"
)

// tooltipWorker keeps the tray tooltip in sync with indexing progress,
// so the user can always tell whether indexing is still running.
type tooltipWorker struct {
	stop chan struct{}
	done chan struct{}
}

func newTooltipWorker(tray interface{ SetToolTip(string) }, cache *folderCache, folders func() []string) *tooltipWorker {
	w := &tooltipWorker{stop: make(chan struct{}), done: make(chan struct{})}
	go w.loop(tray, cache, folders)
	return w
}

func (w *tooltipWorker) Close() {
	close(w.stop)
	<-w.done
}

func (w *tooltipWorker) loop(tray interface{ SetToolTip(string) }, cache *folderCache, folders func() []string) {
	defer close(w.done)
	ticker := time.NewTicker(500 * time.Millisecond)
	defer ticker.Stop()

	last := ""
	update := func() {
		text := tooltipText(cache, folders())
		if text != last {
			tray.SetToolTip(text)
			last = text
		}
	}
	update()
	for {
		select {
		case <-w.stop:
			return
		case <-ticker.C:
			update()
		}
	}
}

func tooltipText(cache *folderCache, folders []string) string {
	prefix := "文件夹快捷入口"
	if len(folders) == 0 {
		return prefix + " - 尚未配置文件夹"
	}
	indexing, scanned, total, _ := cache.Status()
	if indexing {
		return fmt.Sprintf("%s - 正在建立索引 (%d / %d)", prefix, scanned, total)
	}
	// Count configured folders that already have a cached listing.
	ready := 0
	for _, folder := range folders {
		if cache.Has(folder) {
			ready++
		}
	}
	return fmt.Sprintf("%s - 索引就绪 (%d 个文件夹)", prefix, ready)
}

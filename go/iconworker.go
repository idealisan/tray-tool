package main

import (
	"time"
)

// iconWorker fills the menu icon cache in the background, one icon at a
// time, so a click never waits on the shell icon cache.
type iconWorker struct {
	stop chan struct{}
	done chan struct{}
}

func newIconWorker(cache *folderCache, icons *menuState) *iconWorker {
	w := &iconWorker{stop: make(chan struct{}), done: make(chan struct{})}
	go w.loop(cache, icons)
	return w
}

func (w *iconWorker) Close() {
	close(w.stop)
	<-w.done
}

func (w *iconWorker) loop(cache *folderCache, icons *menuState) {
	defer close(w.done)

	// Let the first directory scan finish, then generate icons gradually.
	select {
	case <-time.After(time.Second):
	case <-w.stop:
		return
	}

	for {
		generated := false
		for _, ext := range collectExtensions(cache) {
			if icons.hasIcon(ext) {
				continue
			}
			select {
			case <-w.stop:
				return
			default:
			}
			icons.generateIcon(ext)
			generated = true
			// Small pause so the main thread stays responsive.
			select {
			case <-time.After(20 * time.Millisecond):
			case <-w.stop:
				return
			}
		}
		if !generated {
			select {
			case <-time.After(2 * time.Second):
			case <-w.stop:
				return
			}
		}
	}
}

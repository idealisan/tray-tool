//go:build windows

package main

import "syscall"

// detachConsole releases the console Windows attaches to a GUI process that
// was started from a terminal. Combined with -H=windowsgui this guarantees
// no console window is created or kept.
func detachConsole() {
	kernel32 := syscall.NewLazyDLL("kernel32.dll")
	free := kernel32.NewProc("FreeConsole")
	free.Call()
}

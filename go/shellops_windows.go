//go:build windows

package main

import (
	"fmt"
	"syscall"
	"unsafe"

	"github.com/egoist/mygo"
)

var procShellExecuteW = syscall.NewLazyDLL("shell32.dll").NewProc("ShellExecuteW")

// openWith shows the system "Open with..." dialog for path.
func openWith(path string) error {
	verb, err := syscall.UTF16PtrFromString("openas")
	if err != nil {
		return err
	}
	file, err := syscall.UTF16PtrFromString(path)
	if err != nil {
		return err
	}
	var result uintptr
	mygo.RunOnMain(func() {
		result, _, _ = procShellExecuteW.Call(0,
			uintptr(unsafe.Pointer(verb)),
			uintptr(unsafe.Pointer(file)),
			0, 0, 1) // SW_SHOWNORMAL
	})
	if result <= 32 {
		return fmt.Errorf("open as %q: %d", path, result)
	}
	return nil
}

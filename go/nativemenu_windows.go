//go:build windows

package main

import (
	"syscall"
	"unsafe"

	"github.com/egoist/mygo"
)

type guid struct {
	data1 uint32
	data2 uint16
	data3 uint16
	data4 [8]byte
}

var (
	iidIContextMenu = guid{0x000214e4, 0, 0, [8]byte{0xc0, 0, 0, 0, 0, 0, 0, 0x46}}

	nmShell32 = syscall.NewLazyDLL("shell32.dll")
	nmUser32  = syscall.NewLazyDLL("user32.dll")
	nmOle32   = syscall.NewLazyDLL("ole32.dll")

	procSHParseDisplayName = nmShell32.NewProc("SHParseDisplayName")
	procSHGetDesktopFolder = nmShell32.NewProc("SHGetDesktopFolder")
	procCreatePopupMenu    = nmUser32.NewProc("CreatePopupMenu")
	procTrackPopupMenuEx   = nmUser32.NewProc("TrackPopupMenuEx")
	procDestroyMenu        = nmUser32.NewProc("DestroyMenu")
	procGetCursorPos       = nmUser32.NewProc("GetCursorPos")
	procCoTaskMemFree      = nmOle32.NewProc("CoTaskMemFree")
)

type point struct{ x, y int32 }

type cmInvokeCommandInfoEx struct {
	cbSize        uint32
	fMask         uint32
	hwnd          uintptr
	lpVerb        uintptr
	lpParameters  uintptr
	lpDirectory   uintptr
	nShow         int32
	_             uint32 // padding on 64-bit
	lpVerbW       uintptr
	lpParametersW uintptr
	lpDirectoryW  uintptr
	ptInvoke      point
}

func comMethod(p uintptr, index int) uintptr {
	vtbl := *(*uintptr)(unsafe.Pointer(p))
	return *(*uintptr)(unsafe.Pointer(vtbl + uintptr(index)*unsafe.Sizeof(uintptr(0))))
}

func comCall(fn uintptr, args ...uintptr) uintptr {
	values := make([]uintptr, 9)
	copy(values, args)
	r, _, _ := syscall.Syscall9(fn, uintptr(len(args)),
		values[0], values[1], values[2], values[3], values[4],
		values[5], values[6], values[7], values[8])
	return r
}

// showNativeContextMenu shows Explorer's own context menu for path at the
// current pointer position, using IContextMenu through pure-Go COM calls.
func showNativeContextMenu(hwnd uintptr, path string) {
	// Never let a shell/COM failure take down the tray app.
	defer func() { _ = recover() }()

	name, err := syscall.UTF16PtrFromString(path)
	if err != nil {
		return
	}

	var pidl uintptr
	r, _, _ := procSHParseDisplayName.Call(uintptr(unsafe.Pointer(name)), 0,
		uintptr(unsafe.Pointer(&pidl)), 0, 0)
	if r != 0 || pidl == 0 {
		return
	}
	defer procCoTaskMemFree.Call(pidl)

	var desktop uintptr
	r, _, _ = procSHGetDesktopFolder.Call(uintptr(unsafe.Pointer(&desktop)))
	if r != 0 || desktop == 0 {
		return
	}
	defer comCall(comMethod(desktop, 2), desktop) // Release

	var cm uintptr
	// IShellFolder::GetUIObjectOf(this, hwnd, cidl, apidl, riid, reserved, ppv)
	hr := comCall(comMethod(desktop, 10), desktop, hwnd, 1,
		uintptr(unsafe.Pointer(&pidl)),
		uintptr(unsafe.Pointer(&iidIContextMenu)), 0, uintptr(unsafe.Pointer(&cm)))
	if hr != 0 || cm == 0 {
		return
	}
	defer comCall(comMethod(cm, 2), cm) // Release

	menu, _, _ := procCreatePopupMenu.Call()
	if menu == 0 {
		return
	}
	defer procDestroyMenu.Call(menu)

	// QueryContextMenu(hmenu, indexMenu=0, idCmdFirst=1, idCmdLast=0x7FFF, CMF_NORMAL)
	hr = comCall(comMethod(cm, 3), cm, menu, 0, 1, 0x7FFF, 0)
	if hr>>16 != 0 { // HRESULT failure
		return
	}

	var pt point
	procGetCursorPos.Call(uintptr(unsafe.Pointer(&pt)))

	const tpmReturnCmd = 0x0100
	cmd, _, _ := procTrackPopupMenuEx.Call(menu, tpmReturnCmd, uintptr(pt.x), uintptr(pt.y), hwnd, 0)
	if cmd == 0 {
		return
	}

	const (
		cmicMaskUnicode  = 0x00000004
		cmicMaskPtInvoke = 0x00002000
	)
	verb := uintptr(cmd - 1) // MAKEINTRESOURCEA/W(cmd - idCmdFirst)
	info := cmInvokeCommandInfoEx{
		cbSize:   uint32(unsafe.Sizeof(cmInvokeCommandInfoEx{})),
		fMask:    cmicMaskUnicode | cmicMaskPtInvoke,
		hwnd:     hwnd,
		lpVerb:   verb,
		lpVerbW:  verb,
		nShow:    1, // SW_SHOWNORMAL
		ptInvoke: pt,
	}
	comCall(comMethod(cm, 4), cm, uintptr(unsafe.Pointer(&info)))
}

// nativeContextMenuAsync defers the modal menu until after the current frame.
func nativeContextMenuAsync(hwnd uintptr, path string) {
	go func() {
		mygo.RunOnMain(func() {
			showNativeContextMenu(hwnd, path)
		})
	}()
}

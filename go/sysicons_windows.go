//go:build windows

package main

import (
	"bytes"
	"image"
	"image/color"
	"image/png"
	"syscall"
	"unsafe"

	"golang.org/x/sys/windows"
)

const (
	shgfiIcon              = 0x000000100
	shgfiSmallIcon         = 0x000000001
	shgfiUseFileAttributes = 0x000000010
	fileAttributeNormal    = 0x000000080
	fileAttributeDirectory = 0x000000010

	dibRGBColors = 0
	biRGB        = 0
)

var (
	shell32 = windows.NewLazySystemDLL("shell32.dll")
	user32  = windows.NewLazySystemDLL("user32.dll")
	gdi32   = windows.NewLazySystemDLL("gdi32.dll")

	procSHGetFileInfo = shell32.NewProc("SHGetFileInfoW")
	procDestroyIcon   = user32.NewProc("DestroyIcon")
	procGetIconInfo   = user32.NewProc("GetIconInfo")
	procGetObjectW    = gdi32.NewProc("GetObjectW")
	procGetDIBits     = gdi32.NewProc("GetDIBits")
	procDeleteObject  = gdi32.NewProc("DeleteObject")
	procGetDC         = user32.NewProc("GetDC")
	procReleaseDC     = user32.NewProc("ReleaseDC")
)

type shFileInfoW struct {
	hIcon       uintptr
	iIcon       int32
	dwAttributes uint32
	szDisplayName [260]uint16
	szTypeName    [80]uint16
}

type iconInfo struct {
	fIcon    int32
	xHotspot uint32
	yHotspot uint32
	hbmMask  uintptr
	hbmColor uintptr
}

type bitmap struct {
	bmType       int32
	bmWidth      int32
	bmHeight     int32
	bmWidthBytes int32
	bmPlanes     uint16
	bmBitsPixel  uint16
	bmBits       uintptr
}

type bitmapInfoHeader struct {
	biSize          uint32
	biWidth         int32
	biHeight        int32
	biPlanes        uint16
	biBitCount      uint16
	biCompression   uint32
	biSizeImage     uint32
	biXPelsPerMeter int32
	biYPelsPerMeter int32
	biClrUsed       uint32
	biClrImportant  uint32
}

type bitmapInfo struct {
	header  bitmapInfoHeader
	colors  [256]uint32
}

// systemIconPNG asks the shell for the icon associated with path and returns
// it as PNG bytes. SHGetFileInfoW reads the system icon cache, so no file
// icon resource is decoded by us.
func systemIconPNG(path string, isDir bool) []byte {
	name, err := syscall.UTF16PtrFromString(path)
	if err != nil {
		return nil
	}

	var info shFileInfoW
	attr := uint32(fileAttributeNormal)
	if isDir {
		attr = fileAttributeDirectory
	}
	flags := uintptr(shgfiIcon | shgfiSmallIcon | shgfiUseFileAttributes)
	ret, _, _ := procSHGetFileInfo.Call(
		uintptr(unsafe.Pointer(name)),
		uintptr(attr),
		uintptr(unsafe.Pointer(&info)),
		uintptr(unsafe.Sizeof(info)),
		flags,
	)
	if ret == 0 || info.hIcon == 0 {
		return nil
	}
	defer procDestroyIcon.Call(info.hIcon)

	return iconToPNG(info.hIcon)
}

func iconToPNG(icon uintptr) []byte {
	var ii iconInfo
	if r, _, _ := procGetIconInfo.Call(icon, uintptr(unsafe.Pointer(&ii))); r == 0 {
		return nil
	}
	defer func() {
		if ii.hbmMask != 0 {
			procDeleteObject.Call(ii.hbmMask)
		}
		if ii.hbmColor != 0 {
			procDeleteObject.Call(ii.hbmColor)
		}
	}()

	hbm := ii.hbmColor
	if hbm == 0 {
		hbm = ii.hbmMask // monochrome icon
	}

	var bm bitmap
	if r, _, _ := procGetObjectW.Call(hbm, uintptr(unsafe.Sizeof(bm)), uintptr(unsafe.Pointer(&bm))); r == 0 {
		return nil
	}
	w, h := int(bm.bmWidth), int(bm.bmHeight)
	if w <= 0 || h <= 0 || w > 256 || h > 256 {
		return nil
	}

	screen, _, _ := procGetDC.Call(0)
	defer procReleaseDC.Call(0, screen)

	pixels := make([]byte, w*h*4)
	var bi bitmapInfo
	bi.header.biSize = uint32(unsafe.Sizeof(bi.header))
	bi.header.biWidth = int32(w)
	bi.header.biHeight = -int32(h) // top-down
	bi.header.biPlanes = 1
	bi.header.biBitCount = 32
	bi.header.biCompression = biRGB
	if r, _, _ := procGetDIBits.Call(screen, hbm, 0, uintptr(h),
		uintptr(unsafe.Pointer(&pixels[0])), uintptr(unsafe.Pointer(&bi)), uintptr(dibRGBColors)); r == 0 {
		return nil
	}

	img := image.NewRGBA(image.Rect(0, 0, w, h))
	anyAlpha := false
	for y := 0; y < h; y++ {
		for x := 0; x < w; x++ {
			off := (y*w + x) * 4
			b, g, r, a := pixels[off], pixels[off+1], pixels[off+2], pixels[off+3]
			if a != 0 && a != 255 {
				anyAlpha = true
			}
			img.SetRGBA(x, y, color.RGBA{R: r, G: g, B: b, A: a})
		}
	}

	// Some cached icons have no meaningful alpha; fall back to the mask.
	if !anyAlpha && ii.hbmMask != 0 {
		applyMask(img, ii.hbmMask, w, h, screen)
	}

	var buf bytes.Buffer
	if err := png.Encode(&buf, img); err != nil {
		return nil
	}
	return buf.Bytes()
}

func applyMask(img *image.RGBA, mask uintptr, w, h int, screen uintptr) {
	stride := ((w + 31) / 32) * 4
	bits := make([]byte, stride*h)
	var bi bitmapInfo
	bi.header.biSize = uint32(unsafe.Sizeof(bi.header))
	bi.header.biWidth = int32(w)
	bi.header.biHeight = -int32(h)
	bi.header.biPlanes = 1
	bi.header.biBitCount = 1
	bi.header.biCompression = biRGB
	if r, _, _ := procGetDIBits.Call(screen, mask, 0, uintptr(h),
		uintptr(unsafe.Pointer(&bits[0])), uintptr(unsafe.Pointer(&bi)), uintptr(dibRGBColors)); r == 0 {
		return
	}
	for y := 0; y < h; y++ {
		for x := 0; x < w; x++ {
			bit := bits[y*stride+x/8] & (0x80 >> uint(x%8))
			if bit == 0 {
				img.SetRGBA(x, y, color.RGBA{A: 255})
			}
		}
	}
}

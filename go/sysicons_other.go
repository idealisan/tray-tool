//go:build !windows

package main

// On non-Windows platforms fall back to the hand-drawn icons.
func systemIconPNG(path string, isDir bool) []byte {
	if isDir {
		return makeFolderPNG()
	}
	return makeFilePNG()
}

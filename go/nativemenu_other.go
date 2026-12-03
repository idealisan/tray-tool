//go:build !windows

package main

func nativeContextMenuAsync(hwnd uintptr, path string) {}

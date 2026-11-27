package main

import "path/filepath"

func leafName(path string) string {
	return filepath.Base(filepath.Clean(path))
}

//go:build !windows

package main

import "github.com/egoist/mygo"

func openWith(path string) error { return mygo.Shell.OpenPath(path) }

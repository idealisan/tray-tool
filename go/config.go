package main

import (
	"bufio"
	"bytes"
	"os"
	"path/filepath"
	"strings"
)

// configPath returns %APPDATA%\TrayTool\folders.txt on Windows, and
// ~/.config/TrayTool/folders.txt elsewhere.
func configPath() string {
	if appData := os.Getenv("APPDATA"); appData != "" {
		return filepath.Join(appData, "TrayTool", "folders.txt")
	}
	home, err := os.UserHomeDir()
	if err != nil {
		return "folders.txt"
	}
	return filepath.Join(home, ".config", "TrayTool", "folders.txt")
}

// loadFolders reads one folder path per line (UTF-8). Invalid lines are skipped.
func loadFolders() []string {
	data, err := os.ReadFile(configPath())
	if err != nil {
		return nil
	}

	var folders []string
	scanner := bufio.NewScanner(bytes.NewReader(data))
	for scanner.Scan() {
		line := strings.TrimRight(scanner.Text(), "\r")
		if line != "" {
			folders = append(folders, line)
		}
	}
	return folders
}

// saveFolders writes one folder path per line as UTF-8 (no BOM).
func saveFolders(folders []string) error {
	path := configPath()
	if err := os.MkdirAll(filepath.Dir(path), 0o755); err != nil {
		return err
	}

	file, err := os.Create(path)
	if err != nil {
		return err
	}
	defer file.Close()

	writer := bufio.NewWriter(file)
	for _, folder := range folders {
		if _, err := writer.WriteString(folder + "\n"); err != nil {
			return err
		}
	}
	return writer.Flush()
}

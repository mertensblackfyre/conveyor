package main

import (
	"fmt"
	"io"
	"os"
	"path/filepath"
	"time"
)

func Backup() {
	date := time.Now().Format("2006-01-02")

	for category, folderMap := range folders {
		for folder, sourcePath := range folderMap {
			sourcePath = home_path(sourcePath)
			backupSubfolder := filepath.Join(backupPath, category, folder)
			backupFolder := filepath.Join(backupSubfolder, fmt.Sprintf("%s-%s", folder, date))

			srcInfo, err := os.Stat(sourcePath)
			if err != nil {
				fmt.Printf("Warning: '%s' not found\n", sourcePath)
				continue
			}

			if srcInfo.IsDir() {
				if err := copy_dir(sourcePath, backupFolder); err != nil {
					fmt.Printf("Error backing up %s: %v\n", sourcePath, err)
					continue
				}
			} else {
				os.MkdirAll(backupFolder, 0755)
				fileName := filepath.Base(sourcePath)
				backupFilePath := filepath.Join(backupFolder, fileName)
				if err := copy_file(sourcePath, backupFilePath); err != nil {
					fmt.Printf("Error backing up %s: %v\n", sourcePath, err)
					continue
				}
			}

			fmt.Printf("Backed up: %s → %s\n", sourcePath, backupFolder)
		}
	}

	fmt.Println("Backup complete")
}

func home_path(path string) string {
	home, err := os.UserHomeDir()
	if err != nil {
		return path
	}
	if path[:2] == "~/" {
		return filepath.Join(home, path[2:])
	}
	return path
}
func copy_dir(src, dst string) error {
	srcInfo, err := os.Stat(src)
	if err != nil {
		return err
	}

	if err := os.MkdirAll(dst, srcInfo.Mode()); err != nil {
		return err
	}

	entries, err := os.ReadDir(src)
	if err != nil {
		return err
	}

	for _, entry := range entries {
		srcPath := filepath.Join(src, entry.Name())
		dstPath := filepath.Join(dst, entry.Name())

		if entry.IsDir() {
			if err := copy_dir(srcPath, dstPath); err != nil {
				return err
			}
		} else {
			if err := copy_file(srcPath, dstPath); err != nil {
				return err
			}
		}
	}
	return nil
}

func copy_file(src, dst string) error {
	srcFile, err := os.Open(src)
	if err != nil {
		return err
	}
	defer srcFile.Close()

	dstFile, err := os.Create(dst)
	if err != nil {
		return err
	}
	defer dstFile.Close()

	_, err = io.Copy(dstFile, srcFile)
	return err
}

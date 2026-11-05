package main

import (
	"fmt"
	"log"

	"github.com/t3rm1n4l/go-mega"
)

func UploadMega() {
	m := mega.New()

	// 2. Log in with your MEGA credentials
	email := "your-email@example.com"
	password := "your-password"
	if err := m.Login(email, password); err != nil {
		log.Fatalf("Login failed: %v", err)
	}

	if err := m.GetFileSystem(); err != nil {
		log.Fatalf("Failed to fetch filesystem: %v", err)
	}

	root := m.FS.GetRoot()

	localPath := "/path/to/your/file.txt" // Change this to your file
	node, err := m.UploadFile(localPath, root)
	if err != nil {
		log.Fatalf("Upload failed: %v", err)
	}

	fmt.Printf("Upload successful! File node: %s\n", node.GetName())
}

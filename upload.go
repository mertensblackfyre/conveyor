package main

import (
	"archive/zip"
	"context"
	"encoding/json"
	"fmt"
	"io"
	"net/http"
	"os"
	"path/filepath"
	"time"

	"golang.org/x/oauth2"
	"golang.org/x/oauth2/google"
	"google.golang.org/api/drive/v3"
	"google.golang.org/api/option"
)

const credentialsFile = "credentials.json"

const tokenFile = "token.json"

func Upload() {

	date := time.Now().Format("2006-01-02")
	ctx := context.Background()

	// Initialize Google Drive client
	srv, err := drive.NewService(ctx, option.WithCredentialsFile(credentialsFile))
	if err != nil {
		fmt.Printf("Error initializing Google Drive: %v\n", err)
		return
	}
	// After all backups are done, zip and upload
	zipFileName := fmt.Sprintf("backups-%s.zip", date)
	zipFilePath := filepath.Join(".", zipFileName)

	fmt.Printf("Zipping all backups...\n")

	if err := zipFolder(backupPath, zipFilePath); err != nil {
		fmt.Printf("Error zipping backups: %v\n", err)
		return
	}

	fmt.Printf("Uploading to Google Drive...\n")
	if err := uploadToGoogleDrive(srv, zipFilePath, zipFileName); err != nil {
		fmt.Printf("Error uploading to Google Drive: %v\n", err)
		return
	}

	fmt.Printf("Uploaded to Google Drive: %s\n", zipFileName)
	fmt.Println("Upload complete")
}

func getClient(ctx context.Context) (*oauth2.Client, error) {
	b, err := os.ReadFile(credentialsFile)
	if err != nil {
		return nil, err
	}

	config, err := google.ConfigFromJSON(b, drive.DriveFileScope)
	if err != nil {
		return nil, err
	}

	client := &http.Client{}
	tok, err := tokenFromFile(tokenFile)
	if err != nil {
		tok, err = getTokenFromWeb(config)
		if err != nil {
			return nil, err
		}
		saveToken(tokenFile, tok)
	}

	return config.Client(ctx, tok), nil
}

func getTokenFromWeb(config *oauth2.Config) (*oauth2.Token, error) {
	authURL := config.AuthCodeURL("state-token", oauth2.AccessTypeOffline)
	fmt.Printf("Go to the following link in your browser:\n%v\n", authURL)

	var authCode string
	fmt.Println("Enter the authorization code:")
	if _, err := fmt.Scan(&authCode); err != nil {
		return nil, err
	}

	tok, err := config.Exchange(context.Background(), authCode)
	if err != nil {
		return nil, err
	}
	return tok, nil
}

func tokenFromFile(file string) (*oauth2.Token, error) {
	f, err := os.Open(file)
	if err != nil {
		return nil, err
	}
	defer f.Close()

	tok := &oauth2.Token{}
	err = json.NewDecoder(f).Decode(tok)
	return tok, err
}

func saveToken(path string, token *oauth2.Token) error {
	f, err := os.Create(path)
	if err != nil {
		return err
	}
	defer f.Close()
	return json.NewEncoder(f).Encode(token)
}

func uploadToGoogleDrive(srv *drive.Service, filePath, fileName string) error {
	file, err := os.Open(filePath)
	if err != nil {
		return err
	}
	defer file.Close()

	driveFile := &drive.File{
		Name: fileName,
	}

	_, err = srv.Files.Create(driveFile).Media(file).Do()
	return err
}

func zipFolder(folderPath, zipFilePath string) error {
	zipFile, err := os.Create(zipFilePath)
	if err != nil {
		return err
	}
	defer zipFile.Close()

	writer := zip.NewWriter(zipFile)
	defer writer.Close()

	err = filepath.Walk(folderPath, func(path string, info os.FileInfo, err error) error {
		if err != nil {
			return err
		}

		relPath, err := filepath.Rel(folderPath, path)
		if err != nil {
			return err
		}

		if info.IsDir() {
			return nil
		}

		file, err := os.Open(path)
		if err != nil {
			return err
		}
		defer file.Close()

		w, err := writer.Create(relPath)
		if err != nil {
			return err
		}

		_, err = io.Copy(w, file)
		return err
	})

	return err
}

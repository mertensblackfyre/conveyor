package main

import "fmt"

const backupPath = "backups_test"

func main() {

	config, err := LoadConfig("config.toml")
	if err != nil {
		fmt.Println(err)
	}

	fmt.Printf("%s/%s -> %s\n", config.Mega.Email, config.Mega.Password)
	for category, entries := range config.Folders {
		for name, path := range entries {
			fmt.Printf("%s/%s -> %s\n", category, name, path)
		}
	}

	//Backup()
}

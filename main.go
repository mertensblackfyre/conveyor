package main

var folders = map[string]map[string]string{}

const backupPath = "backups_test"

func main() {
	Backup()
	Upload()
}

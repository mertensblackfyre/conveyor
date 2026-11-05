package main

import (
	"os"

	"github.com/pelletier/go-toml/v2"
)

type Config struct {
	Folders map[string]map[string]string `toml:"folders"`

	Mega struct {
		Email    string `toml:"email"`
		Password string `toml:"password"`
	} `toml:"mega"`

	Google struct {
		ClientID     string `toml:"client_id"`
		ClientSecret string `toml:"client_secret"`
		RefreshToken string `toml:"refresh_token"`
	} `toml:"google"`
}

func LoadConfig(path string) (*Config, error) {
	data, err := os.ReadFile(path)
	if err != nil {
		return nil, err
	}
	cfg := &Config{}
	if err := toml.Unmarshal(data, cfg); err != nil {
		return nil, err
	}
	return cfg, nil
}

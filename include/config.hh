#pragma once
#include "log.hh"
#include <cstdio>
#include <cstdlib>
#include <fmt/base.h>
#include <fmt/core.h>
#include <fmt/ostream.h>
#include <fmt/std.h>
#include <string>
#include <toml++/toml.hpp>
#include <unordered_map>
#include <utility>

class Config {
private:
  using map_str =
      std::unordered_map<std::string,
                         std::unordered_map<std::string, std::string>>;
  struct Options {
    std::string backup_dir;
    int age;
    map_str target_map = {};
    int dir_count;
  };

  static inline Options settings = {"", 0, {}, 0};

  Config() = default;
  inline static int read_config();
  inline static std::string file_name__ = "";

public:
  static inline bool set_instance(const std::string &file_name);
  static inline const Options &get_instance();
};
inline int Config::read_config() {
  toml::table tbl;
  std::string log_message;

  try {
    tbl = toml::parse_file(file_name__);
  } catch (const toml::parse_error &err) {
    console_log(logalter::LogLevel::ERROR,
                fmt::format("parsing failed: {}", err.what()));
    return EXIT_FAILURE;
  }

  if (toml::table *apps = tbl["folders"].as_table()) {
    for (auto &&[app_name, app_node] : *apps) {
      if (toml::table *app_tbl = app_node.as_table()) {
        std::unordered_map<std::string, std::string> path_name;
        for (auto &&[key, val] : *app_tbl) {
          path_name.emplace(std::string(key.str()), val.value_or(""));
          settings.dir_count++;
        }
        settings.target_map.emplace(std::string(app_name.str()),
                                    std::move(path_name));
      }
    }
    settings.backup_dir = tbl["settings"]["backup"].value_or("tmp");
    settings.age = tbl["settings"]["age"].value_or(10);
  }
  return EXIT_SUCCESS;
}

inline auto Config::get_instance() -> const Options & { return settings; }

inline bool Config::set_instance(const std::string &file_name) {
  if (file_name.empty()) {
    console_log(logalter::LogLevel::ERROR, "Config file path is empty");
    return false;
  }

  file_name__ = file_name;

  if (read_config() == EXIT_FAILURE) {
    console_log(logalter::LogLevel::ERROR,
                fmt::format("Failed to load config from: {}", file_name__));
    file_name__.clear();
    return false;
  }

  return true;
}

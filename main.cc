#include <cstdlib>
#include <fmt/base.h>
#include <fmt/core.h>
#include <fmt/ostream.h>
#include <fmt/std.h>
#include <toml++/toml.hpp>
#include <unordered_map>
#include <utility>

std::unordered_map<std::string, std::unordered_map<std::string, std::string>>
    folders;

int read_config(const std::string file_name) {
  toml::parse_result result = toml::parse_file(file_name);
  toml::table tbl;

  try {
    tbl = toml::parse_file(file_name);
  } catch (const toml::parse_error &err) {
    fmt::println("parising failed: {}", err.what());
    return EXIT_FAILURE;
  }

  if (toml::table *apps = tbl["folders"].as_table()) {
    for (auto &&[app_name, app_node] : *apps) {
      if (toml::table *app_tbl = app_node.as_table()) {
        std::unordered_map<std::string, std::string> path_name;
        for (auto &&[key, val] : *app_tbl) {
          std::pair<std::string, std::string> p = {std::string(key.str()),
                                                   val.value_or("")};
          path_name.insert(p);
        }
        folders.insert({std::string(app_name.str()), path_name});
      }
    }
  }
  return EXIT_SUCCESS;
}

int main() {
  read_config("config.toml");
  for (const auto &[cat, contents] : folders) {
    fmt::println("FOlder: {}", cat);
    for (const auto &[app_name, path] : contents) {
      fmt::println("  {} = {}", app_name, path);
    }
  }

  return EXIT_SUCCESS;
}

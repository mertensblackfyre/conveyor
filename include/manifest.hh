#pragma once

#include "common.hh"
#include "log.hh"
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fmt/base.h>
#include <fmt/chrono.h>
#include <fmt/core.h>
#include <fmt/format.h>
#include <fmt/ostream.h>
#include <ios>
#include <logger.hpp>
#include <nlohmann/json.hpp>
#include <nlohmann/json_fwd.hpp>
#include <string>
#include <unordered_map>
#include <variant>

class Manifest {

private:
  using map_str =
      std::unordered_map<std::string,
                         std::unordered_map<std::string, std::string>>;
  const std::string path = "manifest.json";
  nlohmann::json manifest_data = nlohmann::json::array();
  static inline int human_readable(std::uintmax_t size);

public:
  inline bool check_manifest(int dir_count);
  inline bool create_manifest(map_str dirs);
  inline nlohmann::json read_manifest();
  inline bool write_manifest();
};

inline int Manifest::human_readable(std::uintmax_t size) {
  for (int i = 0; size >= 1024; size /= 1024, ++i) {
  }

  return static_cast<int>(size);
}

inline bool Manifest::check_manifest(int dir_count) {

  std::filesystem::path p = path;
  if (!std::filesystem::exists(p)) {
    console_log(logalter::LogLevel::WARNING, "manifest.json does not exist");
    return false;
  }

  nlohmann::json j = read_manifest();
  int jj = j.size();
  if (dir_count != jj) {
    console_log(logalter::LogLevel::WARNING,
                "manifest.json count is the same as the config. remaking "
                "manifest.json");
    return false;
  }

  return true;
};

inline bool Manifest::create_manifest(map_str dirs) {

  for (const auto &[cat, contents] : dirs) {
    std::string cat_ = cat.c_str();
    if (!contents.empty()) {
      for (const auto &[app_name, path] : contents) {
        Common::FileInfo *f = Common::make_file_info(path);
        manifest_data.push_back(
            {{"path", path}, {"size", f->size}, {"last", f->mtime}});
        free(f);
      }
    }
  }

  return true;
}

inline nlohmann::json Manifest::read_manifest() {

  const auto data = Common::read_file(path, std::ios::in);
  if (!std::holds_alternative<std::string>(data)) {
    return nlohmann::json{};
  };

  std::string d = std::get<std::string>(data);
  nlohmann::json j = nlohmann::json::parse(d);
  if (j.size() == 0)
    return nlohmann::json{};

  return j;
};

inline bool Manifest::write_manifest() {

  int ec = Common::write_file(path, manifest_data.dump());
  if (ec == EXIT_FAILURE)
    return false;

  return true;
}

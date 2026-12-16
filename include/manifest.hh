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
  static inline nlohmann::json manifest_data = nlohmann::json::array();
  static inline int human_readable(std::uintmax_t size);

public:
  inline bool check_manifest(int dir_count);
  inline bool repair_manifest(map_str dirs);
  inline bool create_manifest(map_str dirs);
  inline nlohmann::json read_manifest();
  inline bool write_manifest(nlohmann::json manifest_d = manifest_data);
};

inline bool Manifest::repair_manifest(map_str dirs) {
  const auto data = Common::read_file(path, std::ios::in);

  if (!std::holds_alternative<std::string>(data)) {
    return nlohmann::json{};
  };

  std::string d = std::get<std::string>(data);
  nlohmann::json j = nlohmann::json::parse(d);

  std::unordered_map<std::string, Common::FileInfo> manifest_map;
  std::unordered_map<std::string, Common::FileInfo> config_map;

  for (const auto &object : j) {
    Common::FileInfo f;
    f.size = object["size"].get<decltype(f.size)>();
    f.mtime = object["last"].get<decltype(f.mtime)>();
    manifest_map.insert_or_assign(object["path"].get<std::string>(), f);
  }

  for (const auto &dd : dirs) {
    for (const auto &d : dd.second) {
      Common::FileInfo *f = Common::make_file_info(Common::home_path(d.second));
      config_map.insert_or_assign(d.second, *f);
      free(f);
    }
  }
  if (manifest_map == config_map)
    return true;

  for (const auto &[k, v] : config_map) {
    if (manifest_map.find(k) == manifest_map.end()) {
      fmt::println("adding {} to manifest json", k);
      manifest_map.emplace(k, v);
    }
  }
  nlohmann::json arr = nlohmann::json::array();
  for (const auto &[path, info] : manifest_map)
    arr.push_back({{"path", path}, {"size", info.size}, {"last", info.mtime}});

  bool err = write_manifest(arr);

  if (!err) {
    console_log(logalter::LogLevel::ERROR, "error reparing manifest.json");
    return false;
  }
  return true;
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

inline bool Manifest::write_manifest(nlohmann::json manifest_d) {

  int ec = Common::write_file(path, manifest_d.dump());
  if (ec == EXIT_FAILURE)
    return false;

  return true;
}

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

public:
  inline bool check_manifest();
  inline bool repair_manifest(map_str dirs);
  inline bool create_manifest(map_str dirs);
  inline nlohmann::json read_manifest();
  inline bool write_manifest(nlohmann::json manifest_d = manifest_data);
};

inline bool Manifest::repair_manifest(map_str dirs) {
  const auto data = Common::read_file(path, std::ios::in);
  if (!std::holds_alternative<std::string>(data)) {
    console_log(logalter::LogLevel::ERROR,
                fmt::format("failed reading {}", path));
    return false;
  }

  nlohmann::json j =
      nlohmann::json::parse(std::get<std::string>(data), nullptr, false);
  if (j.is_discarded() || !j.is_array()) {
    console_log(logalter::LogLevel::ERROR,
                fmt::format("corrupt or invalid JSON in {}", path));
    return false;
  }

  std::unordered_map<std::string, Common::FileInfo> manifest_map;
  for (const auto &object : j) {
    if (!object.contains("path") || !object.contains("size") ||
        !object.contains("last")) {
      continue;
    }
    Common::FileInfo f{};
    f.size = object["size"].get<decltype(f.size)>();
    f.mtime = object["last"].get<decltype(f.mtime)>();
    manifest_map.insert_or_assign(object["path"].get<std::string>(), f);
  }

  std::unordered_map<std::string, Common::FileInfo> config_map;
  for (const auto &category : dirs) {
    for (const auto &target : category.second) {
      const std::string resolved_path = Common::home_path(target.second);
      Common::FileInfo *f = Common::make_file_info(resolved_path);
      if (f == nullptr) {
        console_log(logalter::LogLevel::WARNING,
                    fmt::format("skipping unreadable path {}", resolved_path));
        continue;
      }
      config_map.insert_or_assign(resolved_path, *f);
      free(f);
    }
  }

  bool changed = false;

  for (auto it = manifest_map.begin(); it != manifest_map.end();) {
    if (config_map.find(it->first) == config_map.end()) {
      fmt::println("removing {} from manifest json", it->first);
      it = manifest_map.erase(it);
      changed = true;
    } else {
      ++it;
    }
  }

  for (const auto &[target_path, info] : config_map) {
    auto it = manifest_map.find(target_path);
    if (it == manifest_map.end()) {
      fmt::println("adding {} to manifest json", target_path);
      manifest_map.emplace(target_path, info);
      changed = true;
    } else if (it->second.size != info.size || it->second.mtime != info.mtime) {
      fmt::println("updating {} in manifest json", target_path);
      it->second = info;
      changed = true;
    }
  }

  if (!changed) {
    return true;
  }

  nlohmann::json arr = nlohmann::json::array();
  for (const auto &[entry_path, info] : manifest_map) {
    arr.push_back(
        {{"path", entry_path}, {"size", info.size}, {"last", info.mtime}});
  }

  if (!write_manifest(arr)) {
    console_log(logalter::LogLevel::ERROR,
                fmt::format("error repairing {}", path));
    return false;
  }

  return true;
}


inline bool Manifest::check_manifest() {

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

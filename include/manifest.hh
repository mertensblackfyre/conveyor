#pragma once

#include "common.hh"
#include "log.hh"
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
  const std::string path = "manifest.json";
  nlohmann::json manifest_data = nlohmann::json::array();

  static inline std::unordered_map<std::string, Common::FileInfo>
  parse_manifest_map(const nlohmann::json &j);

public:
  Manifest() = default;
  explicit Manifest(const std::string &p) : path(p) {}

  inline bool check_manifest();
  inline bool create_manifest(const Common::map_str &dirs);
  inline nlohmann::json read_manifest();
  inline bool write_manifest();
  inline bool write_manifest(const nlohmann::json &manifest_d);
  inline bool repair_manifest(const Common::map_str &dirs);
  inline bool check_changes(const Common::map_str &dirs);
};

inline std::unordered_map<std::string, Common::FileInfo>
Manifest::parse_manifest_map(const nlohmann::json &j) {
  std::unordered_map<std::string, Common::FileInfo> manifest_map;
  for (const auto &object : j) {
    if (!object.is_object() || !object.contains("path") ||
        !object.contains("size") || !object.contains("last") ||
        !object["path"].is_string() || !object["size"].is_number_unsigned() ||
        !object["last"].is_number_integer()) {
      continue;
    }
    Common::FileInfo f{};
    f.size = object["size"].get<decltype(f.size)>();
    f.mtime = object["last"].get<decltype(f.mtime)>();
    manifest_map.insert_or_assign(object["path"].get<std::string>(), f);
  }
  return manifest_map;
}

inline bool Manifest::check_manifest() {
  std::filesystem::path p = path;
  if (!std::filesystem::exists(p)) {
    console_log(logalter::LogLevel::WARNING, "manifest.json does not exist");
    return false;
  }

  nlohmann::json j = read_manifest();
  if (!j.is_array()) {
    console_log(logalter::LogLevel::WARNING,
                fmt::format("{} is empty or corrupt", path));
    return false;
  }

  return true;
}

inline bool Manifest::create_manifest(const Common::map_str &dirs) {
  manifest_data = nlohmann::json::array();

  for (const auto &[cat, contents] : dirs) {
    (void)cat;
    if (!contents.empty()) {
      for (const auto &[app_name, raw_path] : contents) {
        (void)app_name;
        const std::string resolved_path = Common::home_path(raw_path);
        Common::FileInfo *f = Common::make_file_info(resolved_path);
        if (f == nullptr) {
          console_log(logalter::LogLevel::WARNING,
                      fmt::format("skipping unreadable path {}", resolved_path));
          continue;
        }
        manifest_data.push_back(
            {{"path", resolved_path}, {"size", f->size}, {"last", f->mtime}});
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
  }

  nlohmann::json j =
      nlohmann::json::parse(std::get<std::string>(data), nullptr, false);
  if (j.is_discarded() || !j.is_array()) {
    return nlohmann::json{};
  }

  return j;
}

inline bool Manifest::write_manifest() {
  return write_manifest(manifest_data);
}

inline bool Manifest::write_manifest(const nlohmann::json &manifest_d) {
  std::filesystem::path p(path);
  if (p.has_parent_path() &&
      Common::create_dir(p.parent_path().string()) == EXIT_FAILURE) {
    return false;
  }

  int ec = Common::write_file(path, manifest_d.dump());
  if (ec == EXIT_FAILURE)
    return false;

  return true;
}

inline bool Manifest::repair_manifest(const Common::map_str &dirs) {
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

  auto manifest_map = parse_manifest_map(j);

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

  manifest_data = arr;
  return true;
}

inline bool Manifest::check_changes(const Common::map_str &dirs) {
  nlohmann::json j = read_manifest();
  if (!j.is_array()) {
    console_log(logalter::LogLevel::WARNING,
                fmt::format("{} is missing or invalid", path));
    return false;
  }

  auto manifest_map = parse_manifest_map(j);

  bool any_changed = false;
  for (const auto &[cat, contents] : dirs) {
    (void)cat;
    for (const auto &[app_name, raw_path] : contents) {
      const std::string resolved_path = Common::home_path(raw_path);
      Common::FileInfo *f = Common::make_file_info(resolved_path);
      if (f == nullptr) {
        console_log(logalter::LogLevel::WARNING,
                    fmt::format("skipping unreadable path {}", resolved_path));
        continue;
      }

      auto it = manifest_map.find(resolved_path);
      if (it == manifest_map.end()) {
        console_log(logalter::LogLevel::INFO,
                    fmt::format("[new] {} ({})", app_name, resolved_path));
        any_changed = true;
      } else if (it->second != *f) {
        console_log(logalter::LogLevel::INFO,
                    fmt::format("[changed] {} ({})", app_name, resolved_path));
        any_changed = true;
      } else {
        console_log(logalter::LogLevel::INFO,
                    fmt::format("[unchanged] {} ({})", app_name, resolved_path));
      }

      free(f);
    }
  }

  if (!any_changed) {
    console_log(logalter::LogLevel::INFO, "no target files have changed");
  }

  return any_changed;
}

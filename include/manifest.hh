#pragma once
#include "helper.hh"
#include "log.hh"
#include <cstdint>
#include <filesystem>
#include <fmt/base.h>
#include <fmt/chrono.h>
#include <fmt/core.h>
#include <fmt/format.h>
#include <fmt/ostream.h>
#include <logger.hpp>
#include <nlohmann/json.hpp>
#include <nlohmann/json_fwd.hpp>

class Manifest {

private:
  using map_str =
      std::unordered_map<std::string,
                         std::unordered_map<std::string, std::string>>;
  const std::string path = "manifest.json";
  nlohmann::json manifest_data = nlohmann::json::array();
  static inline std::uintmax_t get_size(const std::string &path);
  static inline int human_readable(std::uintmax_t size);

public:
  inline bool write_manifest();
  inline nlohmann::json read_manifest();
  inline bool create_manifest(map_str dirs);
  inline bool check_manifest(int dir_count);
};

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

inline int Manifest::human_readable(std::uintmax_t size) {
  for (int i = 0; size >= 1024; size /= 1024, ++i) {
  }

  return static_cast<int>(size);
}
inline std::uintmax_t Manifest::get_size(const std::string &path) {
  if (std::filesystem::is_regular_file(path)) {
    return std::filesystem::file_size(path);
  }

  std::uintmax_t total = 0;
  for (const auto &entry :
       std::filesystem::recursive_directory_iterator(path)) {
    if (entry.is_regular_file()) {
      total += entry.file_size();
    }
  }
  return total;
}
inline bool Manifest::create_manifest(map_str dirs) {

  for (const auto &[cat, contents] : dirs) {
    std::string cat_ = cat.c_str();
    if (!contents.empty()) {
      for (const auto &[app_name, path] : contents) {
        std::string p = Helper::home_path(path);
        const std::uintmax_t bytes = get_size(p);
        int i = human_readable(bytes);
        const auto ftime = std::filesystem::last_write_time(p);
        const auto sys =
            std::chrono::time_point_cast<std::chrono::system_clock::duration>(
                ftime - decltype(ftime)::clock::now() +
                std::chrono::system_clock::now());
        const std::int64_t mtime =
            std::chrono::duration_cast<std::chrono::seconds>(
                sys.time_since_epoch())
                .count();

        manifest_data.push_back({{"path", path}, {"size", i}, {"last", mtime}});
      }
    }
  }

  return true;
}

inline nlohmann::json Manifest::read_manifest() {

  const auto data = Helper::read_file(path, std::ios::in);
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

  int ec = Helper::write_file(path, manifest_data.dump());
  if (ec == EXIT_FAILURE)
    return false;

  return true;
}

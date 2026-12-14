#pragma once
#include "helper.hh"
#include <cstdint>
#include <filesystem>
#include <fmt/base.h>
#include <fmt/chrono.h>
#include <fmt/core.h>
#include <fmt/format.h>
#include <nlohmann/json.hpp>
#include <nlohmann/json_fwd.hpp>
class Manifest {

private:
  nlohmann::json manifest_data = nlohmann::json::array();
  inline std::uintmax_t get_size(const std::string &path);
  static inline int human_readable(std::uintmax_t size);

public:
  inline bool write_manifest();
  inline bool create_manifest(const std::string &path);
};

inline int Manifest::human_readable(std::uintmax_t size) {
  int i = 0;
  for (; size >= 1024; size /= 1024, ++i) {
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
inline bool Manifest::create_manifest(const std::string &path) {

  const std::uintmax_t bytes = get_size(path);
  int i = human_readable(bytes);

  const auto ftime = std::filesystem::last_write_time(path);
  const auto mtime = ftime.time_since_epoch().count();

  manifest_data.push_back({{"path", path}, {"size", i}, {"last", mtime}});

  return true;
}

inline bool Manifest::write_manifest() {

  Helper::write_file("manifest.json", manifest_data.dump());
  return true;
}

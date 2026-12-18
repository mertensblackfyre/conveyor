#pragma once

#include "log.hh"
#include <algorithm>
#include <array>
#include <cctype>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <fmt/base.h>
#include <fmt/chrono.h>
#include <fmt/format.h>
#include <ios>
#include <logger.hpp>
#include <openssl/evp.h>
#include <string>
#include <string_view>
#include <unordered_map>
#include <variant>
#include <vector>

class Common {

public:
  Common() = delete;

  using map_str =
      std::unordered_map<std::string,
                         std::unordered_map<std::string, std::string>>;

  struct FileInfo {
    std::uintmax_t size;
    std::int64_t mtime;
    bool operator==(const FileInfo &other) const {
      return size == other.size && mtime == other.mtime;
    }

    bool operator!=(const FileInfo &other) const { return !(*this == other); }
  };

  // fs.hh
  static inline int create_dir(const std::string &dir_name);
  static inline std::variant<std::monostate, std::vector<uint8_t>, std::string>
  read_file(const std::string &path, std::ios::openmode mode);
  static inline int write_file(const std::string &path, const std::string &data,
                               std::ios::openmode mode = std::ios::out);
  static inline std::uintmax_t get_size(const std::string &path);
  static inline FileInfo *make_file_info(const std::string &path);
  static inline std::string sha256_file(const std::string &path);
  static inline bool safe_archive_path(const char *raw_path);

  // utils.hh
  static inline std::string trim(std::string_view s);
  static inline std::string home_path(const std::string &path);
  static inline std::string shorten_path_tail(const std::filesystem::path &p,
                                              std::size_t keep_parts = 2);
  static inline bool valid_hex64(std::string_view str);
  static inline std::string get_curr_date();
};

#include "common/fs.hh"
#include "common/utils.hh"

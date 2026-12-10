#pragma once

#include <archive.h>
#include <archive_entry.h>
#include <cstdlib>
#include <filesystem>
#include <fmt/base.h>
#include <fmt/format.h>
#include <logger.hpp>
#include <string>
#include <vector>

class Helper {
public:
  Helper() = delete;
  static inline std::string home_path(const std::string &path);
  static inline std::string get_curr_date();
  static inline std::string shorten_path_tail(const std::filesystem::path &p,
                                              std::size_t keep_parts = 2);
};

std::string Helper::home_path(const std::string &path) {
  if (path.rfind("~/", 0) == 0) {
    const char *home = std::getenv("HOME");
    if (!home) {
      home = std::getenv("USERPROFILE");
    }
    if (!home) {
      return path;
    }

    std::filesystem::path full_path =
        std::filesystem::path(home) / path.substr(2);
    return full_path.string();
  }
  return path;
}

std::string Helper::get_curr_date() {
  std::time_t now = std::time(nullptr);
  std::tm *local_tm = std::localtime(&now);
  if (!local_tm) {
    return "";
  }

  char buffer[11];
  std::strftime(buffer, sizeof(buffer), "%Y-%m-%d", local_tm);
  return std::string(buffer);
}

std::string Helper::shorten_path_tail(const std::filesystem::path &p,
                                      std::size_t keep_parts) {
  if (p.empty() || keep_parts == 0)
    return p.string();

  std::vector<std::filesystem::path> parts;
  for (const auto &part : p)
    if (part != "/" && part != ".")
      parts.push_back(part);

  if (parts.size() <= keep_parts)
    return p.lexically_normal().string();

  std::filesystem::path shortened;
  for (std::size_t i = parts.size() - keep_parts; i < parts.size(); ++i)
    shortened /= parts[i];

  return (".../" + shortened.generic_string());
};

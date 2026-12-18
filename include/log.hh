#pragma once

#include "logger.hpp"
#include "logger_console.hpp"
#include "logger_file.hpp"
#include <string>
#include <string_view>

inline logalter::LoggerConsole &console_sink() {
  static logalter::LoggerConsole instance;
  return instance;
}

inline logalter::LoggerFile &file_sink() {
  static logalter::LoggerFile instance{"app.log", "a"};
  return instance;
}

inline const char *short_path(const char *path) {
  if (!path)
    return "";
  std::string_view sv(path);

  for (std::string_view marker : {"include/", "src/"}) {
    auto pos = sv.find(marker);
    if (pos != std::string_view::npos) {
      return path + pos;
    }
  }

  auto slash = sv.find_last_of("/\\");
  return (slash == std::string_view::npos) ? path : (path + slash + 1);
}

inline void log_at(logalter::LogLevel level, const std::string &msg,
                   const char *file, int line, bool logfile = false) {
  const char *short_file = short_path(file);

  console_sink().log(msg, level, short_file, line);
  if (logfile) {
    file_sink().log(msg, level, short_file, line);
  }
}

#define console_log(level, msg, ...)                                           \
  log_at((level), (msg), __FILE__, __LINE__, ##__VA_ARGS__)

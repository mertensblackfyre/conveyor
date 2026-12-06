// log.h
#pragma once

#include "logger.hpp"
#include "logger_console.hpp"
#include "logger_file.hpp"
#include <string>

inline logalter::LoggerConsole &console_sink() {
  static logalter::LoggerConsole instance;
  return instance;
}

inline logalter::LoggerFile &file_sink() {
  static logalter::LoggerFile instance{"app.log", "a"};
  return instance;
}

inline void log_at(logalter::LogLevel level, const std::string &msg,
                   const char *file, int line, bool logfile = false) {
  console_sink().log(msg, level, file, line);
  if (logfile) {
    file_sink().log(msg, level, file, line);
  }
}

#define console_log(level, msg, ...)                                           \
  log_at((level), (msg), __FILE__, __LINE__, ##__VA_ARGS__)

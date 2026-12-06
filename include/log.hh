#pragma once

#include "logger.hpp"
#include "logger_console.hpp"
#include "logger_file.hpp"

inline logalter::LoggerConsole &console_sink() {
  static logalter::LoggerConsole instance;
  return instance;
}

inline logalter::LoggerFile &file_sink() {
  static logalter::LoggerFile instance{"app.log", "a"};
  return instance;
}

inline void console_log(logalter::LogLevel level, std::string msg,
                        bool logfile = false) {
  console_sink().log(msg, level, __FILE__, __LINE__);

  if (logfile == true) {
    file_sink().log(msg, level, __FILE__, __LINE__);
  }
}

#pragma once

#include "iostream"
#include "log.hh"
#include <algorithm>
#include <archive.h>
#include <archive_entry.h>
#include <array>
#include <cstdlib>
#include <filesystem>
#include <fmt/base.h>
#include <fmt/format.h>
#include <logger.hpp>
#include <string>
#include <string_view>
#include <vector>

class Helper {

private:
  static inline std::array<std::string_view, 6> valid_flags{
      "--backup", "--upload", "--verify", "--prune", "--all", "--help"};
  static inline void print_usage(FILE *out = stdout);

public:
  Helper() = delete;
  struct Args {
    bool backup = false, upload = false, verify = false, prune = false;
  };
  static inline std::vector<uint8_t> read_file_bin(const std::string &path);
  static inline int write_file(const std::string &path, std::string &data);
  static inline std::string home_path(const std::string &path);
  static inline std::string get_curr_date();
  static inline int create_dir(const std::string &dir_name);
  static inline Args handle_args(int argc, char *argv[]);
  static inline std::string shorten_path_tail(const std::filesystem::path &p,
                                              std::size_t keep_parts = 2);
};

void Helper::print_usage(FILE *out) {
  fmt::print(out,
             "Usage: conveyor [options]\n"
             "\n"
             "Options:\n"
             "  --backup    Create archive backups from configured targets\n"
             "  --upload    Upload archives to configured remote storage\n"
             "  --verify    Verify archive integrity using checksums\n"
             "  --prune     Remove old archives according to retention rules\n"
             "  --all       Run backup, verify, prune, and upload steps\n"
             "  --help      Display this usage message\n\n");
}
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

int Helper::create_dir(const std::string &dir_name) {
  std::string log_message = "";

  std::error_code ec;
  std::filesystem::create_directories(dir_name, ec);
  if (ec) {
    log_message =
        fmt::format("error creating dir: {} ({})", dir_name, ec.message());
    console_log(logalter::LogLevel::ERROR, log_message);

    return EXIT_FAILURE;
  }
  return EXIT_SUCCESS;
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

std::vector<uint8_t> Helper::read_file_bin(const std::string &path) {

  std::string log_message;
  std::ifstream file(path, std::ios::binary);

  if (!file.is_open()) {
    log_message = fmt::format("Could not open file: {} ", path);
    console_log(logalter::LogLevel::ERROR, log_message);
  }

  const auto fileSize = std::filesystem::file_size(path);
  std::vector<uint8_t> buffer(fileSize);
  if (fileSize > 0) {
    file.read(reinterpret_cast<char *>(buffer.data()), fileSize);
    if (!file) {
      log_message = fmt::format("failed to read complete file");
      console_log(logalter::LogLevel::ERROR, log_message);
    }
  }
  return buffer;
}

int Helper::write_file(const std::string &path, std::string &data) {

  std::string log_message;
  std::ofstream file(path, std::ios::app);
  if (!file.is_open()) {
    log_message = fmt::format("Could not open file: {} ", path);
    console_log(logalter::LogLevel::ERROR, log_message);
    return EXIT_FAILURE;
  }
  
  file << data;
  file.close();
  return EXIT_SUCCESS;
}

Helper::Args Helper::handle_args(int argc, char *argv[]) {

  Helper::Args a;

  if (argc < 2) {
    print_usage(stderr);
    return a;
  }

  for (int i = 1; i < argc; ++i) {
    std::string arg = argv[i] ? argv[i] : "";
    bool known =
        std::any_of(valid_flags.begin(), valid_flags.end(),
                    [&](std::string_view flag) { return arg == flag; });
    if (!known) {
      print_usage(stderr);
      return a;
    }

    if (arg == "--help") {
      print_usage();
      return a;
    }

    if (arg == "--all") {
      a.verify = true;
      a.prune = true;
      a.upload = true;
      a.backup = true;
      return a;
    }

    if (arg == "--backup")
      a.backup = true;
    if (arg == "--upload")
      a.upload = true;
    if (arg == "--prune")
      a.prune = true;
    if (arg == "--verify")
      a.verify = true;
  }

  return a;
}

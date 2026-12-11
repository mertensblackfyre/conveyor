#pragma once

#include "helper.hh"
#include "log.hh"
#include <archive.h>
#include <archive_entry.h>
#include <cstdlib>
#include <filesystem>
#include <fmt/base.h>
#include <fmt/format.h>
#include <logger.hpp>
#include <string>

class Verify {

private:
  inline int verify_file_existence(const std::string &path);
  inline int verify_decompression(const std::string &path);
  inline bool verify_sha256(const std::string &path);

public:
  inline bool verify(const std::string &path, const std::string app_name);
};

inline int Verify::verify_file_existence(const std::string &path) {

  if (path.empty()) {
    std::string message = fmt::format("path ", path);
    console_log(logalter::LogLevel::ERROR, message);
    return EXIT_FAILURE;
  }

  std::filesystem::path fpath(path);
  if (!std::filesystem::exists(fpath)) {
    std::string message =
        fmt::format("path {} does not exist", Helper::shorten_path_tail(path));
    console_log(logalter::LogLevel::ERROR, message);
    return EXIT_FAILURE;
  }

  if (std::filesystem::exists(path) && std::filesystem::is_directory(path)) {
    for (const auto &entry : std::filesystem::directory_iterator(path)) {
      if (std::filesystem::is_directory(entry))
        continue;

      std::string p = entry.path().filename().stem().stem();
      std::string pp = path + "/" + "/.sha/" + p + ".sha";
      if (std::filesystem::exists(pp)) {
        std::string message = fmt::format("{} and its sha {} exists",
                                          entry.path().filename().string(), pp);
        console_log(logalter::LogLevel::INFO, message);
      }
    }
  }
  return EXIT_SUCCESS;
};

inline int Verify::verify_decompression(const std::string &path) {
  struct archive *a = archive_read_new();
  struct archive_entry *entry;

  archive_read_support_filter_all(a);
  archive_read_support_format_all(a);

  if (archive_read_open_filename(a, path.c_str(), 10240) != ARCHIVE_OK) {
    archive_read_free(a);
    return EXIT_FAILURE;
  }

  int r = archive_read_next_header(a, &entry);

  archive_read_free(a);

  return EXIT_SUCCESS;
}

// bool Verify::verify_sha256(const std::string &path){

//};

bool Verify::verify(const std::string &path, const std::string app_name) {

  verify_file_existence(path);
  // verify_decompression(path);
  return true;
};

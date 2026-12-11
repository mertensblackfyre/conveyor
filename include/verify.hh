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

public:
  inline bool verify();
};

inline int Verify::verify_file_existence(const std::string &path) {
  if (path.empty()) {
    std::string message = fmt::format("path ", path);
    console_log(logalter::LogLevel::ERROR, message);
    return EXIT_FAILURE;
  }

  std::filesystem::path fpath(path);
  if (!std::filesystem::exists(fpath)) {
    std::string message = fmt::format("error copying files: {} does not exist",
                                      Helper::shorten_path_tail(path));

    console_log(logalter::LogLevel::ERROR, message);
    return EXIT_FAILURE;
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

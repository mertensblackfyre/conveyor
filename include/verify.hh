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
  inline int verify_file_existence(const std::string &path,
                                   const std::string &app_name);
  inline bool verify_decompression(const std::string &path);
  inline bool verify_sha256(const std::string &path,
                            const std::string &app_name);

public:
  inline bool verify(const std::string &path);
};

inline int Verify::verify_file_existence(const std::string &path,
                                         const std::string &app_name) {

  std::string message = "";
  std::string file_name = path + "/" + app_name + ".tar.zst";
  std::string sha_file = path + "/" + ".sha/" + app_name + ".sha";

  if (std::filesystem::exists(file_name) && std::filesystem::exists(sha_file))
    return EXIT_SUCCESS;

  if (!std::filesystem::exists(file_name)) {
    message = fmt::format("{} does not exist", file_name);
    console_log(logalter::LogLevel::WARNING, message);
  } else if (!std::filesystem::exists(sha_file)) {
    message = fmt::format("{} does not exist", file_name);
    console_log(logalter::LogLevel::WARNING, message);
  }

  return EXIT_FAILURE;
};

inline bool Verify::verify_decompression(const std::string &path) {
  std::string log_messsage = "";
  struct archive *a = archive_read_new();
  archive_read_support_filter_zstd(a);
  archive_read_support_format_tar(a);

  if (archive_read_open_filename(a, path.c_str(), 10240) != ARCHIVE_OK) {
    console_log(logalter::LogLevel::ERROR,
                fmt::format("error opening file {}", path));
    archive_read_free(a);
    return false;
  }

  struct archive_entry *entry;
  std::vector<char> discardBuffer(65536);
  int status;

  while ((status = archive_read_next_header(a, &entry)) == ARCHIVE_OK) {
    la_ssize_t bytesRead;
    while ((bytesRead = archive_read_data(a, discardBuffer.data(),
                                          discardBuffer.size())) > 0) {
    }
    if (bytesRead < 0) {
      console_log(logalter::LogLevel::WARNING,
                  fmt::format("potential error decompressing {}", path));
      archive_read_free(a);
      return false;
    }
  }

  archive_read_free(a);
  return (status == ARCHIVE_EOF);
}

bool Verify::verify_sha256(const std::string &path,
                           const std::string &app_name) {

  std::string file_name = path + "/" + app_name + ".tar.zst";
  std::string sha_file = path + "/" + ".sha/" + app_name + ".sha";

  const auto data = Helper::read_file(sha_file, std::ios::in);
  std::string hex_string = std::get<std::string>(data);

  const auto data_ = Helper::read_file(file_name, std::ios::binary);
  const auto &bytes = std::get<std::vector<uint8_t>>(data_);

  std::string sha256sum = Helper::generate_sha256(bytes);

  return sha256sum == hex_string;
};

bool Verify::verify(const std::string &path) {

  if (std::filesystem::exists(path) && std::filesystem::is_directory(path)) {
    for (const auto &entry : std::filesystem::directory_iterator(path)) {
      if (std::filesystem::is_directory(entry))
        continue;
      std::string app_name = entry.path().filename().stem().stem().string();
      verify_file_existence(path, app_name);
      verify_sha256(path, app_name);
      verify_decompression(path + "/" + app_name + ".tar.zst");
    }
  }
  return true;
};

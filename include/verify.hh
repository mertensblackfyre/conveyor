#pragma once

#include "common.hh"
#include "log.hh"
#include <archive.h>
#include <archive_entry.h>
#include <cstdlib>
#include <filesystem>
#include <fmt/base.h>
#include <fmt/format.h>
#include <ios>
#include <logger.hpp>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

class Verify {
private:
  inline int verify_file_existence(const std::string &path,
                                   const std::string &app_name);
  inline bool verify_sha256(const std::string &path,
                            const std::string &app_name);
  inline bool verify_decompression(const std::string &path);

public:
  inline bool verify(const std::string &path);
};

inline int Verify::verify_file_existence(const std::string &path,
                                         const std::string &app_name) {
  const std::filesystem::path archive_path =
      std::filesystem::path(path) / (app_name + ".tar.zst");
  const std::filesystem::path sha_path =
      std::filesystem::path(path) / ".sha" / (app_name + ".sha");

  const bool archive_exists = std::filesystem::exists(archive_path);
  const bool sha_exists = std::filesystem::exists(sha_path);

  if (archive_exists && sha_exists) {
    return EXIT_SUCCESS;
  }

  if (!archive_exists) {
    console_log(logalter::LogLevel::WARNING,
                fmt::format("{} does not exist", archive_path.string()));
  }
  if (!sha_exists) {
    console_log(logalter::LogLevel::WARNING,
                fmt::format("{} does not exist", sha_path.string()));
  }

  return EXIT_FAILURE;
}

bool Verify::verify_sha256(const std::string &path,
                           const std::string &app_name) {

  const std::filesystem::path archive_path =
      std::filesystem::path(path) / (app_name + ".tar.zst");
  const std::filesystem::path sha_path =
      std::filesystem::path(path) / ".sha" / (app_name + ".sha");

  const auto sha_data = Common::read_file(sha_path.string(), std::ios::in);
  if (!std::holds_alternative<std::string>(sha_data)) {
    console_log(
        logalter::LogLevel::WARNING,
        fmt::format("failed reading checksum file {}", sha_path.string()));
    return false;
  }

  const std::string expected_hash =
      Common::trim(std::get<std::string>(sha_data));
  if (!Common::valid_hex64(expected_hash)) {
    console_log(
        logalter::LogLevel::WARNING,
        fmt::format("invalid or empty sha256 in {}", sha_path.string()));
    return false;
  };

  const auto archive_data =
      Common::read_file(archive_path.string(), std::ios::binary);
  if (!std::holds_alternative<std::vector<uint8_t>>(archive_data)) {
    console_log(
        logalter::LogLevel::WARNING,
        fmt::format("failed reading archive {}", archive_path.string()));
    return false;
  }

  const std::string actual_hash = Common::sha256_file(archive_path.string());
  if (actual_hash.empty()) {
    console_log(
        logalter::LogLevel::WARNING,
        fmt::format("failed hashing archive {}", archive_path.string()));
    return false;
  }

  if (actual_hash != expected_hash) {
    console_log(logalter::LogLevel::WARNING,
                fmt::format("sha256 mismatch for {}", archive_path.string()));
    return false;
  }

  return true;
}

inline bool Verify::verify_decompression(const std::string &path) {
  struct archive *a = archive_read_new();
  archive_read_support_filter_zstd(a);
  archive_read_support_format_tar(a);

  if (archive_read_open_filename(a, path.c_str(), 10240) != ARCHIVE_OK) {
    console_log(logalter::LogLevel::ERROR,
                fmt::format("error opening file {}", path));
    archive_read_free(a);
    return false;
  }

  struct archive_entry *entry = nullptr;
  std::vector<char> discardBuffer(65536);
  int status = ARCHIVE_OK;

  while ((status = archive_read_next_header(a, &entry)) == ARCHIVE_OK) {
    const char *entry_name = archive_entry_pathname(entry);
    if (!Common::safe_archive_path(entry_name)) {
      console_log(logalter::LogLevel::ERROR,
                  fmt::format("unsafe path '{}' in archive {}",
                              entry_name ? entry_name : "<null>", path));
      archive_read_free(a);
      return false;
    }

    la_ssize_t bytesRead = 0;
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

  const bool reached_eof = (status == ARCHIVE_EOF);
  if (!reached_eof) {
    console_log(
        logalter::LogLevel::WARNING,
        fmt::format("incomplete or corrupt archive stream in {}", path));
  }

  archive_read_free(a);
  return reached_eof;
}

bool Verify::verify(const std::string &path) {
  if (!std::filesystem::exists(path) || !std::filesystem::is_directory(path)) {
    console_log(logalter::LogLevel::ERROR,
                fmt::format("directory does not exist: {}", path));
    return false;
  }

  bool all_ok = true;

  for (const auto &entry : std::filesystem::directory_iterator(path)) {
    if (entry.is_directory()) {
      continue;
    }

    const std::filesystem::path file_path = entry.path();
    const std::string filename = file_path.filename().string();
    constexpr std::string_view suffix = ".tar.zst";

    if (filename.size() <= suffix.size() ||
        std::string_view(filename).substr(filename.size() - suffix.size()) !=
            suffix) {
      continue;
    }

    const std::string app_name =
        filename.substr(0, filename.size() - suffix.size());

    if (verify_file_existence(path, app_name) != EXIT_SUCCESS) {
      all_ok = false;
      continue;
    } else {
      console_log(logalter::LogLevel::INFO,
                  fmt::format("{} file and its sha256 hash exist", app_name));
    }

    if (!verify_sha256(path, app_name)) {
      all_ok = false;
      continue;
    } else {
      console_log(logalter::LogLevel::INFO,
                  fmt::format("verification of {} is successful", app_name));
    }

    if (!verify_decompression(file_path.string())) {
      all_ok = false;
      continue;
    } else {
      console_log(logalter::LogLevel::INFO,
                  fmt::format(" {} can safely be decompressed", app_name));
    }
  }

  return all_ok;
}

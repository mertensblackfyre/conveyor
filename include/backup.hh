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
#include <openssl/evp.h>
#include <string>
#include <utility>

class Backup {

private:
  inline int copy(const std::string &src, const std::string &dest);
  inline int clean(const std::string &path);
  inline int create_sha256(const std::string &path, const std::string &output);
  inline int archive(const std::string &output, const std::string &path,
                     int compression_level);
  inline void check_archive(int status, const std::string &context,
                            const char *a) {

    std::string log_message = "";
    if (status < ARCHIVE_OK) {
      log_message = fmt::format("{} error: {}", context, a);
      console_log(logalter::LogLevel::ERROR, log_message);
      if (status < ARCHIVE_WARN) {
        console_log(logalter::LogLevel::CRITICAL, "fatal libarchive error");
      }
    };
  };

public:
  inline int backup(const std::string &output, const std::string &category,
                    const std::pair<std::string, std::string> &app);
};

int Backup::copy(const std::string &src, const std::string &dest) {

  std::string log_message = "";
  if (src.empty() || dest.empty()) {
    std::string message = fmt::format("src and dest path are empty ", src);
    console_log(logalter::LogLevel::ERROR, message);
    return EXIT_FAILURE;
  }

  std::filesystem::path src_path(src);
  std::filesystem::path dest_path(dest);

  if (!std::filesystem::exists(src_path)) {
    std::string message = fmt::format("error copying files: {} does not exist",
                                      Helper::shorten_path_tail(src));

    console_log(logalter::LogLevel::ERROR, message);
    return EXIT_FAILURE;
  }
  if (!std::filesystem::exists(dest_path)) {
    std::string message = fmt::format("error copying files: {} does not exist",
                                      Helper::shorten_path_tail(dest));

    console_log(logalter::LogLevel::ERROR, message);
    return EXIT_FAILURE;
  }

  std::error_code ec;
  if (std::filesystem::is_regular_file(src_path, ec)) {
    std::filesystem::path target_file =
        std::filesystem::is_directory(dest_path, ec)
            ? dest_path / src_path.filename()
            : dest_path;

    std::filesystem::copy_file(
        src_path, target_file,
        std::filesystem::copy_options::overwrite_existing, ec);
    if (ec) {

      std::string message = fmt::format(
          "error copying {}: {}", Helper::shorten_path_tail(src), ec.message());
      console_log(logalter::LogLevel::ERROR, message);
      return EXIT_FAILURE;
    }
    log_message = fmt::format("file {} copied successfully",
                              Helper::shorten_path_tail(src));
    console_log(logalter::LogLevel::INFO, log_message);
    return EXIT_SUCCESS;
  }

  if (std::filesystem::is_directory(src_path, ec)) {
    std::filesystem::copy(src_path, dest_path / src_path.filename(),
                          std::filesystem::copy_options::recursive |
                              std::filesystem::copy_options::overwrite_existing,
                          ec);
    if (ec) {
      log_message = fmt::format("error copying {}: {}",
                                Helper::shorten_path_tail(src), ec.message());
      console_log(logalter::LogLevel::ERROR, log_message);
      return EXIT_FAILURE;
    }
    log_message = fmt::format("directory {} copied successfully",
                              Helper::shorten_path_tail(src));
    console_log(logalter::LogLevel::INFO, log_message);
    return EXIT_SUCCESS;
  }

  log_message = fmt::format("error copying {}: unsupported file type",
                            Helper::shorten_path_tail(src));
  console_log(logalter::LogLevel::ERROR, log_message);
  return EXIT_FAILURE;
}

int Backup::archive(const std::string &output, const std::string &path,
                    int compression_level = 3) {

  int status = 0;
  if (!std::filesystem::exists(path)) {
    std::string message = fmt::format("{} does not exist", path);
    console_log(logalter::LogLevel::ERROR, message);
    return EXIT_FAILURE;
  };

  struct archive *a = archive_write_new();
  status = archive_write_add_filter_zstd(a);
  check_archive(status, "add_filter_zstd", archive_error_string(a));

  std::string opt =
      "compression-level=" + std::to_string(compression_level) + ",threads=0";

  status = archive_write_set_options(a, opt.c_str());
  check_archive(status, "set_options", archive_error_string(a));
  status = archive_write_set_format_pax_restricted(a);
  check_archive(status, "set_format", archive_error_string(a));
  status = archive_write_open_filename(a, output.c_str());
  check_archive(status, "open_filename", archive_error_string(a));

  auto write_entry = [&](const std::filesystem::path &disk_path,
                         const std::filesystem::path &archive_path) {
    struct archive_entry *entry = archive_entry_new();
    archive_entry_set_pathname(entry, archive_path.generic_string().c_str());

    if (std::filesystem::is_directory(disk_path)) {
      archive_entry_set_filetype(entry, AE_IFDIR);
      archive_entry_set_perm(entry, 0755);
      archive_entry_set_size(entry, 0);
      status = archive_write_header(a, entry);
      check_archive(status, "write_dir_header", archive_error_string(a));
    } else if (std::filesystem::is_regular_file(disk_path)) {
      archive_entry_set_filetype(entry, AE_IFREG);
      archive_entry_set_perm(entry, 0644);
      archive_entry_set_size(entry, std::filesystem::file_size(disk_path));
      status = archive_write_header(a, entry);
      check_archive(status, "write_file_header", archive_error_string(a));

      char buff[16384];
      std::ifstream ifs(disk_path, std::ios::binary);
      while (ifs) {
        ifs.read(buff, sizeof(buff));
        if (ifs.gcount() > 0) {
          status = archive_write_data(a, buff, ifs.gcount());
          check_archive(status, "writing file", archive_error_string(a));
        }
      }
    }
    archive_entry_free(entry);
  };

  std::filesystem::path root(path);
  if (!root.has_filename()) {
    root = root.parent_path();
  }
  const std::filesystem::path base = root.parent_path();

  if (std::filesystem::is_directory(root)) {
    write_entry(root, root.filename());

    for (const auto &item :
         std::filesystem::recursive_directory_iterator(root)) {
      write_entry(item.path(), std::filesystem::relative(item.path(), base));
    }
  } else if (std::filesystem::is_regular_file(root)) {
    write_entry(root, root.filename());
  }
  status = archive_write_close(a);
  check_archive(status, "write_close", archive_error_string(a));
  archive_write_free(a);

  return EXIT_SUCCESS;
};

int Backup::clean(const std::string &path) {
  std::error_code ec;

  if (!std::filesystem::exists(path, ec)) {
    console_log(logalter::LogLevel::ERROR,
                fmt::format("{} does not exist", path));
    return EXIT_FAILURE;
  }

  std::filesystem::remove_all(path, ec);
  if (ec) {
    console_log(logalter::LogLevel::ERROR,
                fmt::format("failed to delete {}: {}", path, ec.message()));
    return EXIT_FAILURE;
  }

  return EXIT_SUCCESS;
};

int Backup::create_sha256(const std::string &path, const std::string &output) {
  std::string log_message = "";
  if (output.empty() || path.empty()) {
    log_message = fmt::format("path parameters is empty");
    console_log(logalter::LogLevel::ERROR, log_message);
    return EXIT_FAILURE;
  };

  std::filesystem::path new_path = output + "/.sha";
  int ec = Helper::create_dir(new_path);

  if (ec == EXIT_FAILURE) {
    log_message = fmt::format("error creating sha dir");
    console_log(logalter::LogLevel::ERROR, log_message);
    return EXIT_FAILURE;
  }

  const std::vector<uint8_t> data = Helper::read_file_bin(path);
  std::array<unsigned char, EVP_MAX_MD_SIZE> hash{};
  unsigned int hash_len = 0;

  if (EVP_Digest(data.data(), data.size(), hash.data(), &hash_len, EVP_sha256(),
                 nullptr) != 1) {
    throw std::runtime_error("EVP_Digest failed");
  }

  std::string ss;
  ss.reserve(hash_len * 2);

  for (unsigned int i = 0; i < hash_len; ++i)
    ss += fmt::format("{:02x}", hash[i]);

  std::filesystem::path pp = path;
  std::string stem =
      new_path.string() + "/" + pp.stem().stem().string() + ".sha";
  Helper::write_file(stem,ss);

  return EXIT_SUCCESS;
}

int Backup::backup(const std::string &output, const std::string &category,
                   const std::pair<std::string, std::string> &app) {

  Helper::create_dir(output);
  std::string date = Helper::get_curr_date();
  std::filesystem::path cat = std::filesystem::path(output) / category;
  Helper::create_dir(cat.string());
  std::filesystem::path app_dir = cat / std::filesystem::path(app.first);
  Helper::create_dir(app_dir);
  std::filesystem::path app_ = app_dir / (date + "-" + app.first);
  Helper::create_dir(app_.string());
  copy(Helper::home_path(app.second), app_.string());
  archive(app_.string() + ".tar.zst", app_.string());
  clean(app_.string());

  create_sha256(app_.string() + ".tar.zst", app_dir.string());

  return EXIT_SUCCESS;
}

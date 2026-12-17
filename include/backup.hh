#pragma once

#include "common.hh"
#include "log.hh"
#include <archive.h>
#include <archive_entry.h>
#include <cstdlib>
#include <filesystem>
#include <fmt/base.h>
#include <fmt/format.h>
#include <fstream>
#include <logger.hpp>
#include <nlohmann/json.hpp>
#include <nlohmann/json_fwd.hpp>
#include <openssl/evp.h>
#include <string>
#include <utility>

class Backup {

private:
  inline void check_archive(int status, const std::string &context,
                            const char *a);
  inline int copy(const std::string &src, const std::string &dest);
  inline int archive(const std::string &output, const std::string &path,
                     int compression_level);
  inline int clean(const std::string &path);
  inline int create_sha256(const std::string &path, const std::string &output);
  inline bool diff(const std::string path);

public:
  inline int backup(const std::string &output, const std::string &category,
                    const std::pair<std::string, std::string> &app);

  inline bool is_path_changed(const std::string &raw_path,
                              const std::string &manifest_path = "manifest.json");
};

inline void Backup::check_archive(int status, const std::string &context,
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
                                      Common::shorten_path_tail(src));

    console_log(logalter::LogLevel::ERROR, message);
    return EXIT_FAILURE;
  }
  if (!std::filesystem::exists(dest_path)) {
    std::string message = fmt::format("error copying files: {} does not exist",
                                      Common::shorten_path_tail(dest));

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
          "error copying {}: {}", Common::shorten_path_tail(src), ec.message());
      console_log(logalter::LogLevel::ERROR, message);
      return EXIT_FAILURE;
    }
    log_message = fmt::format("file {} copied successfully",
                              Common::shorten_path_tail(src));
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
                                Common::shorten_path_tail(src), ec.message());
      console_log(logalter::LogLevel::ERROR, log_message);
      return EXIT_FAILURE;
    }
    log_message = fmt::format("directory {} copied successfully",
                              Common::shorten_path_tail(src));
    console_log(logalter::LogLevel::INFO, log_message);
    return EXIT_SUCCESS;
  }

  log_message = fmt::format("error copying {}: unsupported file type",
                            Common::shorten_path_tail(src));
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
  int ec = Common::create_dir(new_path);

  if (ec == EXIT_FAILURE) {
    log_message = fmt::format("error creating sha dir");
    console_log(logalter::LogLevel::ERROR, log_message);
    return EXIT_FAILURE;
  }

  std::string sha256sum = Common::sha256_file(path);

  std::filesystem::path pp = path;
  std::string stem =
      new_path.string() + "/" + pp.stem().stem().string() + ".sha";

  Common::write_file(stem, sha256sum);

  return EXIT_SUCCESS;
}

int Backup::backup(const std::string &output, const std::string &category,
                   const std::pair<std::string, std::string> &app) {

  Common::create_dir(output);
  std::string date = Common::get_curr_date();
  std::filesystem::path cat = std::filesystem::path(output) / category;
  Common::create_dir(cat.string());
  std::filesystem::path app_dir = cat / std::filesystem::path(app.first);
  Common::create_dir(app_dir);
  std::filesystem::path app_ = app_dir / (date + "-" + app.first);
  Common::create_dir(app_.string());
  copy(Common::home_path(app.second), app_.string());
  archive(app_.string() + ".tar.zst", app_.string());
  clean(app_.string());

  create_sha256(app_.string() + ".tar.zst", app_dir.string());

  return EXIT_SUCCESS;
}

inline bool Backup::is_path_changed(const std::string &raw_path,
                                    const std::string &manifest_path) {
  const std::string resolved = Common::home_path(raw_path);
  Common::FileInfo *info = Common::make_file_info(resolved);
  if (!info) {
    console_log(logalter::LogLevel::WARNING,
                fmt::format("skipping unreadable path {}", resolved));
    return false;
  }

  Common::FileInfo current = *info;
  free(info);

  nlohmann::json entries = nlohmann::json::array();
  bool found_in_manifest = false;
  bool changed = true;

  if (std::filesystem::exists(manifest_path)) {
    const auto raw_data = Common::read_file(manifest_path, std::ios::in);
    if (std::holds_alternative<std::string>(raw_data)) {
      nlohmann::json parsed = nlohmann::json::parse(
          std::get<std::string>(raw_data), nullptr, false);
      if (!parsed.is_discarded() && parsed.is_array()) {
        for (auto &item : parsed) {
          if (!item.contains("path") || !item.contains("size") ||
              !item.contains("last")) {
            continue;
          }
          const std::string entry_path = item["path"].get<std::string>();
          if (entry_path == resolved) {
            found_in_manifest = true;
            const auto old_size = item["size"].get<decltype(current.size)>();
            const auto old_mtime = item["last"].get<decltype(current.mtime)>();
            changed = (old_size != current.size || old_mtime != current.mtime);
            item["size"] = current.size;
            item["last"] = current.mtime;
          }
          entries.push_back(item);
        }
      }
    }
  }

  if (!found_in_manifest) {
    entries.push_back(
        {{"path", resolved}, {"size", current.size}, {"last", current.mtime}});
  }

  Common::write_file(manifest_path, entries.dump(2));
  return changed;
}

#pragma once

#include "log.hh"
#include <archive.h>
#include <archive_entry.h>
#include <cstdlib>
#include <filesystem>
#include <fmt/base.h>
#include <fmt/format.h>
#include <logger.hpp>
#include <string>
#include <unordered_map>
#include <vector>

class Backup {

private:
  inline std::string home_path(const std::string &path);
  inline std::string get_curr_date();
  inline int copy(const std::string &src, const std::string &dest);
  inline int create_dir(const std::string &dir_name);
  inline int clean(const std::string &path);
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
  inline std::string shorten_path_tail(const std::filesystem::path &p,
                                       std::size_t keep_parts = 2) {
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

public:
  inline int
  backup(const std::string &output,
         std::unordered_map<std::string,
                            std::unordered_map<std::string, std::string>>
             folders);
  // inline int backup(const std::string &output);
};

std::string Backup::home_path(const std::string &path) {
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

std::string Backup::get_curr_date() {
  std::time_t now = std::time(nullptr);
  std::tm *local_tm = std::localtime(&now);
  if (!local_tm) {
    return "";
  }

  char buffer[11];
  std::strftime(buffer, sizeof(buffer), "%Y-%m-%d", local_tm);
  return std::string(buffer);
}

int Backup::create_dir(const std::string &dir_name) {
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
                                      shorten_path_tail(src));

    console_log(logalter::LogLevel::ERROR, message);
    return EXIT_FAILURE;
  }
  if (!std::filesystem::exists(dest_path)) {
    std::string message = fmt::format("error copying files: {} does not exist",
                                      shorten_path_tail(dest));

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

      std::string message = fmt::format("error copying {}: {}",
                                        shorten_path_tail(src), ec.message());
      console_log(logalter::LogLevel::ERROR, message);
      return EXIT_FAILURE;
    }
    log_message =
        fmt::format("file {} copied successfully", shorten_path_tail(src));
    console_log(logalter::LogLevel::INFO, log_message);
    return EXIT_SUCCESS;
  }

  if (std::filesystem::is_directory(src_path, ec)) {
    std::filesystem::copy(src_path, dest_path / src_path.filename(),
                          std::filesystem::copy_options::recursive |
                              std::filesystem::copy_options::overwrite_existing,
                          ec);
    if (ec) {
      log_message = fmt::format("error copying {}: {}", shorten_path_tail(src),
                                ec.message());
      console_log(logalter::LogLevel::ERROR, log_message);
      return EXIT_FAILURE;
    }
    log_message =
        fmt::format("directory {} copied successfully", shorten_path_tail(src));
    console_log(logalter::LogLevel::INFO, log_message);
    return EXIT_SUCCESS;
  }

  log_message = fmt::format("error copying {}: unsupported file type",
                            shorten_path_tail(src));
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

int Backup::backup(
    const std::string &output,
    std::unordered_map<std::string,
                       std::unordered_map<std::string, std::string>>
        folders) {

  create_dir(output);
  std::string date = get_curr_date();

  for (const auto &[cat, contents] : folders) {
    std::filesystem::path category = std::filesystem::path(output) / cat;
    create_dir(category.string());
    for (const auto &[app_name, path] : contents) {
      std::filesystem::path app = category / (date + "-" + app_name);
      create_dir(app.string());
      copy(home_path(path), app.string());
      archive(app.string() + ".tar.zst", app.string());
      clean(app.string());
    }
  }
  return EXIT_SUCCESS;
}

#pragma once

#include "log.hh"
#include <algorithm>
#include <array>
#include <cctype>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <fmt/base.h>
#include <fmt/chrono.h>
#include <fmt/format.h>
#include <fstream>
#include <ios>
#include <iostream>
#include <logger.hpp>
#include <memory>
#include <openssl/evp.h>
#include <sstream>
#include <string>
#include <string_view>
#include <unordered_map>
#include <variant>
#include <vector>

class Common {

private:
  static inline std::array<std::string_view, 7> valid_flags{
      "--backup", "--upload", "--verify", "--prune",
      "--all",    "--help",   "--check"};
  static inline void print_usage(FILE *out = stdout);

public:
  Common() = delete;

  using map_str =
      std::unordered_map<std::string,
                         std::unordered_map<std::string, std::string>>;

  struct Args {
    bool backup = false, upload = false, verify = false, prune = false,
         check = false;
  };

  struct FileInfo {
    std::uintmax_t size;
    std::int64_t mtime;
    bool operator==(const FileInfo &other) const {
      return size == other.size && mtime == other.mtime;
    }

    bool operator!=(const FileInfo &other) const { return !(*this == other); }
  };

  static inline Args handle_args(int argc, char *argv[]);

  static inline int create_dir(const std::string &dir_name);
  static inline std::variant<std::monostate, std::vector<uint8_t>, std::string>
  read_file(const std::string &path, std::ios::openmode mode);
  static inline int write_file(const std::string &path, const std::string &data,
                               std::ios::openmode mode = std::ios::out);
  static inline std::uintmax_t get_size(const std::string &path);
  static inline FileInfo *make_file_info(const std::string &path);

  static inline std::string home_path(const std::string &path);
  static inline std::string shorten_path_tail(const std::filesystem::path &p,
                                              std::size_t keep_parts = 2);
  static inline bool safe_archive_path(const char *raw_path);

  static inline std::string sha256_file(const std::string &path);
  static inline bool valid_hex64(std::string_view str);

  static inline std::string trim(std::string_view s);

  static inline std::string get_curr_date();
};

void Common::print_usage(FILE *out) {
  fmt::print(out,
             "Usage: conveyor [options]\n"
             "\n"
             "Options:\n"
             "  --backup    Create archive backups from configured targets\n"
             "  --upload    Upload archives to configured remote storage\n"
             "  --verify    Verify archive integrity using checksums\n"
             "  --prune     Remove old archives according to retention rules\n"
             "  --check     Check which files had changed\n"
             "  --all       Run backup, verify, prune, and upload steps\n"
             "  --help      Display this usage message\n\n");
}

Common::Args Common::handle_args(int argc, char *argv[]) {

  Common::Args a;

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
      return Args{};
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
    if (arg == "--check")
      a.check = true;
  }

  return a;
}

int Common::create_dir(const std::string &dir_name) {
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

std::variant<std::monostate, std::vector<uint8_t>, std::string>
Common::read_file(const std::string &path, std::ios::openmode mode) {

  std::ifstream file(path, mode | std::ios::in);
  if (!file.is_open()) {
    console_log(logalter::LogLevel::ERROR,
                fmt::format("Could not open file: {}", path));
    return std::monostate{};
  }

  if (mode & std::ios::binary) {
    std::error_code ec;
    const auto fileSize = std::filesystem::file_size(path, ec);
    if (ec) {
      console_log(
          logalter::LogLevel::ERROR,
          fmt::format("Failed to get file size: {} ({})", path, ec.message()));
      return std::monostate{};
    }

    std::vector<uint8_t> buffer(fileSize);
    if (fileSize > 0) {
      file.read(reinterpret_cast<char *>(buffer.data()), fileSize);
      if (!file) {
        console_log(logalter::LogLevel::ERROR,
                    fmt::format("Failed to read complete file: {}", path));
        return std::monostate{};
      }
    }
    return buffer;
  }

  std::ostringstream buffer;
  buffer << file.rdbuf();
  return buffer.str();
}

int Common::write_file(const std::string &path, const std::string &data,
                       std::ios::openmode mode) {

  std::string log_message;
  std::ofstream file(path, mode);

  if (!file.is_open()) {
    log_message = fmt::format("Could not open file: {} ", path);
    console_log(logalter::LogLevel::ERROR, log_message);
    return EXIT_FAILURE;
  }

  file << data;
  file.close();
  if (!file) {
    console_log(logalter::LogLevel::ERROR,
                fmt::format("Failed writing file: {}", path));
    return EXIT_FAILURE;
  }
  return EXIT_SUCCESS;
}

inline std::uintmax_t Common::get_size(const std::string &path) {
  std::error_code ec;
  if (std::filesystem::is_regular_file(path, ec)) {
    const auto sz = std::filesystem::file_size(path, ec);
    return ec ? 0 : sz;
  }

  std::uintmax_t total = 0;
  for (const auto &entry : std::filesystem::recursive_directory_iterator(
           path, std::filesystem::directory_options::skip_permission_denied,
           ec)) {
    if (ec) {
      break;
    }
    std::error_code entry_ec;
    if (entry.is_regular_file(entry_ec) && !entry_ec) {
      const auto sz = entry.file_size(entry_ec);
      if (!entry_ec) {
        total += sz;
      }
    }
  }
  return total;
}

inline Common::FileInfo *Common::make_file_info(const std::string &path) {
  std::string p = Common::home_path(path);
  std::error_code ec;
  if (!std::filesystem::exists(p, ec) || ec) {
    return nullptr;
  }

  const auto ftime = std::filesystem::last_write_time(p, ec);
  if (ec) {
    return nullptr;
  }

  std::uintmax_t bytes = get_size(p);

  while (bytes >= 1024) {
    bytes /= 1024;
  }

  const auto sys =
      std::chrono::time_point_cast<std::chrono::system_clock::duration>(
          ftime - decltype(ftime)::clock::now() +
          std::chrono::system_clock::now());
  const std::int64_t mtime =
      std::chrono::duration_cast<std::chrono::seconds>(sys.time_since_epoch())
          .count();

  FileInfo *f = (FileInfo *)malloc(sizeof(FileInfo));
  if (!f) {
    return nullptr;
  }
  f->size = bytes;
  f->mtime = mtime;

  return f;
};

std::string Common::home_path(const std::string &path) {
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

std::string Common::shorten_path_tail(const std::filesystem::path &p,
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

inline bool Common::safe_archive_path(const char *raw_path) {
  if (raw_path == nullptr || *raw_path == '\0') {
    return false;
  }
  if (raw_path[0] == '/' || raw_path[0] == '\\') {
    return false;
  }

  std::filesystem::path p(raw_path);
  for (const auto &part : p) {
    if (part == "..") {
      return false;
    }
  }
  return true;
}

std::string Common::sha256_file(const std::string &path) {
  std::ifstream file(path, std::ios::binary);
  if (!file) {
    return "";
  }

  std::unique_ptr<EVP_MD_CTX, decltype(&EVP_MD_CTX_free)> ctx(EVP_MD_CTX_new(),
                                                              EVP_MD_CTX_free);
  if (!ctx || EVP_DigestInit_ex(ctx.get(), EVP_sha256(), nullptr) != 1) {
    return "";
  }

  std::vector<char> buffer(65536);
  while (file) {
    file.read(buffer.data(), buffer.size());
    const std::streamsize count = file.gcount();
    if (count > 0 && EVP_DigestUpdate(ctx.get(), buffer.data(), count) != 1) {
      return "";
    }
  }
  if (file.bad()) {
    return "";
  }

  std::array<unsigned char, EVP_MAX_MD_SIZE> hash{};
  unsigned int length = 0;
  if (EVP_DigestFinal_ex(ctx.get(), hash.data(), &length) != 1) {
    return "";
  }

  std::string hex;
  for (unsigned int i = 0; i < length; ++i) {
    hex += fmt::format("{:02x}", hash[i]);
  }
  return hex;
}

bool Common::valid_hex64(std::string_view str) {
  if (str.length() != 64)
    return false;

  return std::all_of(str.begin(), str.end(),
                     [](unsigned char c) { return std::isxdigit(c); });
}

inline std::string Common::trim(std::string_view s) {
  while (!s.empty() && std::isspace(static_cast<unsigned char>(s.front()))) {
    s.remove_prefix(1);
  }
  while (!s.empty() && std::isspace(static_cast<unsigned char>(s.back()))) {
    s.remove_suffix(1);
  }

  std::string out(s);
  for (char &ch : out) {
    ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
  }
  return out;
}

std::string Common::get_curr_date() {
  std::time_t now = std::time(nullptr);
  std::tm *local_tm = std::localtime(&now);
  if (!local_tm) {
    return "";
  }

  char buffer[11];
  std::strftime(buffer, sizeof(buffer), "%Y-%m-%d", local_tm);
  return std::string(buffer);
}

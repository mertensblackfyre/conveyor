#pragma once

#include "../common.hh"
#include "../log.hh"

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

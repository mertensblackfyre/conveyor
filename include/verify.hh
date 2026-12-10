#pragma once

#include <iomanip>
#include <openssl/crypto.h>
#include <openssl/evp.h>
#include <sstream>
#include <string>
#include <vector>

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
  inline bool verify_file_existence(const std::string &path);
  inline bool verify_decompression(const std::string &path);

public:
  inline bool verify();
};

inline bool Verify::verify_file_existence(const std::string &path) {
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
};

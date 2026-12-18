#pragma once

#include "../common.hh"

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

std::string Common::home_path(const std::string &path) {
  if (path.rfind("~/", 0) == 0) {
    const char *home = std::getenv("HOME");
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

bool Common::valid_hex64(std::string_view str) {
  if (str.length() != 64)
    return false;

  return std::all_of(str.begin(), str.end(),
                     [](unsigned char c) { return std::isxdigit(c); });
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

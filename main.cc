#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <fmt/base.h>
#include <fmt/core.h>
#include <fmt/ostream.h>
#include <fmt/std.h>
#include <string>
#include <toml++/toml.hpp>
#include <unordered_map>
#include <utility>

std::unordered_map<std::string, std::unordered_map<std::string, std::string>>
    folders;

std::string home_path(const std::string &path) {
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

std::string get_curr_date() {
  std::time_t now = std::time(nullptr);
  std::tm *local_tm = std::localtime(&now);
  if (!local_tm) {
    return "";
  }

  char buffer[11];
  std::strftime(buffer, sizeof(buffer), "%Y-%m-%d", local_tm);
  return std::string(buffer);
}

int create_dir(const std::string &dir_name) {
  std::error_code ec;
  std::filesystem::create_directories(dir_name, ec);
  if (ec) {
    fmt::println("error creating dir: {} ({})", dir_name, ec.message());
    return EXIT_FAILURE;
  }
  return EXIT_SUCCESS;
}

int move(const std::string &src, const std::string &dest) {
  std::filesystem::path src_path(src);
  std::filesystem::path dest_path(dest);

  if (!std::filesystem::exists(src_path)) {
    fmt::println("error copying files: {} does not exist", src);
    return EXIT_FAILURE;
  }
  if (!std::filesystem::exists(dest_path)) {
    fmt::println("error copying files: {} does not exist", dest);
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
      fmt::println("error copying {}: {}", src, ec.message());
      return EXIT_FAILURE;
    }
    fmt::println("file {} copied successfully", src);
    return EXIT_SUCCESS;
  }

  if (std::filesystem::is_directory(src_path, ec)) {
    std::filesystem::copy(src_path, dest_path / src_path.filename(),
                          std::filesystem::copy_options::recursive |
                              std::filesystem::copy_options::overwrite_existing,
                          ec);
    if (ec) {
      fmt::println("error copying {}: {}", src, ec.message());
      return EXIT_FAILURE;
    }
    fmt::println("directory {} copied successfully", src);
    return EXIT_SUCCESS;
  }

  fmt::println("error copying {}: unsupported file type", src);
  return EXIT_FAILURE;
}

int backup(const std::string &output) {
  create_dir(output);
  std::string date = get_curr_date();

  for (const auto &[cat, contents] : folders) {
    std::filesystem::path category = std::filesystem::path(output) / cat;
    create_dir(category.string());
    for (const auto &[app_name, path] : contents) {
      std::filesystem::path app = category / (date + "-" + app_name);
      create_dir(app.string());
      move(home_path(path), app.string());
    }
  }
  return EXIT_SUCCESS;
}

int read_config(const std::string &file_name) {
  toml::table tbl;

  try {
    tbl = toml::parse_file(file_name);
  } catch (const toml::parse_error &err) {
    fmt::println("parsing failed: {}", err.what());
    return EXIT_FAILURE;
  }

  if (toml::table *apps = tbl["folders"].as_table()) {
    for (auto &&[app_name, app_node] : *apps) {
      if (toml::table *app_tbl = app_node.as_table()) {
        std::unordered_map<std::string, std::string> path_name;
        for (auto &&[key, val] : *app_tbl) {
          path_name.emplace(std::string(key.str()), val.value_or(""));
        }
        folders.emplace(std::string(app_name.str()), std::move(path_name));
      }
    }
  }
  return EXIT_SUCCESS;
}

int main() {
  if (read_config("config.toml") != EXIT_SUCCESS) {
    return EXIT_FAILURE;
  }

  std::string i = "backup";
  return backup(i);
}

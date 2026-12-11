#include "../include/backup.hh"
#include "../include/config.hh"
#include "../include/verify.hh"
#include <cstdlib>
#include <fmt/base.h>
#include <fmt/core.h>
#include <string>
#include <utility>

int main(int argc, char *argv[]) {

  std::string b = "tmp";
  Config::set_instance("../config.toml");
  auto folders = Config::get_instance();
  Helper::Args a = Helper::handle_args(argc, argv);

  if (a.backup) {
    Backup backup;
    for (const auto &[cat, contents] : folders) {
      std::string cat_ = cat.c_str();
      if (!contents.empty()) {
        for (const auto &[app_name, path] : contents) {
          std::pair<std::string, std::string> app_ = {app_name, path};
          backup.backup(b, cat_, app_);
        }
      }
    }
  } else if (a.verify) {

    Verify v;
    for (const auto &[cat, contents] : folders) {
      std::string cat_ = cat.c_str();
      if (!contents.empty()) {
        for (const auto &[app_name, path] : contents) {
          std::pair<std::string, std::string> app_ = {app_name, path};
          v.verify(b + "/" + cat_ + "/" + app_.first, app_.first);
        }
      }
    }
  }

  return EXIT_SUCCESS;
}

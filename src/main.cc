#include "../include/backup.hh"
#include "../include/config.hh"
#include "../include/manifest.hh"
#include "../include/verify.hh"
#include <cstdlib>
#include <fmt/base.h>
#include <fmt/core.h>
#include <logger.hpp>
#include <string>

int main(int argc, char *argv[]) {

  Config::set_instance("../config.toml");
  auto settings = Config::get_instance();
  auto dirs = settings.target_map;
  Common::Args a = Common::handle_args(argc, argv);

  Manifest m;

  if (!m.check_manifest(settings.dir_count)) {
    m.create_manifest(dirs);
    m.write_manifest();
  }

  // m.read_manifest();
  if (a.backup) {
    Backup backup;
    for (const auto &[cat, contents] : dirs) {
      std::string cat_ = cat.c_str();
      if (!contents.empty()) {
        for (const auto &[app_name, path] : contents) {
          std::pair<std::string, std::string> app_ = {app_name, path};
          // backup.backup(Helper::home_path(settings.backup_dir), cat_, app_);
        }
      }
    }
  } else if (a.verify) {

    Verify v;
    for (const auto &[cat, contents] : dirs) {
      std::string cat_ = cat.c_str();
      if (!contents.empty()) {
        for (const auto &[app_name, path] : contents) {
          std::pair<std::string, std::string> app_ = {app_name, path};
          // v.verify(Helper::home_path(settings.backup_dir) + "/" + cat_ + "/"
          // +
          //        app_.first);
        }
      }
    }
  }

  return EXIT_SUCCESS;
}

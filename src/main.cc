#include "../include/backup.hh"
#include "../include/config.hh"
#include "../include/manifest.hh"
#include "../include/verify.hh"
#include <cstdlib>
#include <fmt/base.h>
#include <fmt/core.h>
#include <logger.hpp>
#include <string>
#include <utility>

int main(int argc, char *argv[]) {
  Config::set_instance("../config.toml");
  auto settings = Config::get_instance();
  auto dirs = settings.target_map;
  Common::Args a = Common::handle_args(argc, argv);

  Manifest m;
  const bool had_manifest = m.check_manifest();
  if (!had_manifest) {
    m.create_manifest(dirs);
    m.write_manifest();
  }

  if (a.backup) {
    Backup backup;
    for (const auto &[cat, contents] : dirs) {
      if (contents.empty()) {
        continue;
      }
      for (const auto &[app_name, path] : contents) {
        const std::string resolved_path = Common::home_path(path);

        if (had_manifest && !backup.is_path_changed(resolved_path)) {
          console_log(logalter::LogLevel::INFO,
                      fmt::format("skipping unchanged target {}", app_name));
          continue;
        }

        std::pair<std::string, std::string> app_ = {app_name, path};
        backup.backup(Common::home_path(settings.backup_dir), cat, app_);
      }
    }

    if (had_manifest) {
      m.repair_manifest(dirs);
    }
  } else if (a.verify) {
    Verify v;
    bool all_verified = true;

    for (const auto &[cat, contents] : dirs) {
      if (contents.empty()) {
        continue;
      }
      for (const auto &[app_name, path] : contents) {
        const std::string target_verify_path =
            Common::home_path(settings.backup_dir) + "/" + cat + "/" + app_name;
        if (!v.verify(target_verify_path)) {
          all_verified = false;
        }
      }
    }

    if (!all_verified) {
      return EXIT_FAILURE;
    }
  }

  return EXIT_SUCCESS;
}

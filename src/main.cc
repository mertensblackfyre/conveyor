#include "../include/backup.hh"
#include "../include/config.hh"
#include "../include/manifest.hh"
#include "../include/upload.hh"
#include "../include/verify.hh"
#include <cstdlib>
#include <fmt/base.h>
#include <fmt/core.h>
#include <logger.hpp>
#include <string>
#include <utility>

int main(int argc, char *argv[]) {
  Common::Args a = Common::handle_args(argc, argv);
  if (!a.backup && !a.verify && !a.check && !a.upload && !a.prune) {
    return EXIT_SUCCESS;
  }

  if (!Config::set_instance("../config.toml")) {
    return EXIT_FAILURE;
  }
  const auto &settings = Config::get_instance();
  const auto &dirs = settings.target_map;

  const std::string backup_dir = Common::home_path(settings.backup_dir);
  const std::string manifest_path = backup_dir + "/manifest.json";
  Manifest m(manifest_path);

  const bool had_manifest = m.check_manifest();
  if (!had_manifest) {
    m.create_manifest(dirs);
    m.write_manifest();
  }

  if (a.check) {
    m.check_changes(dirs);
  }

  Backup backup;
  Verify v;
  Upload u;
  bool all_verified = true;
  bool all_uploaded = true;

  if (a.backup || a.verify || a.upload) {
    for (const auto &[cat, contents] : dirs) {
      if (contents.empty()) {
        continue;
      }
      for (const auto &[app_name, path] : contents) {
        const std::string target_dir =
            backup_dir + "/" + cat + "/" + app_name;

        if (a.backup) {
          const std::string resolved_path = Common::home_path(path);

          if (had_manifest &&
              !backup.is_path_changed(resolved_path, manifest_path)) {
            console_log(logalter::LogLevel::INFO,
                        fmt::format("skipping unchanged target {}", app_name));
          } else {
            std::pair<std::string, std::string> app_ = {app_name, path};
            backup.backup(backup_dir, cat, app_);
          }
        }

        bool verified_ok = true;
        if (a.verify) {
          if (!v.verify(target_dir)) {
            all_verified = false;
            verified_ok = false;
          }
        }

        if (a.upload && verified_ok) {
          if (!u.upload(target_dir)) {
            all_uploaded = false;
          }
        }
      }
    }
  }

  if (a.backup && had_manifest) {
    m.repair_manifest(dirs);
  }

  if ((a.verify && !all_verified) || (a.upload && !all_uploaded)) {
    return EXIT_FAILURE;
  }

  return EXIT_SUCCESS;
}

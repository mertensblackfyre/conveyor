#include "../include/backup.hh"
#include "../include/config.hh"
#include <cstdlib>
#include <fmt/base.h>
#include <fmt/core.h>
#include <string>

int main(int argc, char *argv[]) {

  Config::set_instance("../config.toml");
  auto folders = Config::get_instance();

  Helper::Args a = Helper::handle_args(argc, argv);

  if (a.backup) {
    Backup backup;
    backup.backup("tmp", folders);
  }

  return EXIT_SUCCESS;
}

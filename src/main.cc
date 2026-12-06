
#include "../include/backup.hh"
#include "../include/config.hh"

int main() {

  Config::set_instance("../config.toml");
  auto folders = Config::get_instance();

  Backup backup;
  backup.backup("tmp", folders);
}

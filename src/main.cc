// #include "../include/backup.hh"
// #include "../include/config.hh"
#include <algorithm>
#include <array>
#include <cstdlib>
#include <fmt/core.h>
#include <string>
#include <string_view>
#include <vector>

constexpr std::array<std::string_view, 6> valid_flags{
    "--backup", "--upload", "--verify", "--prune", "--all", "--help"};

void print_usage(FILE *out = stdout) {
  fmt::print(out,
             "Usage: conveyor [options]\n"
             "\n"
             "Options:\n"
             "  --backup    Create archive backups from configured targets\n"
             "  --upload    Upload archives to configured remote storage\n"
             "  --verify    Verify archive integrity using checksums\n"
             "  --prune     Remove old archives according to retention rules\n"
             "  --all       Run backup, verify, prune, and upload steps\n"
             "  --help      Display this usage message\n");
}

int main(int argc, char *argv[]) {
  std::vector<std::string> args(argv + 1, argv + argc);
  bool backup = false, upload = false, verify = false, prune = false;

  for (int i = 0; i < argc; ++i) {
    if (!std::any_of(valid_flags.begin(), valid_flags.end(),
                     [&](std::string_view flag) { return args[i] == flag; })) {
      print_usage();
      return EXIT_FAILURE;
    }

    if (args[i] == "--help") {
      print_usage();
      return EXIT_SUCCESS;
    }

    if (args[i] == "--backup")
      backup = true;
    if (args[i] == "--upload")
      backup = true;
    if (args[i] == "--prune")
      backup = true;
    if (args[i] == "--help")
      backup = true;
  }

  /*
   * An option to backup
   * An option to prune
   * An option to download
   * An option to prune
   */

  // Config::set_instance("../config.toml");
  // auto folders = Config::get_instance();

  // Backup backup;
  // backup.backup("tmp", folders);
}

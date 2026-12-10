#include "../include/backup.hh"
#include "../include/config.hh"
#include <algorithm>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <fmt/base.h>
#include <fmt/core.h>
#include <string>
#include <string_view>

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
             "  --help      Display this usage message\n\n");
}

int main(int argc, char *argv[]) {
  bool backup = false, upload = false, verify = false, prune = false;

  if (argc < 2) {
    print_usage(stderr);
    return EXIT_FAILURE;
  }

  for (int i = 1; i < argc; ++i) {
    std::string arg = argv[i] ? argv[i] : "";
    bool known =
        std::any_of(valid_flags.begin(), valid_flags.end(),
                    [&](std::string_view flag) { return arg == flag; });
    if (!known) {
      print_usage(stderr);
      return EXIT_FAILURE;
    }

    if (arg == "--help") {
      print_usage();
      return EXIT_SUCCESS;
    }

    if (arg == "--backup")
      backup = true;
    if (arg == "--upload")
      upload = true;
    if (arg == "--prune")
      prune = true;
    if (arg == "--verify")
      verify = true;
  }

  Config::set_instance("../config.toml");
  auto folders = Config::get_instance();

  if (backup) {
    Backup backup;
    backup.backup("tmp", folders);
  }

  return EXIT_SUCCESS;
}

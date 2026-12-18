#pragma once

#include <algorithm>
#include <array>
#include <cstdio>
#include <fmt/base.h>
#include <fmt/format.h>
#include <string>
#include <string_view>

class Args {

private:
  static inline std::array<std::string_view, 7> valid_flags{
      "--backup", "--upload", "--verify", "--prune",
      "--all",    "--help",   "--check"};
  static inline void print_usage(FILE *out = stdout);

public:
  struct Options {
    bool backup = false, upload = false, verify = false, prune = false,
         check = false;
  };
  static inline Options handle_args(int argc, char *argv[]);
};

void Args::print_usage(FILE *out) {
  fmt::print(out,
             "Usage: conveyor [options]\n"
             "\n"
             "Options:\n"
             "  --backup    Create archive backups from configured targets\n"
             "  --upload    Upload archives to configured remote storage\n"
             "  --verify    Verify archive integrity using checksums\n"
             "  --prune     Remove old archives according to retention rules\n"
             "  --check     Check which files had changed\n"
             "  --all       Run backup, verify, prune, and upload steps\n"
             "  --help      Display this usage message\n\n");
}

Args::Options Args::handle_args(int argc, char *argv[]) {

  Args::Options a;

  if (argc < 2) {
    print_usage(stderr);
    return a;
  }

  for (int i = 1; i < argc; ++i) {
    std::string arg = argv[i] ? argv[i] : "";
    bool known =
        std::any_of(valid_flags.begin(), valid_flags.end(),
                    [&](std::string_view flag) { return arg == flag; });
    if (!known) {
      print_usage(stderr);
      return Options{};
    }

    if (arg == "--help") {
      print_usage();
      return a;
    }

    if (arg == "--all") {
      a.verify = true;
      a.prune = true;
      a.upload = true;
      a.backup = true;
      return a;
    }

    if (arg == "--backup")
      a.backup = true;
    if (arg == "--upload")
      a.upload = true;
    if (arg == "--prune")
      a.prune = true;
    if (arg == "--verify")
      a.verify = true;
    if (arg == "--check")
      a.check = true;
  }

  return a;
}

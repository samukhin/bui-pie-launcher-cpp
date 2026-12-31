#include "cli.hpp"

#include <cerrno>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <string>

namespace bui_pie {
namespace {

constexpr const char* kVersion = BUI_PIE_LAUNCHER_VERSION;

void print_usage(FILE* out)
{
  std::fprintf(out,
               "usage: bui-pie-launcher [-h] [--list] [--chooser] [--indicator]\n"
               "                        [--command CMD] [--interval DURATION] [--center]\n"
               "                        [--theme {dark,light}] [--debug] [--version]\n"
               "\n"
               "Wayland layer-shell pie menu application launcher built with BUI.\n"
               "\n"
               "options:\n"
               "  -h, --help            show this help message and exit\n"
               "  --list                list discovered applications, their categories and\n"
               "                        commands, then exit\n"
               "  --chooser             read source lines from stdin and show a pie chooser;\n"
               "                        print the selected line to stdout\n"
               "  --indicator           run a persistent indicator pie labelled with command\n"
               "                        output; requires --command\n"
               "  --command CMD         shell command whose stdout labels the indicator\n"
               "  --interval DURATION   indicator refresh interval (e.g. 2s, 500ms)\n"
               "  --center              open the pie in the center of the screen instead of at\n"
               "                        the pointer\n"
               "  --theme {dark,light}  BUI theme (default: dark)\n"
               "  --debug               write launcher diagnostics to stderr\n"
               "  --version             show program's version number and exit\n");
}

}

bool parse_duration_ms(const std::string& value, int* out_ms)
{
  if (!out_ms || value.empty()) {
    return false;
  }
  errno = 0;
  char* end = nullptr;
  const double number = std::strtod(value.c_str(), &end);
  if (errno != 0 || end == value.c_str() || !std::isfinite(number)) {
    return false;
  }
  const size_t pos = static_cast<size_t>(end - value.c_str());
  if (pos >= value.size()) {
    return false;
  }
  const std::string unit = value.substr(pos);
  double multiplier = 0.0;
  if (unit == "ms") {
    multiplier = 1.0;
  }
  else if (unit == "s") {
    multiplier = 1000.0;
  }
  else if (unit == "m") {
    multiplier = 60000.0;
  }
  else if (unit == "h") {
    multiplier = 3600000.0;
  }
  else {
    return false;
  }
  const double ms = number * multiplier;
  if (ms < 1.0 || ms > static_cast<double>(std::numeric_limits<int>::max())) {
    return false;
  }
  *out_ms = static_cast<int>(std::llround(ms));
  return *out_ms > 0;
}

int parse_cli(int argc, char** argv, CliOptions* out)
{
  if (!out) {
    return 2;
  }
  if (const char* env_theme = std::getenv("BUI_PIE_LAUNCHER_THEME"); env_theme && *env_theme) {
    out->pie.theme = env_theme;
  }

  for (int i = 1; i < argc; ++i) {
    const std::string arg = argv[i];
    if (arg == "-h" || arg == "--help") {
      print_usage(stdout);
      return 0;
    }
    if (arg == "--version") {
      std::printf("bui-pie-launcher %s\n", kVersion);
      return 0;
    }
    if (arg == "--list") {
      out->list = true;
      continue;
    }
    if (arg == "--chooser") {
      out->chooser = true;
      continue;
    }
    if (arg == "--indicator") {
      out->indicator = true;
      continue;
    }
    if (arg == "--command" || arg.rfind("--command=", 0) == 0) {
      std::string value;
      if (arg == "--command") {
        if (i + 1 >= argc) {
          std::fprintf(stderr, "bui-pie-launcher: error: argument --command: expected one argument\n");
          return 2;
        }
        value = argv[++i];
      }
      else {
        value = arg.substr(10);
      }
      if (value.empty()) {
        std::fprintf(stderr, "bui-pie-launcher: error: argument --command: value must not be empty\n");
        return 2;
      }
      out->command = value;
      continue;
    }
    if (arg == "--interval" || arg.rfind("--interval=", 0) == 0) {
      std::string value;
      if (arg == "--interval") {
        if (i + 1 >= argc) {
          std::fprintf(stderr, "bui-pie-launcher: error: argument --interval: expected one argument\n");
          return 2;
        }
        value = argv[++i];
      }
      else {
        value = arg.substr(11);
      }
      int parsed = 0;
      if (!parse_duration_ms(value, &parsed)) {
        std::fprintf(stderr,
                     "bui-pie-launcher: error: argument --interval: invalid duration: '%s' "
                     "(use e.g. 500ms, 2s, 1m)\n",
                     value.c_str());
        return 2;
      }
      out->interval = value;
      out->interval_ms = parsed;
      continue;
    }
    if (arg == "--center") {
      out->pie.center = true;
      continue;
    }
    if (arg == "--debug") {
      out->pie.debug = true;
      continue;
    }
    if (arg == "--theme" || arg.rfind("--theme=", 0) == 0) {
      std::string value;
      if (arg == "--theme") {
        if (i + 1 >= argc) {
          std::fprintf(stderr, "bui-pie-launcher: error: argument --theme: expected one argument\n");
          return 2;
        }
        value = argv[++i];
      }
      else {
        value = arg.substr(8);
      }
      if (value != "dark" && value != "light") {
        std::fprintf(stderr,
                     "bui-pie-launcher: error: argument --theme: invalid choice: '%s' "
                     "(choose from 'dark', 'light')\n",
                     value.c_str());
        return 2;
      }
      out->pie.theme = value;
      continue;
    }
    std::fprintf(stderr, "bui-pie-launcher: error: unrecognized arguments: %s\n", arg.c_str());
    print_usage(stderr);
    return 2;
  }
  if (out->indicator && out->chooser) {
    std::fprintf(stderr, "bui-pie-launcher: error: --indicator cannot be used with --chooser\n");
    return 2;
  }
  if (out->indicator && out->command.empty()) {
    std::fprintf(stderr, "bui-pie-launcher: error: --indicator requires --command\n");
    return 2;
  }
  if (out->pie.theme != "dark" && out->pie.theme != "light") {
    std::fprintf(stderr,
                 "bui-pie-launcher: error: invalid BUI_PIE_LAUNCHER_THEME: '%s' "
                 "(choose from 'dark', 'light')\n",
                 out->pie.theme.c_str());
    return 2;
  }
  return -1;
}

}

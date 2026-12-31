#include "desktop.hpp"
#include "desktop_internal.hpp"

#include <algorithm>
#include <cerrno>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <filesystem>
#include <string>
#include <system_error>
#include <unistd.h>
#include <utility>
#include <vector>

extern char** environ;

namespace bui_pie {
namespace {

namespace fs = std::filesystem;

struct TerminalCommand {
  const char* name;
  std::vector<const char*> args;
};

const std::vector<TerminalCommand>& terminal_commands()
{
  static const std::vector<TerminalCommand> commands = {
      {"alacritty", {"alacritty", "-e"}},
      {"kitty", {"kitty"}},
      {"foot", {"foot"}},
      {"wezterm", {"wezterm", "start", "--"}},
      {"xterm", {"xterm", "-e"}},
      {"uxterm", {"uxterm", "-e"}},
      {"terminology", {"terminology", "-e"}},
      {"gnome-terminal", {"gnome-terminal", "--"}},
      {"konsole", {"konsole", "-e"}},
      {"xfce4-terminal", {"xfce4-terminal", "-x"}},
      {"tilix", {"tilix", "-e"}},
      {"st", {"st", "-e"}},
      {"urxvt", {"urxvt", "-e"}},
      {"rxvt", {"rxvt", "-e"}},
  };
  return commands;
}

const std::vector<std::string>& terminal_order()
{
  static const std::vector<std::string> order = {
      "alacritty", "kitty", "foot", "wezterm", "xterm", "uxterm", "terminology",
      "gnome-terminal", "konsole", "xfce4-terminal", "tilix", "st", "urxvt", "rxvt",
  };
  return order;
}

EnvMap env_or_current(const EnvMap* env)
{
  return env ? *env : current_environment();
}

}

EnvMap current_environment()
{
  EnvMap env;
  if (!environ) {
    return env;
  }
  for (char** entry = environ; *entry; ++entry) {
    const char* eq = std::strchr(*entry, '=');
    if (!eq) {
      continue;
    }
    env.emplace(std::string(*entry, static_cast<size_t>(eq - *entry)), std::string(eq + 1));
  }
  return env;
}

std::vector<std::string> split_shell_words(const std::string& text)
{
  std::vector<std::string> out;
  std::string cur;
  bool has = false;
  bool single = false;
  bool dbl = false;
  bool escape = false;
  for (char c : text) {
    if (escape) {
      cur.push_back(c);
      has = true;
      escape = false;
      continue;
    }
    if (single) {
      if (c == '\'') {
        single = false;
      }
      else {
        cur.push_back(c);
        has = true;
      }
      continue;
    }
    if (dbl) {
      if (c == '"') {
        dbl = false;
      }
      else if (c == '\\') {
        escape = true;
        has = true;
      }
      else {
        cur.push_back(c);
        has = true;
      }
      continue;
    }
    if (c == '\\') {
      escape = true;
      has = true;
      continue;
    }
    if (c == '\'') {
      single = true;
      has = true;
      continue;
    }
    if (c == '"') {
      dbl = true;
      has = true;
      continue;
    }
    if (std::isspace(static_cast<unsigned char>(c))) {
      if (has) {
        out.push_back(std::move(cur));
        cur.clear();
        has = false;
      }
      continue;
    }
    cur.push_back(c);
    has = true;
  }
  if (escape || single || dbl) {
    return {};
  }
  if (has) {
    out.push_back(std::move(cur));
  }
  return out;
}

std::string shell_join(const std::vector<std::string>& argv)
{
  std::string out;
  for (size_t i = 0; i < argv.size(); ++i) {
    if (i) {
      out.push_back(' ');
    }
    const std::string& arg = argv[i];
    if (!arg.empty()) {
      bool safe = true;
      for (unsigned char c : arg) {
        if (!(std::isalnum(c) || c == '_' || c == '-' || c == '.' || c == '/' || c == ':' ||
              c == '@' || c == '%' || c == '+' || c == '=' || c == ',')) {
          safe = false;
          break;
        }
      }
      if (safe) {
        out += arg;
        continue;
      }
    }
    out.push_back('\'');
    for (char c : arg) {
      if (c == '\'') {
        out += "'\\''";
      }
      else {
        out.push_back(c);
      }
    }
    out.push_back('\'');
  }
  return out;
}

std::vector<std::string> terminal_prefix(const EnvMap* env_ptr)
{
  const EnvMap env = env_or_current(env_ptr);
  if (const auto it = env.find("BUI_PIE_LAUNCHER_TERMINAL"); it != env.end()) {
    const std::string override_value = detail::trim(it->second);
    if (!override_value.empty()) {
      std::vector<std::string> parts = split_shell_words(override_value);
      if (!parts.empty()) {
        return parts;
      }
    }
  }
  if (const auto it = env.find("TERMINAL"); it != env.end()) {
    const std::string configured = detail::trim(it->second);
    if (!configured.empty()) {
      std::vector<std::string> parts = split_shell_words(configured);
      if (!parts.empty() && detail::find_executable(parts[0], env)) {
        const std::string base = fs::path(parts[0]).filename().string();
        for (const TerminalCommand& command : terminal_commands()) {
          if (base == command.name) {
            std::vector<std::string> result = parts;
            for (size_t i = 1; i < command.args.size(); ++i) {
              result.emplace_back(command.args[i]);
            }
            return result;
          }
        }
        return parts;
      }
    }
  }
  for (const std::string& name : terminal_order()) {
    if (detail::find_executable(name, env)) {
      for (const TerminalCommand& command : terminal_commands()) {
        if (name == command.name) {
          std::vector<std::string> result;
          for (const char* arg : command.args) {
            result.emplace_back(arg);
          }
          return result;
        }
      }
    }
  }
  return {};
}

std::vector<std::string> build_launch_argv(const DesktopApp& app, const EnvMap* env)
{
  if (!app.terminal) {
    return app.exec_argv;
  }
  const std::vector<std::string> prefix = terminal_prefix(env);
  if (prefix.empty()) {
    throw LaunchError("no terminal emulator found for a Terminal=true application");
  }
  std::vector<std::string> argv = prefix;
  argv.insert(argv.end(), app.exec_argv.begin(), app.exec_argv.end());
  return argv;
}

pid_t launch_app(const DesktopApp& app, const EnvMap* env)
{
  const std::vector<std::string> argv = build_launch_argv(app, env);
  if (argv.empty()) {
    throw LaunchError("empty command");
  }
  std::string cwd;
  if (!app.cwd.empty()) {
    std::error_code ec;
    if (fs::is_directory(fs::path(app.cwd), ec) && !ec) {
      cwd = app.cwd;
    }
  }
  std::vector<char*> raw_argv;
  raw_argv.reserve(argv.size() + 1);
  for (const std::string& arg : argv) {
    raw_argv.push_back(const_cast<char*>(arg.c_str()));
  }
  raw_argv.push_back(nullptr);

  std::fflush(nullptr);
  const pid_t pid = ::fork();
  if (pid < 0) {
    throw LaunchError(std::string("fork failed: ") + std::strerror(errno));
  }
  if (pid == 0) {
    ::setsid();
    const int devnull = ::open("/dev/null", O_RDWR);
    if (devnull >= 0) {
      ::dup2(devnull, STDIN_FILENO);
      ::dup2(devnull, STDOUT_FILENO);
      ::dup2(devnull, STDERR_FILENO);
      if (devnull > STDERR_FILENO) {
        ::close(devnull);
      }
    }

    const long max_fd = ::sysconf(_SC_OPEN_MAX);
    const int limit = max_fd > 0 && max_fd < 65536 ? static_cast<int>(max_fd) : 65536;
    for (int fd = STDERR_FILENO + 1; fd < limit; ++fd) {
      ::close(fd);
    }
    if (!cwd.empty() && ::chdir(cwd.c_str()) != 0) {
      ::_exit(127);
    }
    ::execvp(raw_argv[0], raw_argv.data());
    ::_exit(127);
  }
  return pid;
}
}

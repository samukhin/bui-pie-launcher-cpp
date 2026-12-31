#pragma once

#include <map>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

#include <sys/types.h>

#include "text_util.hpp"

namespace bui_pie {

using EnvMap = std::map<std::string, std::string>;

class ExecParseError : public std::runtime_error {
 public:
  using std::runtime_error::runtime_error;
};

class LaunchError : public std::runtime_error {
 public:
  using std::runtime_error::runtime_error;
};

struct DesktopEntry {
  std::string desktop_id;
  std::string path;
  std::string type;
  std::string name;
  std::string comment;
  std::vector<std::string> exec_argv;
  std::string icon;
  std::vector<std::string> categories;
  bool terminal = false;
  bool no_display = false;
  bool hidden = false;
  std::vector<std::string> only_show_in;
  std::vector<std::string> not_show_in;
  std::string try_exec;
  std::string cwd;
};

struct DesktopApp {
  std::string desktop_id;
  std::string name;
  std::string comment;
  std::vector<std::string> exec_argv;
  std::string icon;
  std::vector<std::string> categories;
  bool terminal = false;
  std::string path;
  std::string cwd;
};

EnvMap current_environment();

std::vector<std::string> split_exec(const std::string& raw);
std::optional<DesktopEntry> read_desktop_entry(
    const std::string& path,
    const std::optional<std::string>& desktop_id = std::nullopt,
    const std::optional<std::string>& locale = std::nullopt);

std::vector<DesktopApp> load_applications(const EnvMap* env = nullptr);

std::vector<std::string> terminal_prefix(const EnvMap* env = nullptr);
std::vector<std::string> build_launch_argv(const DesktopApp& app, const EnvMap* env = nullptr);
pid_t launch_app(const DesktopApp& app, const EnvMap* env = nullptr);

std::string shell_join(const std::vector<std::string>& argv);
std::vector<std::string> split_shell_words(const std::string& text);

}

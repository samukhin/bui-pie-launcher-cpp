#include "desktop.hpp"
#include "desktop_internal.hpp"

#include <algorithm>
#include <cerrno>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <optional>
#include <system_error>
#include <unistd.h>
#include <unordered_set>
#include <utility>
#include <vector>

namespace bui_pie {
namespace {

namespace fs = std::filesystem;

bool is_executable_file(const std::string& path)
{
  std::error_code ec;
  if (!fs::is_regular_file(fs::path(path), ec) || ec) {
    return false;
  }
  return ::access(path.c_str(), X_OK) == 0;
}

bool command_available(
    const std::vector<std::string>& argv,
    const std::string& try_exec,
    const EnvMap& env)
{
  if (argv.empty()) {
    return false;
  }
  if (!try_exec.empty() && !detail::find_executable(try_exec, env)) {
    return false;
  }
  return detail::find_executable(argv[0], env).has_value();
}

std::string home_from_passwd()
{
  std::ifstream in("/etc/passwd");
  if (!in) {
    return {};
  }
  const uid_t uid = ::getuid();
  std::string line;
  while (std::getline(in, line)) {
    std::vector<std::string> fields;
    size_t start = 0;
    while (start <= line.size()) {
      const size_t colon = line.find(':', start);
      fields.push_back(line.substr(
          start, colon == std::string::npos ? std::string::npos : colon - start));
      if (colon == std::string::npos) {
        break;
      }
      start = colon + 1;
    }
    if (fields.size() < 6) {
      continue;
    }
    errno = 0;
    char* end = nullptr;
    const unsigned long long value = std::strtoull(fields[2].c_str(), &end, 10);
    if (errno == 0 && end != fields[2].c_str() && *end == '\0' &&
        value == static_cast<unsigned long long>(uid)) {
      return fields[5];
    }
  }
  return {};
}

std::string home_directory(const EnvMap& env)
{
  const auto it = env.find("HOME");
  if (it != env.end() && !it->second.empty()) {
    return it->second;
  }
  const std::string passwd_home = home_from_passwd();
  if (!passwd_home.empty()) {
    return passwd_home;
  }
  return "/";
}

std::vector<std::string> split_colon(const std::string& raw)
{
  std::vector<std::string> out;
  size_t start = 0;
  while (start <= raw.size()) {
    const size_t colon = raw.find(':', start);
    const std::string part = raw.substr(
        start, colon == std::string::npos ? std::string::npos : colon - start);
    if (!part.empty()) {
      out.push_back(part);
    }
    if (colon == std::string::npos) {
      break;
    }
    start = colon + 1;
  }
  return out;
}

std::vector<std::string> application_dirs(const EnvMap& env)
{
  const std::string home = home_directory(env);
  std::string data_home;
  if (const auto it = env.find("XDG_DATA_HOME"); it != env.end() && !it->second.empty()) {
    data_home = it->second;
  }
  else {
    data_home = home + "/.local/share";
  }
  std::vector<std::string> data_dirs;
  data_dirs.push_back(data_home);
  std::string data_dirs_raw = "/usr/local/share:/usr/share";
  if (const auto it = env.find("XDG_DATA_DIRS"); it != env.end() && !it->second.empty()) {
    data_dirs_raw = it->second;
  }
  for (const std::string& dir : split_colon(data_dirs_raw)) {
    if (std::find(data_dirs.begin(), data_dirs.end(), dir) == data_dirs.end()) {
      data_dirs.push_back(dir);
    }
  }
  const std::vector<std::string> extras = {
      home + "/.local/share/flatpak/exports/share",
      "/var/lib/flatpak/exports/share",
  };
  for (const std::string& extra : extras) {
    std::error_code ec;
    if (fs::is_directory(fs::path(extra), ec) && !ec &&
        std::find(data_dirs.begin(), data_dirs.end(), extra) == data_dirs.end()) {
      data_dirs.push_back(extra);
    }
  }
  std::vector<std::string> result;
  for (const std::string& data_dir : data_dirs) {
    const std::string app_dir = data_dir + "/applications";
    if (std::find(result.begin(), result.end(), app_dir) == result.end()) {
      result.push_back(app_dir);
    }
  }
  return result;
}

void scan_desktop_files(const std::string& dir, std::vector<std::string>& out)
{
  std::error_code ec;
  fs::directory_iterator it(fs::path(dir), ec);
  if (ec) {
    return;
  }
  std::vector<fs::directory_entry> files;
  std::vector<fs::directory_entry> dirs;
  for (const fs::directory_entry& entry : it) {
    std::error_code type_ec;
    const bool symlink = entry.is_symlink(type_ec);
    if (!symlink && entry.is_directory(type_ec) && !type_ec) {
      dirs.push_back(entry);
    }
    else {
      files.push_back(entry);
    }
  }
  auto by_name = [](const fs::directory_entry& a, const fs::directory_entry& b) {
    return a.path().filename().string() < b.path().filename().string();
  };
  std::sort(files.begin(), files.end(), by_name);
  std::sort(dirs.begin(), dirs.end(), by_name);
  for (const fs::directory_entry& entry : files) {
    const std::string name = entry.path().filename().string();
    if (name.size() >= 8 && name.compare(name.size() - 8, 8, ".desktop") == 0) {
      out.push_back(entry.path().string());
    }
  }
  for (const fs::directory_entry& entry : dirs) {
    scan_desktop_files(entry.path().string(), out);
  }
}

}

std::vector<DesktopApp> load_applications(const EnvMap* env_ptr)
{
  const EnvMap env = env_ptr ? *env_ptr : current_environment();
  std::string locale;
  for (const char* key : {"LC_ALL", "LC_MESSAGES", "LANG"}) {
    if (const auto it = env.find(key); it != env.end() && !it->second.empty()) {
      locale = it->second;
      break;
    }
  }
  std::unordered_set<std::string> desktops;
  if (const auto it = env.find("XDG_CURRENT_DESKTOP"); it != env.end()) {
    for (const std::string& d : split_colon(it->second)) {
      desktops.insert(d);
    }
  }
  desktops.insert("niri");

  std::unordered_set<std::string> seen_ids;
  std::vector<DesktopApp> apps;
  for (const std::string& app_dir : application_dirs(env)) {
    std::error_code ec;
    if (!fs::is_directory(fs::path(app_dir), ec) || ec) {
      continue;
    }
    std::vector<std::string> files;
    scan_desktop_files(app_dir, files);
    for (const std::string& full : files) {
      std::string rel = fs::path(full).lexically_relative(fs::path(app_dir)).generic_string();
      std::string desktop_id = rel;
      std::replace(desktop_id.begin(), desktop_id.end(), '/', '-');
      if (seen_ids.count(desktop_id)) {
        continue;
      }
      const std::optional<DesktopEntry> entry =
          read_desktop_entry(full, desktop_id, locale);
      if (!entry) {
        continue;
      }
      seen_ids.insert(desktop_id);
      if (entry->hidden || entry->no_display || entry->type != "Application") {
        continue;
      }
      if (!entry->only_show_in.empty()) {
        bool matches = false;
        for (const std::string& d : entry->only_show_in) {
          if (desktops.count(d)) {
            matches = true;
            break;
          }
        }
        if (!matches) {
          continue;
        }
      }
      bool blocked = false;
      for (const std::string& d : entry->not_show_in) {
        if (desktops.count(d)) {
          blocked = true;
          break;
        }
      }
      if (blocked) {
        continue;
      }
      if (!command_available(entry->exec_argv, entry->try_exec, env)) {
        continue;
      }
      DesktopApp app;
      app.desktop_id = entry->desktop_id;
      app.name = entry->name;
      app.comment = entry->comment;
      app.exec_argv = entry->exec_argv;
      app.icon = entry->icon;
      app.categories = entry->categories;
      app.terminal = entry->terminal;
      app.path = entry->path;
      app.cwd = entry->cwd;
      apps.push_back(std::move(app));
    }
  }
  std::sort(apps.begin(), apps.end(), [](const DesktopApp& a, const DesktopApp& b) {
    const std::string an = lowercase_utf8(a.name);
    const std::string bn = lowercase_utf8(b.name);
    if (an != bn) {
      return an < bn;
    }
    return a.desktop_id < b.desktop_id;
  });
  return apps;
}

namespace detail {

std::optional<std::string> find_executable(const std::string& program, const EnvMap& env)
{
  if (program.empty()) {
    return std::nullopt;
  }
  if (program.find('/') != std::string::npos) {
    if (is_executable_file(program)) {
      return program;
    }
    return std::nullopt;
  }
  std::string path;
  const auto it = env.find("PATH");
  if (it != env.end()) {
    path = it->second;
  }
  else {
    path = "/bin:/usr/bin";
  }
  size_t start = 0;
  while (start <= path.size()) {
    const size_t colon = path.find(':', start);
    const std::string dir = path.substr(start, colon == std::string::npos ? std::string::npos : colon - start);
    const std::string candidate = (dir.empty() ? std::string(".") : dir) + "/" + program;
    if (is_executable_file(candidate)) {
      return candidate;
    }
    if (colon == std::string::npos) {
      break;
    }
    start = colon + 1;
  }
  return std::nullopt;
}

}

}

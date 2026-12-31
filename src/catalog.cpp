#include "catalog.hpp"

#include <algorithm>
#include <cctype>
#include <map>
#include <set>
#include <unordered_map>
#include <unordered_set>

namespace bui_pie {
namespace {

struct CategorySpec {
  const char* key;
  const char* label;
  const char* icon;
  std::vector<const char*> wanted;
};

const std::vector<CategorySpec>& category_specs()
{
  static const std::vector<CategorySpec> specs = {
      {"terminals", "Terminals", "CONSOLE", {"TerminalEmulator"}},
      {"development",
       "Development",
       "FILE_SCRIPT",
       {"Development", "IDE", "TextEditor", "RevisionControl", "Building", "Debugger",
        "Profiling", "GUIDesigner", "WebDevelopment"}},
      {"internet",
       "Internet",
       "INTERNET",
       {"Network", "WebBrowser", "Email", "Chat", "InstantMessaging", "IRCClient", "Feed",
        "FileTransfer", "P2P", "RemoteAccess", "Telephony", "VideoConference"}},
      {"graphics",
       "Graphics",
       "IMAGE",
       {"Graphics", "2DGraphics", "3DGraphics", "VectorGraphics", "RasterGraphics", "Scanning",
        "Photography", "Publishing"}},
      {"office",
       "Office",
       "FILE_TEXT",
       {"Office", "WordProcessor", "Spreadsheet", "Presentation", "Calendar",
        "ContactManagement", "Finance", "Database", "Dictionary", "Chart"}},
      {"media",
       "Media",
       "PLAY",
       {"AudioVideo", "Audio", "Video", "Player", "Recorder", "Sequencer", "Tuner", "TV",
        "Mixer"}},
      {"games",
       "Games",
       "PLAY",
       {"Game", "ActionGame", "AdventureGame", "ArcadeGame", "BoardGame", "BlocksGame",
        "CardGame", "KidsGame", "LogicGame", "RolePlaying", "Shooter", "Simulation", "SportsGame",
        "StrategyGame"}},
      {"settings",
       "Settings",
       "PREFERENCES",
       {"Settings", "DesktopSettings", "HardwareSettings", "GTK", "Qt", "PackageManager",
        "Printing", "X-XFCE-SettingsDialog", "X-XFCE-HardwareSettings"}},
      {"system",
       "System",
       "SYSTEM",
       {"System", "Monitor", "Utility", "Core", "ConsoleOnly", "FileManager", "FileTools",
        "FileBrowser", "Archiving", "Compression", "DiscBurning", "Accessibility", "Security",
        "Emulator", "Terminal"}},
  };
  return specs;
}

int category_order(const std::string& key)
{
  const auto& specs = category_specs();
  for (size_t i = 0; i < specs.size(); ++i) {
    if (key == specs[i].key) {
      return static_cast<int>(i);
    }
  }
  return 999;
}

std::string exec_name(const DesktopApp& app)
{
  if (app.exec_argv.empty()) {
    return {};
  }
  const std::string& argv0 = app.exec_argv.front();
  const size_t slash = argv0.rfind('/');
  return slash == std::string::npos ? argv0 : argv0.substr(slash + 1);
}

std::string haystack(const DesktopApp& app)
{
  std::string joined = app.name + " " + app.comment + " " + exec_name(app) + " " + app.icon + " ";
  for (size_t i = 0; i < app.categories.size(); ++i) {
    if (i) {
      joined.push_back(' ');
    }
    joined += app.categories[i];
  }
  return lowercase_utf8(joined);
}

bool is_terminal_name(const std::string& name)
{
  static const std::unordered_set<std::string> names = {
      "alacritty", "kitty", "foot", "wezterm", "xterm", "uxterm", "terminology",
      "gnome-terminal", "konsole", "xfce4-terminal", "tilix", "st", "urxvt", "rxvt",
  };
  return names.count(name) != 0;
}

bool has_any(const std::string& hay, std::initializer_list<const char*> words)
{
  for (const char* word : words) {
    if (hay.find(word) != std::string::npos) {
      return true;
    }
  }
  return false;
}

std::vector<DesktopApp> sorted_apps(std::vector<DesktopApp> apps)
{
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

}

std::string mono_icon(const std::string& name)
{
  static const std::unordered_set<std::string> mono = {
      "CONSOLE", "FILE_SCRIPT", "INTERNET", "IMAGE", "FILE_TEXT",
      "PLAY", "PREFERENCES", "SYSTEM", "SOUND", "FILE", "MENU_PANEL", "INFO",
      "LOOP_BACK", "PLUS",
  };
  return mono.count(name) ? name : "FILE";
}

bool is_mono_icon(const std::string& name)
{
  static const std::unordered_set<std::string> mono = {
      "CONSOLE", "FILE_SCRIPT", "INTERNET", "IMAGE", "FILE_TEXT",
      "PLAY", "PREFERENCES", "SYSTEM", "SOUND", "FILE", "MENU_PANEL", "INFO",
      "LOOP_BACK", "PLUS",
  };
  return mono.count(name) != 0;
}

std::string category_key_for(const DesktopApp& app)
{
  const std::unordered_set<std::string> cats(app.categories.begin(), app.categories.end());
  for (const CategorySpec& spec : category_specs()) {
    for (const char* wanted : spec.wanted) {
      if (cats.count(wanted)) {
        return spec.key;
      }
    }
  }

  const std::string hay = haystack(app);
  const std::string exec = exec_name(app);
  if (is_terminal_name(exec) || has_any(hay, {"terminal", "консоль", "терминал"})) {
    return "terminals";
  }
  if (has_any(hay, {"browser", "firefox", "chromium", "chrome", "internet", "mail"})) {
    return "internet";
  }
  if (has_any(hay, {"vim", "emacs", "nano", "editor", "code", "ide"})) {
    return "development";
  }
  if (has_any(hay, {"gimp", "inkscape", "blender", "photo", "image"})) {
    return "graphics";
  }
  if (has_any(hay, {"vlc", "mpv", "player", "music", "video", "sound"})) {
    return "media";
  }
  if (has_any(hay, {"libreoffice", "office", "writer", "calc", "document"})) {
    return "office";
  }
  if (has_any(hay, {"settings", "preferences", "config", "control panel"})) {
    return "settings";
  }
  if (has_any(hay, {"game", "steam"})) {
    return "games";
  }
  return cats.empty() ? "other" : "system";
}

std::string app_icon_for(const DesktopApp& app, const std::string& category_key)
{
  const std::string key = category_key.empty() ? category_key_for(app) : category_key;
  const std::unordered_set<std::string> cats(app.categories.begin(), app.categories.end());
  const std::string hay = haystack(app);
  const std::string exec = exec_name(app);

  if (key == "terminals" || cats.count("TerminalEmulator") || is_terminal_name(exec)) {
    return "CONSOLE";
  }
  if (cats.count("TextEditor") || has_any(hay, {"vim", "neovim", "nano", "emacs", "text editor"})) {
    return "FILE_TEXT";
  }
  if (cats.count("Audio") || cats.count("Mixer") ||
      has_any(hay, {"volume", "pavucontrol", "mixer", "звук", "громкость"})) {
    return "SOUND";
  }
  if (has_any(hay, {"htop", "btop", "system monitor", "process"})) {
    return "SYSTEM";
  }

  static const std::unordered_map<std::string, std::string> icons = {
      {"development", "FILE_SCRIPT"}, {"internet", "INTERNET"}, {"graphics", "IMAGE"},
      {"office", "FILE_TEXT"},        {"media", "PLAY"},        {"games", "PLAY"},
      {"settings", "PREFERENCES"},    {"system", "SYSTEM"},     {"terminals", "CONSOLE"},
      {"other", "FILE"},
  };
  const auto it = icons.find(key);
  return mono_icon(it == icons.end() ? "FILE" : it->second);
}

std::vector<Category> build_categories(const std::vector<DesktopApp>& apps)
{
  std::map<std::string, std::vector<DesktopApp>> buckets;
  for (const DesktopApp& app : apps) {
    buckets[category_key_for(app)].push_back(app);
  }

  std::vector<Category> categories;
  for (const CategorySpec& spec : category_specs()) {
    const auto it = buckets.find(spec.key);
    if (it != buckets.end() && !it->second.empty()) {
      Category category;
      category.key = spec.key;
      category.label = spec.label;
      category.icon = spec.icon;
      category.apps = sorted_apps(it->second);
      categories.push_back(std::move(category));
      buckets.erase(it);
    }
  }
  const auto other = buckets.find("other");
  if (other != buckets.end() && !other->second.empty()) {
    Category category;
    category.key = "other";
    category.label = "Other";
    category.icon = "FILE";
    category.apps = sorted_apps(other->second);
    categories.push_back(std::move(category));
    buckets.erase(other);
  }
  for (auto& entry : buckets) {
    if (entry.second.empty()) {
      continue;
    }
    Category category;
    category.key = entry.first;
    category.label = entry.first;
    if (!category.label.empty()) {
      category.label[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(category.label[0])));
    }
    category.icon = "FILE";
    category.apps = sorted_apps(entry.second);
    categories.push_back(std::move(category));
  }
  return categories;
}

std::vector<Category> select_root_categories(const std::vector<Category>& categories)
{
  if (categories.size() <= 7) {
    return categories;
  }
  std::vector<size_t> ranked(categories.size());
  for (size_t i = 0; i < ranked.size(); ++i) {
    ranked[i] = i;
  }
  std::sort(ranked.begin(), ranked.end(), [&](size_t a, size_t b) {
    if (categories[a].apps.size() != categories[b].apps.size()) {
      return categories[a].apps.size() > categories[b].apps.size();
    }
    return category_order(categories[a].key) < category_order(categories[b].key);
  });
  std::set<size_t> kept_ids;
  for (size_t i = 0; i < 6 && i < ranked.size(); ++i) {
    kept_ids.insert(ranked[i]);
  }
  std::vector<Category> kept;
  std::vector<DesktopApp> merged;
  for (size_t i = 0; i < categories.size(); ++i) {
    if (kept_ids.count(i)) {
      kept.push_back(categories[i]);
    }
    else {
      merged.insert(merged.end(), categories[i].apps.begin(), categories[i].apps.end());
    }
  }
  Category other;
  other.key = "merged-other";
  other.label = "Other";
  other.icon = "FILE";
  other.apps = sorted_apps(std::move(merged));
  kept.push_back(std::move(other));
  return kept;
}

}

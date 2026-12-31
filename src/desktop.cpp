#include "desktop.hpp"
#include "desktop_internal.hpp"

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <map>
#include <optional>
#include <system_error>
#include <unordered_set>
#include <utility>
#include <vector>

namespace bui_pie {
namespace detail {

std::string trim(const std::string& value)
{
  size_t begin = 0;
  while (begin < value.size() && std::isspace(static_cast<unsigned char>(value[begin]))) {
    ++begin;
  }
  size_t end = value.size();
  while (end > begin && std::isspace(static_cast<unsigned char>(value[end - 1]))) {
    --end;
  }
  return value.substr(begin, end - begin);
}

}

namespace {

namespace fs = std::filesystem;

using detail::trim;

bool parse_bool(const std::optional<std::string>& raw)
{
  if (!raw) {
    return false;
  }
  std::string value = lowercase_utf8(trim(*raw));
  return value == "true" || value == "1" || value == "yes";
}

std::string unescape_string(const std::string& raw)
{
  std::string out;
  out.reserve(raw.size());
  const size_t n = raw.size();
  for (size_t i = 0; i < n;) {
    const char c = raw[i];
    if (c == '\\' && i + 1 < n) {
      const char next = raw[i + 1];
      switch (next) {
        case 's': out.push_back(' '); break;
        case 'n': out.push_back('\n'); break;
        case 't': out.push_back('\t'); break;
        case 'r': out.push_back('\r'); break;
        case '\\': out.push_back('\\'); break;
        default:

          out.push_back('\\');
          out.push_back(next);
          break;
      }
      i += 2;
    }
    else {
      out.push_back(c);
      ++i;
    }
  }
  return out;
}

std::vector<std::string> split_list(const std::string& raw)
{
  std::vector<std::string> items;
  if (raw.empty()) {
    return items;
  }
  std::string cur;
  const size_t n = raw.size();
  for (size_t i = 0; i < n;) {
    const char c = raw[i];
    if (c == '\\' && i + 1 < n) {
      const char next = raw[i + 1];
      if (next == ';') {
        cur.push_back(';');
      }
      else {
        switch (next) {
          case 's': cur.push_back(' '); break;
          case 'n': cur.push_back('\n'); break;
          case 't': cur.push_back('\t'); break;
          case 'r': cur.push_back('\r'); break;
          case '\\': cur.push_back('\\'); break;
          default: cur.push_back(next); break;
        }
      }
      i += 2;
    }
    else if (c == ';') {
      std::string value = trim(cur);
      if (!value.empty()) {
        items.push_back(std::move(value));
      }
      cur.clear();
      ++i;
    }
    else {
      cur.push_back(c);
      ++i;
    }
  }
  std::string value = trim(cur);
  if (!value.empty()) {
    items.push_back(std::move(value));
  }
  return items;
}

std::vector<std::string> tokenize_exec(const std::string& value)
{
  std::vector<std::string> tokens;
  std::string cur;
  bool has_token = false;
  bool quoted = false;
  const size_t n = value.size();
  for (size_t i = 0; i < n;) {
    const char c = value[i];
    if (c == '\\' && i + 1 < n) {
      cur.push_back(value[i + 1]);
      has_token = true;
      i += 2;
      continue;
    }
    if (c == '"') {
      quoted = !quoted;
      has_token = true;
      ++i;
      continue;
    }
    if (!quoted && std::isspace(static_cast<unsigned char>(c))) {
      if (has_token) {
        tokens.push_back(std::move(cur));
        cur.clear();
        has_token = false;
      }
      ++i;
      continue;
    }
    cur.push_back(c);
    has_token = true;
    ++i;
  }
  if (quoted) {
    throw ExecParseError("unterminated double quote in Exec");
  }
  if (has_token) {
    tokens.push_back(std::move(cur));
  }
  return tokens;
}

std::vector<std::string> expand_field_codes(
    const std::vector<std::string>& tokens,
    const std::string& name,
    const std::string& icon,
    const std::string& desktop_path)
{
  std::vector<std::string> result;
  for (const std::string& token : tokens) {
    if (token == "%i") {
      if (!icon.empty()) {
        result.push_back("--icon");
        result.push_back(icon);
      }
      continue;
    }
    std::string chars;
    bool has_literal = false;
    const size_t n = token.size();
    for (size_t i = 0; i < n;) {
      const char c = token[i];
      if (c != '%') {
        chars.push_back(c);
        has_literal = true;
        ++i;
        continue;
      }
      ++i;
      if (i >= n) {
        break;
      }
      const char code = token[i++];
      switch (code) {
        case '%':
          chars.push_back('%');
          has_literal = true;
          break;
        case 'f':
        case 'F':
        case 'u':
        case 'U':
          break;
        case 'c':
          chars += name;
          has_literal = true;
          break;
        case 'k':
          chars += desktop_path;
          has_literal = true;
          break;
        case 'd':
        case 'D':
        case 'n':
        case 'N':
        case 'v':
        case 'm':
        case 'i':
          break;
        default:
          break;
      }
    }
    if (has_literal || !chars.empty()) {
      result.push_back(std::move(chars));
    }
  }
  return result;
}

std::map<std::string, std::string> read_entry_group(const std::string& path)
{
  std::map<std::string, std::string> values;
  std::ifstream in(path, std::ios::binary);
  if (!in) {
    return values;
  }
  std::string group;
  std::string raw;
  while (std::getline(in, raw)) {
    while (!raw.empty() && (raw.back() == '\r' || raw.back() == '\n')) {
      raw.pop_back();
    }
    const std::string stripped = trim(raw);
    if (stripped.empty() || stripped.front() == '#') {
      continue;
    }
    if (stripped.front() == '[' && stripped.back() == ']') {
      group = stripped.substr(1, stripped.size() - 2);
      continue;
    }
    if (group != "Desktop Entry") {
      continue;
    }
    const size_t eq = raw.find('=');
    if (eq == std::string::npos) {
      continue;
    }
    const std::string key = trim(raw.substr(0, eq));
    const std::string value = trim(raw.substr(eq + 1));
    if (!key.empty() && values.find(key) == values.end()) {
      values.emplace(key, value);
    }
  }
  return values;
}

std::vector<std::string> locale_candidates(const std::optional<std::string>& locale)
{
  std::vector<std::string> out;
  if (!locale || locale->empty()) {
    return out;
  }
  std::string base = locale->substr(0, locale->find('.'));
  if (base.empty() || base == "C" || base == "POSIX") {
    return out;
  }
  std::string modifier;
  const size_t at = base.find('@');
  if (at != std::string::npos) {
    modifier = base.substr(at);
    base.resize(at);
  }
  std::string lang = base;
  const size_t sep = lang.find_first_of("_@");
  if (sep != std::string::npos) {
    lang.resize(sep);
  }
  std::vector<std::string> candidates;
  if (base.find('_') != std::string::npos) {
    candidates.push_back(modifier.empty() ? base : base + modifier);
    candidates.push_back(base);
  }
  if (!modifier.empty()) {
    candidates.push_back(lang + modifier);
  }
  candidates.push_back(lang);
  for (const std::string& c : candidates) {
    if (!c.empty() && std::find(out.begin(), out.end(), c) == out.end()) {
      out.push_back(c);
    }
  }
  return out;
}

std::string localized(
    const std::map<std::string, std::string>& values,
    const std::string& key,
    const std::vector<std::string>& locales)
{
  for (const std::string& loc : locales) {
    const auto it = values.find(key + "[" + loc + "]");
    if (it != values.end() && !it->second.empty()) {
      return unescape_string(it->second);
    }
  }
  const auto it = values.find(key);
  return unescape_string(it == values.end() ? std::string() : it->second);
}

const std::string* find_value(const std::map<std::string, std::string>& values, const char* key)
{
  const auto it = values.find(key);
  return it == values.end() ? nullptr : &it->second;
}

std::string absolute_path(const std::string& path)
{
  std::error_code ec;
  fs::path abs = fs::absolute(fs::path(path), ec);
  if (ec) {
    return path;
  }
  return abs.lexically_normal().string();
}

}

std::vector<std::string> split_exec(const std::string& raw)
{
  return tokenize_exec(unescape_string(raw));
}

std::optional<DesktopEntry> read_desktop_entry(
    const std::string& path,
    const std::optional<std::string>& desktop_id,
    const std::optional<std::string>& locale)
{
  const std::map<std::string, std::string> values = read_entry_group(path);
  if (values.empty()) {
    return std::nullopt;
  }
  if (!find_value(values, "Name") || !find_value(values, "Exec")) {
    return std::nullopt;
  }
  const std::vector<std::string> locales = locale_candidates(locale);
  const std::string name = trim(localized(values, "Name", locales));
  if (name.empty()) {
    return std::nullopt;
  }
  const std::string comment = trim(localized(values, "Comment", locales));
  const std::string* raw_icon = find_value(values, "Icon");
  const std::string icon = trim(unescape_string(raw_icon ? *raw_icon : ""));
  const std::string abs = absolute_path(path);
  std::vector<std::string> argv;
  try {
    argv = expand_field_codes(split_exec(*find_value(values, "Exec")), name, icon, abs);
  }
  catch (const ExecParseError&) {
    return std::nullopt;
  }
  if (argv.empty()) {
    return std::nullopt;
  }

  DesktopEntry entry;
  if (desktop_id && !desktop_id->empty()) {
    entry.desktop_id = *desktop_id;
  }
  else {
    entry.desktop_id = fs::path(path).filename().string();
  }
  entry.path = abs;
  if (const std::string* v = find_value(values, "Type")) {
    entry.type = trim(unescape_string(*v));
  }
  entry.name = name;
  entry.comment = comment;
  entry.exec_argv = std::move(argv);
  entry.icon = icon;
  if (const std::string* v = find_value(values, "Categories")) {
    entry.categories = split_list(*v);
  }
  entry.terminal = parse_bool(find_value(values, "Terminal") ? std::optional<std::string>(*find_value(values, "Terminal")) : std::nullopt);
  entry.no_display = parse_bool(find_value(values, "NoDisplay") ? std::optional<std::string>(*find_value(values, "NoDisplay")) : std::nullopt);
  entry.hidden = parse_bool(find_value(values, "Hidden") ? std::optional<std::string>(*find_value(values, "Hidden")) : std::nullopt);
  if (const std::string* v = find_value(values, "OnlyShowIn")) {
    entry.only_show_in = split_list(*v);
  }
  if (const std::string* v = find_value(values, "NotShowIn")) {
    entry.not_show_in = split_list(*v);
  }
  if (const std::string* v = find_value(values, "TryExec")) {
    entry.try_exec = trim(unescape_string(*v));
  }
  if (const std::string* v = find_value(values, "Path")) {
    entry.cwd = trim(unescape_string(*v));
  }
  return entry;
}

}

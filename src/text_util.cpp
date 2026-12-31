#include "text_util.hpp"

#include <cctype>
#include <cstdint>

namespace bui_pie {

size_t next_codepoint(const std::string& text, size_t index)
{
  if (index >= text.size()) {
    return text.size();
  }
  const unsigned char c = static_cast<unsigned char>(text[index]);
  size_t len = 1;
  if ((c & 0xE0) == 0xC0) {
    len = 2;
  }
  else if ((c & 0xF0) == 0xE0) {
    len = 3;
  }
  else if ((c & 0xF8) == 0xF0) {
    len = 4;
  }
  if (index + len > text.size()) {
    len = 1;
  }
  return index + len;
}

size_t prev_codepoint(const std::string& text, size_t index)
{
  if (index == 0) {
    return 0;
  }
  size_t pos = index - 1;
  while (pos > 0 && (static_cast<unsigned char>(text[pos]) & 0xC0) == 0x80) {
    --pos;
  }
  return pos;
}

std::string strip_controls(const std::string& text)
{
  std::string out;
  out.reserve(text.size());
  for (unsigned char c : text) {
    if (c < 0x20 || c == 0x7f) {
      continue;
    }
    out.push_back(static_cast<char>(c));
  }
  return out;
}

std::string truncate_utf8(const std::string& text, size_t max_codepoints)
{
  size_t count = 0;
  size_t pos = 0;
  while (pos < text.size()) {
    if (count == max_codepoints) {
      return text.substr(0, pos) + "...";
    }
    pos = next_codepoint(text, pos);
    ++count;
  }
  return text;
}

std::string lowercase_utf8(const std::string& text)
{
  std::string out;
  out.reserve(text.size());
  const size_t n = text.size();
  for (size_t i = 0; i < n;) {
    const unsigned char c = static_cast<unsigned char>(text[i]);
    if (c < 0x80) {
      out.push_back(static_cast<char>(std::tolower(c)));
      ++i;
      continue;
    }
    uint32_t cp = 0;
    size_t len = 1;
    if ((c & 0xE0) == 0xC0 && i + 1 < n) {
      cp = ((c & 0x1F) << 6) | (static_cast<unsigned char>(text[i + 1]) & 0x3F);
      len = 2;
    }
    else if ((c & 0xF0) == 0xE0 && i + 2 < n) {
      cp = ((c & 0x0F) << 12) | ((static_cast<unsigned char>(text[i + 1]) & 0x3F) << 6) |
           (static_cast<unsigned char>(text[i + 2]) & 0x3F);
      len = 3;
    }
    else if ((c & 0xF8) == 0xF0 && i + 3 < n) {
      cp = ((c & 0x07) << 18) | ((static_cast<unsigned char>(text[i + 1]) & 0x3F) << 12) |
           ((static_cast<unsigned char>(text[i + 2]) & 0x3F) << 6) |
           (static_cast<unsigned char>(text[i + 3]) & 0x3F);
      len = 4;
    }
    else {
      out.push_back(text[i++]);
      continue;
    }
    if ((cp >= 'A' && cp <= 'Z') || (cp >= 0x0410 && cp <= 0x042F) ||
        (cp >= 0x0391 && cp <= 0x03A1) || (cp >= 0x03A3 && cp <= 0x03AB) ||
        (cp >= 0x00C0 && cp <= 0x00DE && cp != 0x00D7)) {
      cp += 32;
    }
    else if (cp == 0x0401) {
      cp = 0x0451;
    }
    if (cp < 0x80) {
      out.push_back(static_cast<char>(cp));
    }
    else if (cp < 0x800) {
      out.push_back(static_cast<char>(0xC0 | (cp >> 6)));
      out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
    }
    else if (cp < 0x10000) {
      out.push_back(static_cast<char>(0xE0 | (cp >> 12)));
      out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
      out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
    }
    else {
      out.push_back(static_cast<char>(0xF0 | (cp >> 18)));
      out.push_back(static_cast<char>(0x80 | ((cp >> 12) & 0x3F)));
      out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
      out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
    }
    i += len;
  }
  return out;
}

bool is_printable_text(const std::string& text)
{
  for (unsigned char c : text) {
    if (c < 0x20 || c == 0x7f) {
      return false;
    }
  }
  return !text.empty();
}

}

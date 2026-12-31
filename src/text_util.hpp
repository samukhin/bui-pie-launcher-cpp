#pragma once

#include <cstddef>
#include <string>

namespace bui_pie {

size_t next_codepoint(const std::string& text, size_t index);
size_t prev_codepoint(const std::string& text, size_t index);
std::string strip_controls(const std::string& text);
std::string truncate_utf8(const std::string& text, size_t max_codepoints);
std::string lowercase_utf8(const std::string& text);
bool is_printable_text(const std::string& text);

}

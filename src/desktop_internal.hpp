#pragma once

#include <optional>
#include <string>

#include "desktop.hpp"

namespace bui_pie::detail {

std::string trim(const std::string& value);
std::optional<std::string> find_executable(const std::string& program, const EnvMap& env);

}

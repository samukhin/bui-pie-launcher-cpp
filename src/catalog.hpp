#pragma once

#include <string>
#include <vector>

#include "desktop.hpp"

namespace bui_pie {

struct Category {
  std::string key;
  std::string label;
  std::string icon;
  std::vector<DesktopApp> apps;
};


std::string mono_icon(const std::string& name);
bool is_mono_icon(const std::string& name);

std::string category_key_for(const DesktopApp& app);
std::string app_icon_for(const DesktopApp& app, const std::string& category_key = {});
std::vector<Category> build_categories(const std::vector<DesktopApp>& apps);
std::vector<Category> select_root_categories(const std::vector<Category>& categories);

}

#pragma once

#include <cstdint>

namespace bui_pie {

std::uint32_t wayland_clamp_global_version(const char* interface, std::uint32_t version);
void wayland_set_window_input_region(void* surface, int x, int y, int w, int h);

}

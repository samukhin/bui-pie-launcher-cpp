#include "wayland_compat.hpp"

#include "wayland_dynload_client.h"

#include <algorithm>
#include <cstdint>
#include <cstring>

extern "C" {
extern const struct wl_interface wl_compositor_interface;
extern const struct wl_interface wl_region_interface;
}

namespace bui_pie {

void* g_compositor = nullptr;

std::uint32_t wayland_clamp_global_version(const char* interface, std::uint32_t version)
{
  if (interface && std::strcmp(interface, "wl_compositor") == 0 && version >= 6) {
    return 5;
  }
  return version;
}

void wayland_set_window_input_region(void* surface, int x, int y, int w, int h)
{
  auto marshal = wayland_dynload_client.wl_proxy_marshal_flags;
  auto get_version = wayland_dynload_client.wl_proxy_get_version;
  if (!surface || !g_compositor || !marshal || !get_version) {
    return;
  }
  auto* surf = reinterpret_cast<struct wl_proxy*>(surface);
  auto* compositor = reinterpret_cast<struct wl_proxy*>(g_compositor);
  struct wl_proxy* region =
      marshal(compositor, 1, &wl_region_interface, get_version(compositor), 0, nullptr);
  if (!region) {
    return;
  }
  if (w > 0 && h > 0) {
    marshal(region, 1, nullptr, get_version(region), 0, static_cast<std::int32_t>(x),
            static_cast<std::int32_t>(y), static_cast<std::int32_t>(w),
            static_cast<std::int32_t>(h));
  }
  marshal(surf, 5, nullptr, get_version(surf), 0, region);
  marshal(region, 0, nullptr, get_version(region), 1);
}

}

namespace {

using ProxyAddListener = int (*)(struct wl_proxy*, void (**)(void), void*);
using RegistryGlobal = void (*)(void*, void*, std::uint32_t, const char*, std::uint32_t);
using RegistryGlobalRemove = void (*)(void*, void*, std::uint32_t);

ProxyAddListener g_add_listener = nullptr;
RegistryGlobal g_registry_global = nullptr;
RegistryGlobalRemove g_registry_global_remove = nullptr;
bool g_installed = false;
bool g_wrap_registry = false;

void registry_global(void* data,
                     void* registry,
                     std::uint32_t name,
                     const char* interface,
                     std::uint32_t version)
{
  auto marshal = wayland_dynload_client.wl_proxy_marshal_flags;
  if (interface && std::strcmp(interface, "wl_compositor") == 0 &&
      !bui_pie::g_compositor && marshal)
  {
    const std::uint32_t bind_version = std::min<std::uint32_t>(version, 5);
    bui_pie::g_compositor = marshal(
        reinterpret_cast<struct wl_proxy*>(registry), 0, &wl_compositor_interface,
        bind_version, 0, name, "wl_compositor", bind_version, nullptr);
  }
  version = bui_pie::wayland_clamp_global_version(interface, version);
  if (g_registry_global) {
    g_registry_global(data, registry, name, interface, version);
  }
}

void registry_global_remove(void* data, void* registry, std::uint32_t name)
{
  if (g_registry_global_remove) {
    g_registry_global_remove(data, registry, name);
  }
}

int clamped_add_listener(struct wl_proxy* proxy, void (**implementation)(void), void* data)
{
  if (!g_add_listener) {
    return -1;
  }
  if (g_wrap_registry && implementation) {
    g_wrap_registry = false;
    g_registry_global = reinterpret_cast<RegistryGlobal>(implementation[0]);
    g_registry_global_remove = reinterpret_cast<RegistryGlobalRemove>(implementation[1]);
    static void (*const registry_listener[2])(void) = {
        reinterpret_cast<void (*)(void)>(&registry_global),
        reinterpret_cast<void (*)(void)>(&registry_global_remove),
    };
    return g_add_listener(
        proxy, const_cast<void (**)(void)>(registry_listener), data);
  }
  return g_add_listener(proxy, implementation, data);
}

}

extern "C" bool __real_wayland_dynload_client_init(bool verbose);

extern "C" bool __wrap_wayland_dynload_client_init(bool verbose)
{
  if (!__real_wayland_dynload_client_init(verbose)) {
    return false;
  }
  if (!g_installed) {
    g_add_listener = wayland_dynload_client.wl_proxy_add_listener;
    g_wrap_registry = true;
    g_installed = true;
    wayland_dynload_client.wl_proxy_add_listener = &clamped_add_listener;
  }
  return true;
}

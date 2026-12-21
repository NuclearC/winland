#include "app/wayland_binder.h"

#include <SDL3/SDL.h>
#include <wayland-client.h>

#include <algorithm>
#include <string_view>

namespace NC::Winland::App {

namespace {

// What to look for among the globals, and what came of it.
struct Search {
  const wl_interface &interface;
  std::uint32_t version;
  wl_proxy *found = nullptr;
};

void OnGlobal(void *data, wl_registry *registry, std::uint32_t name,
              const char *interface, std::uint32_t version) {
  auto &search = *static_cast<Search *>(data);
  if (!search.found && std::string_view(interface) == search.interface.name) {
    search.found = static_cast<wl_proxy *>(wl_registry_bind(
        registry, name, &search.interface, std::min(version, search.version)));
  }
}

void OnGlobalRemove(void * /*data*/, wl_registry * /*registry*/,
                    std::uint32_t /*name*/) {}

constexpr wl_registry_listener kRegistryListener = {
    .global = &OnGlobal,
    .global_remove = &OnGlobalRemove,
};

} // namespace

WaylandBinder::WaylandBinder() {
  display_ = static_cast<wl_display *>(SDL_GetPointerProperty(
      SDL_GetGlobalProperties(),
      SDL_PROP_GLOBAL_VIDEO_WAYLAND_WL_DISPLAY_POINTER, nullptr));
  if (display_) {
    queue_ = wl_display_create_queue(display_);
  }
}

WaylandBinder::~WaylandBinder() {
  if (queue_) {
    wl_event_queue_destroy(queue_);
  }
}

wl_proxy *WaylandBinder::Bind(const wl_interface &interface,
                              std::uint32_t version) {
  if (!queue_) {
    return nullptr;
  }
  // What is made from the wrapper is on our queue.
  auto *wrapper = static_cast<wl_display *>(wl_proxy_create_wrapper(display_));
  if (!wrapper) {
    return nullptr;
  }
  wl_proxy_set_queue(reinterpret_cast<wl_proxy *>(wrapper), queue_);
  wl_registry *registry = wl_display_get_registry(wrapper);
  wl_proxy_wrapper_destroy(wrapper);
  if (!registry) {
    return nullptr;
  }

  Search search{.interface = interface, .version = version};
  wl_registry_add_listener(registry, &kRegistryListener, &search);
  Roundtrip(); // the globals
  wl_registry_destroy(registry);
  return search.found;
}

void WaylandBinder::Roundtrip() {
  if (queue_) {
    wl_display_roundtrip_queue(display_, queue_);
  }
}

void WaylandBinder::Release(wl_proxy *proxy) {
  wl_display_dispatch_queue_pending(display_, queue_);
  wl_proxy_set_queue(proxy, nullptr);
}

} // namespace NC::Winland::App

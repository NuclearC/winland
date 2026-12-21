#define _POSIX_C_SOURCE 200809L

/* The winland_shell_v1 global: clients tell us about their menus, and may end
 * the session. */

#include "wlrinternal.h"

#include "winland-shell-v1-server-protocol.h"

#include <stdlib.h>
#include <string.h>
#include <wlr/types/wlr_compositor.h>
#include <wlr/util/log.h>

#define SHELL_VERSION 1
#define MAX_MENU_ITEMS 64

typedef struct {
  bool menu_bar;
  size_t item_count;
  WlrMenuItem items[MAX_MENU_ITEMS]; /* we own the labels */
} MenuState;

/* A winland_window_v1. */
typedef struct {
  struct wl_list link; /* WlrServer.shell_windows */
  WlrServer *server;
  struct wl_resource *resource;
  struct wlr_surface *surface; /* NULL once destroyed */
  struct wl_listener surface_destroy;
  MenuState current;
  MenuState pending; /* since the last apply */
} ShellWindow;

static ShellWindow *find_window(WlrServer *s,
                                const struct wlr_surface *surface) {
  ShellWindow *w;
  wl_list_for_each(w, &s->shell_windows, link) {
    if (w->surface == surface)
      return w;
  }
  return NULL;
}

static void clear_state(MenuState *state) {
  for (size_t i = 0; i < state->item_count; i++)
    free((char *)state->items[i].label);
  *state = (MenuState){0};
}

/* ---------------------------------------------------------------- window */

static void window_handle_destroy(struct wl_client *client,
                                  struct wl_resource *resource) {
  wl_resource_destroy(resource);
}

static void window_handle_set_menu_bar(struct wl_client *client,
                                       struct wl_resource *resource) {
  ShellWindow *w = wl_resource_get_user_data(resource);
  w->pending.menu_bar = true;
}

/* Takes the label. */
static void add_item(ShellWindow *w, WlrMenuItem item) {
  if (w->pending.item_count == MAX_MENU_ITEMS) {
    free((char *)item.label);
    wl_resource_post_error(w->resource, WINLAND_WINDOW_V1_ERROR_TOO_MANY_ITEMS,
                           "more than %d menu items", MAX_MENU_ITEMS);
    return;
  }
  w->pending.items[w->pending.item_count++] = item;
}

static void window_handle_add_menu_item(struct wl_client *client,
                                        struct wl_resource *resource,
                                        uint32_t id, const char *label,
                                        uint32_t enabled) {
  char *copy = strdup(label);
  if (!copy) {
    wl_client_post_no_memory(client);
    return;
  }
  add_item(wl_resource_get_user_data(resource),
           (WlrMenuItem){.id = id, .label = copy, .enabled = enabled != 0});
}

static void window_handle_add_menu_separator(struct wl_client *client,
                                             struct wl_resource *resource) {
  add_item(wl_resource_get_user_data(resource), (WlrMenuItem){.label = NULL});
}

static void window_handle_apply(struct wl_client *client,
                                struct wl_resource *resource) {
  ShellWindow *w = wl_resource_get_user_data(resource);
  clear_state(&w->current);
  w->current = w->pending; /* along with the labels */
  w->pending = (MenuState){0};
  if (w->surface)
    toplevel_menus_changed(w->server, w->surface);
}

static const struct winland_window_v1_interface window_implementation = {
    .destroy = window_handle_destroy,
    .set_menu_bar = window_handle_set_menu_bar,
    .add_menu_item = window_handle_add_menu_item,
    .add_menu_separator = window_handle_add_menu_separator,
    .apply = window_handle_apply,
};

static void window_surface_destroy(struct wl_listener *listener, void *data) {
  ShellWindow *w = wl_container_of(listener, w, surface_destroy);
  wl_list_remove(&w->surface_destroy.link);
  w->surface = NULL;
}

static void window_resource_destroy(struct wl_resource *resource) {
  ShellWindow *w = wl_resource_get_user_data(resource);
  wl_list_remove(&w->link);
  if (w->surface) {
    wl_list_remove(&w->surface_destroy.link);
    toplevel_menus_changed(w->server, w->surface); /* it has none now */
  }
  clear_state(&w->current);
  clear_state(&w->pending);
  free(w);
}

/* ---------------------------------------------------------------- global */

static void shell_handle_destroy(struct wl_client *client,
                                 struct wl_resource *resource) {
  wl_resource_destroy(resource);
}

static void shell_handle_get_window(struct wl_client *client,
                                    struct wl_resource *resource, uint32_t id,
                                    struct wl_resource *surface_resource) {
  WlrServer *s = wl_resource_get_user_data(resource);
  struct wlr_surface *surface = wlr_surface_from_resource(surface_resource);
  if (find_window(s, surface)) {
    wl_resource_post_error(resource, WINLAND_SHELL_V1_ERROR_ALREADY_EXISTS,
                           "the surface has a winland_window_v1 already");
    return;
  }

  ShellWindow *w = calloc(1, sizeof(*w));
  if (!w) {
    wl_client_post_no_memory(client);
    return;
  }
  w->server = s;
  w->resource = wl_resource_create(client, &winland_window_v1_interface,
                                   wl_resource_get_version(resource), id);
  if (!w->resource) {
    free(w);
    wl_client_post_no_memory(client);
    return;
  }
  w->surface = surface;
  w->surface_destroy.notify = window_surface_destroy;
  wl_signal_add(&surface->events.destroy, &w->surface_destroy);
  wl_list_insert(&s->shell_windows, &w->link);
  wl_resource_set_implementation(w->resource, &window_implementation, w,
                                 window_resource_destroy);
}

static void shell_handle_log_off(struct wl_client *client,
                                 struct wl_resource *resource) {
  WlrServer *s = wl_resource_get_user_data(resource);
  wlr_log(WLR_INFO, "a client asks to log off");
  if (s->create_info.log_off)
    s->create_info.log_off(s->create_info.user_data);
}

static const struct winland_shell_v1_interface shell_implementation = {
    .destroy = shell_handle_destroy,
    .get_window = shell_handle_get_window,
    .log_off = shell_handle_log_off,
};

static void shell_bind(struct wl_client *client, void *data, uint32_t version,
                       uint32_t id) {
  struct wl_resource *resource = wl_resource_create(
      client, &winland_shell_v1_interface, (int)version, id);
  if (!resource) {
    wl_client_post_no_memory(client);
    return;
  }
  wl_resource_set_implementation(resource, &shell_implementation, data, NULL);
}

bool winland_shell_setup(WlrServer *s) {
  wl_list_init(&s->shell_windows);
  /* Destroyed with the display. */
  return wl_global_create(s->display, &winland_shell_v1_interface,
                          SHELL_VERSION, s, shell_bind) != NULL;
}

/* ----------------------------------------------------- for wlrshell.c */

bool surface_has_menu_bar(WlrServer *s, const struct wlr_surface *surface) {
  const ShellWindow *w = find_window(s, surface);
  return w && w->current.menu_bar;
}

size_t surface_get_menu_items(WlrServer *s, const struct wlr_surface *surface,
                              const WlrMenuItem **items) {
  const ShellWindow *w = find_window(s, surface);
  *items = w ? w->current.items : NULL;
  return w ? w->current.item_count : 0;
}

void surface_send_menu_item(WlrServer *s, const struct wlr_surface *surface,
                            uint32_t id) {
  const ShellWindow *w = find_window(s, surface);
  if (w)
    winland_window_v1_send_menu_item(w->resource, id);
}

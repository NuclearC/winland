#define _POSIX_C_SOURCE 200809L

/* What clients' windows have in common, whether they come from xdg-shell
 * (wlrshell.c) or X11 (wlrxwayland.c). The rest is in their WlrToplevelImpl. */

#include "wlrinternal.h"

#include <stdlib.h>
#include <wlr/types/wlr_compositor.h>
#include <wlr/types/wlr_keyboard.h>
#include <wlr/types/wlr_scene.h>
#include <wlr/types/wlr_seat.h>

#define MAX_ICON_SIZE 1024 /* bigger ones are ignored */

/* ------------------------------------------------------------- lifecycle */

static void toplevel_tree_destroy(struct wl_listener *listener, void *data) {
  WlrToplevel *t = wl_container_of(listener, t, tree_destroy);
  wl_list_remove(&t->tree_destroy.link);
  t->tree = NULL;
  t->content = NULL;
  if (t->impl->tree_destroyed)
    t->impl->tree_destroyed(t);
}

void toplevel_init(WlrToplevel *t, WlrServer *s, const WlrToplevelImpl *impl,
                   struct wlr_surface *surface, struct wlr_scene_tree *tree,
                   struct wlr_scene_tree *content) {
  *t = (WlrToplevel){
      .server = s,
      .impl = impl,
      .surface = surface,
      .tree = tree,
      .content = content,
  };
  wl_list_insert(&s->toplevels, &t->link);
  tree->node.data = t; /* for WlrWindowSetPosition */
  t->tree_destroy.notify = toplevel_tree_destroy;
  wl_signal_add(&tree->node.events.destroy, &t->tree_destroy);
}

void toplevel_finish(WlrToplevel *t) {
  if (t->tree) {
    wl_list_remove(&t->tree_destroy.link);
    t->tree->node.data = NULL;
  }
  if (t->server->active_toplevel == t)
    t->server->active_toplevel = NULL;
  wl_list_remove(&t->link);
  free((void *)t->icon.pixels);
}

/* ----------------------------------------------------------------- scene */

struct wlr_scene_tree *toplevel_scene_tree(WlrToplevel *t) {
  return t ? t->tree : NULL;
}

/* Crops the client to the area it was given, so it can't draw over the frame
 * around it: when it is slower to shrink than the frame, or draws shadows
 * outside its window geometry. Only the content, as popups may stick out. */
void toplevel_apply_crop(WlrToplevel *t) {
  if (!t->tree)
    return;
  /* In surface coordinates, where the window starts at its geometry. */
  const struct wlr_box geometry = t->impl->get_geometry(t);
  const struct wlr_box clip = {
      .x = geometry.x,
      .y = geometry.y,
      .width = t->crop_width,
      .height = t->crop_height,
  };
  wlr_scene_subsurface_tree_set_clip(&t->content->node, &clip);
}

void toplevel_set_crop(WlrToplevel *t, int width, int height) {
  t->crop_width = width;
  t->crop_height = height;
  toplevel_apply_crop(t);
}

void toplevel_moved(WlrToplevel *t) {
  if (t->impl->moved)
    t->impl->moved(t);
}

/* ------------------------------------------------------------------ icon */

bool icon_suits_better(int width, int height, int best_width) {
  if (width <= 0 || height <= 0 || width > MAX_ICON_SIZE ||
      height > MAX_ICON_SIZE)
    return false;
  /* The smallest that is big enough, or else the biggest. */
  return best_width < WLR_TOPLEVEL_ICON_SIZE
             ? width > best_width
             : width >= WLR_TOPLEVEL_ICON_SIZE && width < best_width;
}

void toplevel_set_icon(WlrToplevel *t, WlrToplevelIcon icon) {
  free((void *)t->icon.pixels);
  t->icon = icon;
  if (t->listener.icon_changed)
    t->listener.icon_changed(t->listener.user_data);
}

/* ----------------------------------------------------------------- input */

void seat_give_keyboard(WlrServer *s, struct wlr_surface *surface) {
  /* With the keys already held down. */
  struct wlr_keyboard *keyboard = wlr_seat_get_keyboard(s->seat);
  if (keyboard)
    wlr_seat_keyboard_notify_enter(s->seat, surface, keyboard->keycodes,
                                   keyboard->num_keycodes,
                                   &keyboard->modifiers);
  else
    wlr_seat_keyboard_notify_enter(s->seat, surface, NULL, 0, NULL);
}

void seat_release_surface(WlrServer *s, struct wlr_surface *surface) {
  if (s->seat->pointer_state.focused_surface == surface)
    WlrSeatClearPointerFocus(s);
  if (s->seat->keyboard_state.focused_surface == surface)
    wlr_seat_keyboard_clear_focus(s->seat);
}

bool seat_pointer_motion_in(WlrServer *s, struct wlr_scene_node *root,
                            uint32_t time_msec, double lx, double ly) {
  double sx, sy;
  struct wlr_scene_node *node = wlr_scene_node_at(root, lx, ly, &sx, &sy);
  struct wlr_scene_surface *scene_surface = NULL;
  if (node && node->type == WLR_SCENE_NODE_BUFFER)
    scene_surface =
        wlr_scene_surface_try_from_buffer(wlr_scene_buffer_from_node(node));
  if (!scene_surface)
    return false;

  /* Enter does nothing if the surface already has the pointer. */
  wlr_seat_pointer_notify_enter(s->seat, scene_surface->surface, sx, sy);
  wlr_seat_pointer_notify_motion(s->seat, time_msec, sx, sy);
  s->pointer_origin_x = lx - sx;
  s->pointer_origin_y = ly - sy;
  return true;
}

bool seat_pointer_motion_grabbed(WlrServer *s, uint32_t time_msec, double lx,
                                 double ly) {
  if (s->seat->pointer_state.button_count == 0 ||
      !s->seat->pointer_state.focused_surface)
    return false;
  wlr_seat_pointer_notify_motion(s->seat, time_msec, lx - s->pointer_origin_x,
                                 ly - s->pointer_origin_y);
  return true;
}

/* ------------------------------------------------------------ public API */

void WlrToplevelSetListener(WlrToplevel *t,
                            const WlrToplevelListener *listener) {
  if (listener)
    t->listener = *listener;
  else
    t->listener = (WlrToplevelListener){0};
}

const char *WlrToplevelGetTitle(const WlrToplevel *t) {
  const char *title = t->impl->get_title(t);
  return title ? title : "";
}

const char *WlrToplevelGetAppId(const WlrToplevel *t) {
  const char *app_id = t->impl->get_app_id(t);
  return app_id ? app_id : "";
}

int WlrToplevelGetIcon(const WlrToplevel *t, WlrToplevelIcon *icon) {
  *icon = t->icon;
  return icon->pixels != NULL;
}

WlrToplevel *WlrToplevelGetParent(const WlrToplevel *t) {
  return t->impl->get_parent(t);
}

int WlrToplevelIsModal(const WlrToplevel *t) { return t->impl->is_modal(t); }

int WlrToplevelIsFixedSize(const WlrToplevel *t) {
  return t->impl->is_fixed_size(t);
}

int WlrToplevelHasMenuBar(const WlrToplevel *t) {
  return surface_has_menu_bar(t->server, t->surface);
}

size_t WlrToplevelGetMenuItems(const WlrToplevel *t,
                               const WlrMenuItem **items) {
  return surface_get_menu_items(t->server, t->surface, items);
}

void WlrToplevelChooseMenuItem(WlrToplevel *t, uint32_t id) {
  surface_send_menu_item(t->server, t->surface, id);
}

void toplevel_menus_changed(WlrServer *s, const struct wlr_surface *surface) {
  WlrToplevel *t;
  wl_list_for_each(t, &s->toplevels, link) {
    if (t->surface != surface)
      continue;
    if (t->listener.menus_changed)
      t->listener.menus_changed(t->listener.user_data);
    return;
  }
}

int WlrToplevelIsMapped(const WlrToplevel *t) { return t->surface->mapped; }

void WlrToplevelGetSize(const WlrToplevel *t, int *width, int *height) {
  const struct wlr_box geometry = t->impl->get_geometry(t);
  *width = geometry.width;
  *height = geometry.height;
}

uint32_t WlrToplevelSetSize(WlrToplevel *t, int width, int height) {
  return t->impl->set_size(t, width, height);
}

uint32_t WlrToplevelGetCommittedSerial(const WlrToplevel *t) {
  return t->impl->get_committed_serial(t);
}

void WlrToplevelSetActivated(WlrToplevel *t, int activated) {
  WlrServer *s = t->server;
  t->impl->set_activated(t, activated != 0);
  if (activated) {
    s->active_toplevel = t;
    seat_give_keyboard(s, t->surface);
    return;
  }
  if (s->active_toplevel == t)
    s->active_toplevel = NULL;
  if (s->seat->keyboard_state.focused_surface == t->surface)
    wlr_seat_keyboard_clear_focus(s->seat);
}

void WlrToplevelSetMaximized(WlrToplevel *t, int maximized) {
  t->impl->set_maximized(t, maximized != 0);
}

void WlrToplevelClose(WlrToplevel *t) { t->impl->close(t); }

int WlrToplevelPointerMotion(WlrToplevel *t, uint32_t time_msec, double lx,
                             double ly) {
  WlrServer *s = t->server;
  /* Implicit grab: while a button is held, the surface that got the press
   * keeps getting the motion, even outside itself. */
  if (seat_pointer_motion_grabbed(s, time_msec, lx, ly))
    return 1;
  if (!t->tree)
    return 0;
  if (seat_pointer_motion_in(s, &t->tree->node, time_msec, lx, ly))
    return 1;
  WlrSeatClearPointerFocus(s);
  return 0;
}

void WlrSeatClearPointerFocus(WlrServer *s) {
  if (!s || !s->seat || !s->seat->pointer_state.focused_surface)
    return;
  wlr_seat_pointer_clear_focus(s->seat);
  shell_reset_cursor_image(s);
}

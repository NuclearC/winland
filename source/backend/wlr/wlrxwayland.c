#define _POSIX_C_SOURCE 200809L

#include "wlrinternal.h"

#include <stdlib.h>
#include <string.h>
#include <wayland-server-core.h>
#include <wlr/types/wlr_compositor.h>
#include <wlr/types/wlr_scene.h>
#include <wlr/types/wlr_seat.h>
#include <wlr/types/wlr_xcursor_manager.h>
#include <wlr/types/wlr_xdg_output_v1.h>
#include <wlr/util/log.h>
#include <wlr/xcursor.h>
#include <wlr/xwayland.h>
#include <wlr/xwayland/shell.h>

/* How an X11 client gets a window on screen:
 *
 *  1. It connects to DISPLAY. The first one to do so makes wlroots start
 *     Xwayland: an X server that is a Wayland client of ours. wlroots is also
 *     that server's window manager (its XWM), and tells us what happens.
 *  2. It creates an X window (new_surface). Many never show.
 *  3. It maps the window: Xwayland makes a wl_surface for it (associate) and
 *     commits its content there (the surface's map).
 *  4. When the window is unmapped or destroyed, the wl_surface goes
 *     (dissociate). Mapping it again makes a new one.
 *
 * So a window is a WlrToplevel from associate to dissociate, like those of
 * xdg-shell: the desktop doesn't know the difference. What is different:
 *
 *  - Windows have a position, which clients rely on to place their menus: they
 *    have to be told where we put them (x11_moved).
 *  - Sizes are orders, not requests: the window gets exactly the size we say.
 *    Keeping to the limits it asked for (WM_NORMAL_HINTS) is up to us.
 *  - Menus, tooltips, ... are "override-redirect" windows: the client places
 *    them itself, anywhere, and no window manager is to touch them. They get
 *    no frame, and show in the overlay layer, above the windows. */

#define X11_MAX_SIZE 32767

typedef struct {
  WlrServer *server;
  struct wlr_xwayland_surface *xs;

  /* Always. */
  struct wl_listener destroy;
  struct wl_listener associate;
  struct wl_listener dissociate;
  struct wl_listener request_configure;
  struct wl_listener set_geometry;
  struct wl_listener set_override_redirect;

  /* While there is a wl_surface. */
  enum { SHOWN_NOT = 0, SHOWN_AS_TOPLEVEL, SHOWN_AS_POPUP } shown;
  struct wl_listener map;
  struct wl_listener unmap;

  /* While shown as a popup, i.e. override-redirect. */
  struct wlr_scene_tree *popup_tree; /* NULL once the scene destroyed it */
  struct wl_listener popup_tree_destroy;

  /* While shown as a toplevel. */
  WlrToplevel toplevel;
  /* What we told the window last. Not xs->x etc.: those go back to older values
   * for a moment, as the X server reports earlier changes. */
  int x, y, width, height;
  bool maximized; /* as the desktop has it */
  /* X11 has no configure serials, so we count the sizes we give. One is
   * answered once the client commits content of that size. */
  uint32_t size_serial, committed_serial;
  struct wl_event_source *settle; /* see x11_set_size; NULL if not pending */
  struct wl_listener commit;
  struct wl_listener request_move;
  struct wl_listener request_resize;
  struct wl_listener request_maximize;
  struct wl_listener request_fullscreen;
  struct wl_listener request_minimize;
  struct wl_listener set_title;
  struct wl_listener set_icon;
} X11Window;

static void listen(struct wl_signal *signal, struct wl_listener *listener,
                   wl_notify_func_t notify) {
  listener->notify = notify;
  wl_signal_add(signal, listener);
}

/* ------------------------------------------------------- WlrToplevelImpl */

static const WlrToplevelImpl x11_impl; /* below */

static X11Window *window_of(const WlrToplevel *t) {
  return wl_container_of(t, (X11Window *)NULL, toplevel);
}

static const char *x11_get_title(const WlrToplevel *t) {
  return window_of(t)->xs->title;
}

static const char *x11_get_app_id(const WlrToplevel *t) {
  return window_of(t)->xs->class;
}

static WlrToplevel *x11_get_parent(const WlrToplevel *t) {
  const struct wlr_xwayland_surface *parent = window_of(t)->xs->parent;
  WlrToplevel *other;
  wl_list_for_each(other, &t->server->toplevels, link) {
    if (parent && other->impl == &x11_impl && window_of(other)->xs == parent)
      return other;
  }
  return NULL;
}

static bool x11_is_modal(const WlrToplevel *t) {
  return window_of(t)->xs->modal;
}

static bool x11_is_fixed_size(const WlrToplevel *t) {
  const xcb_size_hints_t *hints = window_of(t)->xs->size_hints;
  return hints && hints->max_width > 0 && hints->max_height > 0 &&
         hints->min_width == hints->max_width &&
         hints->min_height == hints->max_height;
}

static struct wlr_box x11_get_geometry(const WlrToplevel *t) {
  return (struct wlr_box){.width = t->surface->current.width,
                          .height = t->surface->current.height};
}

/* One dimension of a size, within the limits the client gave. Those that are
 * not set are 0 or -1. */
static int fit(int size, int min, int max, int base, int step) {
  base = base > 0 ? base : 0;
  if (step > 1 && size > base) /* e.g. whole character cells */
    size = base + (size - base) / step * step;
  if (max > 0 && size > max)
    size = max;
  if (size < min)
    size = min;
  return size;
}

static bool has_size(const X11Window *w, int width, int height) {
  return w->width == width && w->height == height;
}

/* The client's content has the size its window was given. */
static bool has_settled(const X11Window *w) {
  return has_size(w, w->toplevel.surface->current.width,
                  w->toplevel.surface->current.height);
}

/* Gives the window a new size, or a new position only. */
static void configure(X11Window *w, int x, int y, int width, int height) {
  if (!has_size(w, width, height) && ++w->size_serial == 0)
    w->size_serial = 1; /* 0 means none */
  w->x = x;
  w->y = y;
  w->width = width;
  w->height = height;
  wlr_xwayland_surface_configure(w->xs, (int16_t)x, (int16_t)y,
                                 (uint16_t)width, (uint16_t)height);
}

static void on_settle(void *data) {
  X11Window *w = data;
  w->settle = NULL;
  if (w->toplevel.listener.commit)
    w->toplevel.listener.commit(w->toplevel.listener.user_data);
}

static uint32_t x11_set_size(WlrToplevel *t, int width, int height) {
  X11Window *w = window_of(t);
  if (width <= 0 || height <= 0)
    return 0; /* "you choose": it has already */

  int fit_width = width, fit_height = height;
  const xcb_size_hints_t *hints = w->xs->size_hints;
  if (hints && !w->maximized) { /* maximized windows fill the screen */
    const bool steps = hints->flags & XCB_ICCCM_SIZE_HINT_P_RESIZE_INC;
    fit_width = fit(width, hints->min_width, hints->max_width,
                    hints->base_width, steps ? hints->width_inc : 0);
    fit_height = fit(height, hints->min_height, hints->max_height,
                     hints->base_height, steps ? hints->height_inc : 0);
  }
  fit_width = fit_width < X11_MAX_SIZE ? fit_width : X11_MAX_SIZE;
  fit_height = fit_height < X11_MAX_SIZE ? fit_height : X11_MAX_SIZE;

  if (!has_size(w, fit_width, fit_height)) {
    configure(w, w->x, w->y, fit_width, fit_height);
    return w->size_serial;
  }
  if (!has_settled(w))
    return w->size_serial; /* on its way already */
  /* It has that size, so it has no reason to commit. If it isn't quite what was
   * asked for, the frame still needs to hear that this is what it gets. Later:
   * the caller is in the middle of laying the frame out. */
  if ((fit_width != width || fit_height != height) && !w->settle)
    w->settle = wl_event_loop_add_idle(
        wl_display_get_event_loop(t->server->display), on_settle, w);
  return 0;
}

static uint32_t x11_get_committed_serial(const WlrToplevel *t) {
  return window_of(t)->committed_serial;
}

static void x11_set_activated(WlrToplevel *t, bool activated) {
  struct wlr_xwayland_surface *xs = window_of(t)->xs;
  if (activated) {
    if (xs->minimized)
      wlr_xwayland_surface_set_minimized(xs, false);
    /* The X server has a stacking order of its own. The window is not in it
     * yet if we hear of the mapping from Wayland first. */
    if (!wl_list_empty(&xs->stack_link))
      wlr_xwayland_surface_restack(xs, NULL, XCB_STACK_MODE_ABOVE);
  }
  wlr_xwayland_surface_activate(xs, activated);
}

static void x11_set_maximized(WlrToplevel *t, bool maximized) {
  X11Window *w = window_of(t);
  w->maximized = maximized;
  wlr_xwayland_surface_set_maximized(w->xs, maximized, maximized);
}

static void x11_close(WlrToplevel *t) {
  wlr_xwayland_surface_close(window_of(t)->xs);
}

static void x11_moved(WlrToplevel *t) {
  X11Window *w = window_of(t);
  if (!t->tree || !t->surface->mapped)
    return; /* not placed yet */
  int x, y;
  wlr_scene_node_coords(&t->tree->node, &x, &y);
  if (x != w->x || y != w->y)
    configure(w, x, y, w->width, w->height);
}

static const WlrToplevelImpl x11_impl = {
    .get_title = x11_get_title,
    .get_app_id = x11_get_app_id,
    .get_parent = x11_get_parent,
    .is_modal = x11_is_modal,
    .is_fixed_size = x11_is_fixed_size,
    .get_geometry = x11_get_geometry,
    .set_size = x11_set_size,
    .get_committed_serial = x11_get_committed_serial,
    .set_activated = x11_set_activated,
    .set_maximized = x11_set_maximized,
    .close = x11_close,
    .moved = x11_moved,
};

/* ------------------------------------------------------------------ icon */

/* 0xAARRGGBB -> the same, premultiplied. */
static uint32_t premultiply(uint32_t pixel) {
  const uint32_t a = pixel >> 24;
  const uint32_t r = (pixel >> 16 & 0xff) * a / 255;
  const uint32_t g = (pixel >> 8 & 0xff) * a / 255;
  const uint32_t b = (pixel & 0xff) * a / 255;
  return a << 24 | r << 16 | g << 8 | b;
}

/* Finds the picture that suits best in a _NET_WM_ICON: for each size, its
 * width, height and pixels. The client may have put anything there. */
static WlrToplevelIcon read_icon(const uint32_t *data, size_t length) {
  const uint32_t *best = NULL;
  int best_width = 0, best_height = 0;
  while (length > 2) {
    const uint32_t width = data[0], height = data[1];
    data += 2;
    length -= 2;
    if (width == 0 || height == 0 || width > length || height > length / width)
      break;
    if (icon_suits_better((int)width, (int)height, best_width)) {
      best = data;
      best_width = (int)width;
      best_height = (int)height;
    }
    data += (size_t)width * height;
    length -= (size_t)width * height;
  }
  if (!best)
    return (WlrToplevelIcon){0};

  const size_t count = (size_t)best_width * best_height;
  uint32_t *pixels = malloc(count * sizeof(*pixels));
  if (!pixels)
    return (WlrToplevelIcon){0};
  for (size_t i = 0; i < count; i++)
    pixels[i] = premultiply(best[i]);
  return (WlrToplevelIcon){best_width, best_height, pixels};
}

static void update_icon(X11Window *w) {
  WlrToplevelIcon icon = {0};
  xcb_ewmh_get_wm_icon_reply_t reply;
  if (wlr_xwayland_surface_fetch_icon(w->xs, &reply)) {
    icon = read_icon(
        xcb_get_property_value(reply._reply),
        xcb_get_property_value_length(reply._reply) / sizeof(uint32_t));
    xcb_ewmh_get_wm_icon_reply_wipe(&reply);
  }
  if (icon.pixels || w->toplevel.icon.pixels)
    toplevel_set_icon(&w->toplevel, icon);
}

/* -------------------------------------------------------------- toplevel */

/* The XWM has noted the state the client asks for already. Tells the desktop,
 * and sets it back to what came of it. */
static void follow_maximized(X11Window *w) {
  const bool maximized = w->xs->maximized_horz && w->xs->maximized_vert;
  if (maximized != w->maximized && w->toplevel.listener.request_maximize)
    w->toplevel.listener.request_maximize(w->toplevel.listener.user_data,
                                          maximized);
  if (w->xs->maximized_horz != w->maximized ||
      w->xs->maximized_vert != w->maximized)
    wlr_xwayland_surface_set_maximized(w->xs, w->maximized, w->maximized);
}

/* Not supported yet: just say so. */
static void refuse_fullscreen(X11Window *w) {
  if (w->xs->fullscreen)
    wlr_xwayland_surface_set_fullscreen(w->xs, false);
}

static void toplevel_map(X11Window *w) {
  WlrToplevel *t = &w->toplevel;
  wlr_log(WLR_INFO, "X11 window mapped: class=%s title=%s %dx%d",
          WlrToplevelGetAppId(t), WlrToplevelGetTitle(t),
          t->surface->current.width, t->surface->current.height);
  if (w->size_serial == 0) { /* its own choice so far */
    w->width = t->surface->current.width;
    w->height = t->surface->current.height;
  }
  if (t->listener.map)
    t->listener.map(t->listener.user_data);
  follow_maximized(w); /* it may start out that way */
  refuse_fullscreen(w);
}

static void toplevel_unmap(X11Window *w) {
  WlrToplevel *t = &w->toplevel;
  wlr_log(WLR_INFO, "X11 window unmapped: %s", WlrToplevelGetAppId(t));
  seat_release_surface(w->server, t->surface);
  if (t->listener.unmap)
    t->listener.unmap(t->listener.user_data);
}

static void toplevel_commit(struct wl_listener *listener, void *data) {
  X11Window *w = wl_container_of(listener, w, commit);
  if (has_settled(w))
    w->committed_serial = w->size_serial;
  if (w->toplevel.listener.commit)
    w->toplevel.listener.commit(w->toplevel.listener.user_data);
}

static void toplevel_request_move(struct wl_listener *listener, void *data) {
  X11Window *w = wl_container_of(listener, w, request_move);
  /* X11 clients can ask at any time; a drag only ends with a button. */
  if (w->server->seat->pointer_state.button_count > 0 &&
      w->toplevel.listener.request_move)
    w->toplevel.listener.request_move(w->toplevel.listener.user_data);
}

static void toplevel_request_resize(struct wl_listener *listener,
                                    void *data) {
  X11Window *w = wl_container_of(listener, w, request_resize);
  const struct wlr_xwayland_resize_event *event = data;
  if (w->server->seat->pointer_state.button_count > 0 &&
      w->toplevel.listener.request_resize)
    w->toplevel.listener.request_resize(w->toplevel.listener.user_data,
                                        event->edges);
}

static void toplevel_request_maximize(struct wl_listener *listener,
                                      void *data) {
  X11Window *w = wl_container_of(listener, w, request_maximize);
  if (w->toplevel.surface->mapped) /* else once it is */
    follow_maximized(w);
}

static void toplevel_request_fullscreen(struct wl_listener *listener,
                                        void *data) {
  X11Window *w = wl_container_of(listener, w, request_fullscreen);
  refuse_fullscreen(w);
}

static void toplevel_request_minimize(struct wl_listener *listener,
                                      void *data) {
  X11Window *w = wl_container_of(listener, w, request_minimize);
  const struct wlr_xwayland_minimize_event *event = data;
  if (!event->minimize)
    return;
  if (w->toplevel.listener.request_minimize)
    w->toplevel.listener.request_minimize(w->toplevel.listener.user_data);
  /* A minimized window is never the active one. */
  wlr_xwayland_surface_set_minimized(
      w->xs, w->server->active_toplevel != &w->toplevel);
}

static void toplevel_set_title(struct wl_listener *listener, void *data) {
  X11Window *w = wl_container_of(listener, w, set_title);
  if (w->toplevel.listener.set_title)
    w->toplevel.listener.set_title(w->toplevel.listener.user_data);
}

static void toplevel_icon_changed(struct wl_listener *listener, void *data) {
  X11Window *w = wl_container_of(listener, w, set_icon);
  update_icon(w);
}

static void show_as_toplevel(X11Window *w) {
  WlrServer *s = w->server;
  struct wlr_xwayland_surface *xs = w->xs;
  /* In the window layer until attached to a window. */
  struct wlr_scene_tree *tree =
      wlr_scene_subsurface_tree_create(s->windows, xs->surface);
  if (!tree)
    return;
  /* It has no popups in it, so all of the tree is content. */
  toplevel_init(&w->toplevel, s, &x11_impl, xs->surface, tree, tree);
  w->shown = SHOWN_AS_TOPLEVEL;
  w->x = xs->x;
  w->y = xs->y;
  w->width = xs->width;
  w->height = xs->height;
  w->maximized = false;
  w->size_serial = w->committed_serial = 0;

  listen(&xs->surface->events.commit, &w->commit, toplevel_commit);
  listen(&xs->events.request_move, &w->request_move, toplevel_request_move);
  listen(&xs->events.request_resize, &w->request_resize,
         toplevel_request_resize);
  listen(&xs->events.request_maximize, &w->request_maximize,
         toplevel_request_maximize);
  listen(&xs->events.request_fullscreen, &w->request_fullscreen,
         toplevel_request_fullscreen);
  listen(&xs->events.request_minimize, &w->request_minimize,
         toplevel_request_minimize);
  listen(&xs->events.set_title, &w->set_title, toplevel_set_title);
  listen(&xs->events.set_icon, &w->set_icon, toplevel_icon_changed);

  if (s->create_info.toplevel_added)
    s->create_info.toplevel_added(s->create_info.user_data, &w->toplevel);
  update_icon(w); /* it was set before there was anyone to tell */
}

static void stop_toplevel(X11Window *w) {
  WlrToplevel *t = &w->toplevel;
  if (t->listener.destroy)
    t->listener.destroy(t->listener.user_data);

  if (w->settle) {
    wl_event_source_remove(w->settle);
    w->settle = NULL;
  }
  struct wl_listener *listeners[] = {
      &w->commit,           &w->request_move,       &w->request_resize,
      &w->request_maximize, &w->request_fullscreen, &w->request_minimize,
      &w->set_title,        &w->set_icon,
  };
  for (size_t i = 0; i < sizeof(listeners) / sizeof(listeners[0]); i++)
    wl_list_remove(&listeners[i]->link);

  struct wlr_scene_tree *tree = t->tree;
  toplevel_finish(t);
  if (tree)
    wlr_scene_node_destroy(&tree->node);
}

/* ----------------------------------------------------------------- popup */

static void popup_map(X11Window *w) {
  if (w->popup_tree)
    wlr_scene_node_raise_to_top(&w->popup_tree->node);
  /* Most are not to have the keyboard: the window they belong to keeps it. But
   * some are all there is of a program (rofi, dmenu). */
  if (wlr_xwayland_surface_override_redirect_wants_focus(w->xs))
    seat_give_keyboard(w->server, w->xs->surface);
}

static void popup_unmap(X11Window *w) {
  WlrServer *s = w->server;
  const bool had_keyboard =
      s->seat->keyboard_state.focused_surface == w->xs->surface;
  seat_release_surface(s, w->xs->surface);
  /* The desktop never knew it was gone from the active window. */
  if (had_keyboard && s->active_toplevel)
    seat_give_keyboard(s, s->active_toplevel->surface);
}

static void popup_tree_destroy(struct wl_listener *listener, void *data) {
  X11Window *w = wl_container_of(listener, w, popup_tree_destroy);
  wl_list_remove(&w->popup_tree_destroy.link);
  w->popup_tree = NULL;
}

static void show_as_popup(X11Window *w) {
  w->popup_tree =
      wlr_scene_subsurface_tree_create(w->server->overlay, w->xs->surface);
  if (!w->popup_tree)
    return;
  w->shown = SHOWN_AS_POPUP;
  wlr_scene_node_set_position(&w->popup_tree->node, w->xs->x, w->xs->y);
  listen(&w->popup_tree->node.events.destroy, &w->popup_tree_destroy,
         popup_tree_destroy);
}

int WlrX11PopupPointerMotion(WlrServer *s, uint32_t time_msec, double lx,
                             double ly) {
  if (!s || !s->seat || !s->xwayland)
    return 0;
  if (s->seat->pointer_state.button_count > 0) {
    /* Whatever got the press keeps the pointer: a popup, or else what is below
     * them. */
    struct wlr_surface *focused = s->seat->pointer_state.focused_surface;
    struct wlr_xwayland_surface *xs =
        focused ? wlr_xwayland_surface_try_from_wlr_surface(
                      wlr_surface_get_root_surface(focused))
                : NULL;
    return xs && xs->override_redirect &&
           seat_pointer_motion_grabbed(s, time_msec, lx, ly);
  }
  return seat_pointer_motion_in(s, &s->overlay->node, time_msec, lx, ly);
}

/* ---------------------------------------------------------------- window */

static void window_map(struct wl_listener *listener, void *data) {
  X11Window *w = wl_container_of(listener, w, map);
  if (w->shown == SHOWN_AS_TOPLEVEL)
    toplevel_map(w);
  else
    popup_map(w);
}

static void window_unmap(struct wl_listener *listener, void *data) {
  X11Window *w = wl_container_of(listener, w, unmap);
  if (w->shown == SHOWN_AS_TOPLEVEL)
    toplevel_unmap(w);
  else
    popup_unmap(w);
}

/* From when there is a wl_surface. */
static void show(X11Window *w) {
  if (w->xs->override_redirect)
    show_as_popup(w);
  else
    show_as_toplevel(w);
  if (w->shown == SHOWN_NOT)
    return; /* out of memory */
  listen(&w->xs->surface->events.map, &w->map, window_map);
  listen(&w->xs->surface->events.unmap, &w->unmap, window_unmap);
}

/* Until it goes. */
static void stop_showing(X11Window *w) {
  if (w->shown == SHOWN_NOT)
    return;
  wl_list_remove(&w->map.link);
  wl_list_remove(&w->unmap.link);
  if (w->shown == SHOWN_AS_TOPLEVEL)
    stop_toplevel(w);
  else if (w->popup_tree)
    wlr_scene_node_destroy(&w->popup_tree->node); /* clears popup_tree */
  w->shown = SHOWN_NOT;
}

static void window_associate(struct wl_listener *listener, void *data) {
  X11Window *w = wl_container_of(listener, w, associate);
  show(w);
}

static void window_dissociate(struct wl_listener *listener, void *data) {
  X11Window *w = wl_container_of(listener, w, dissociate);
  stop_showing(w); /* unmapped already */
}

/* Rare, but allowed: a popup becomes a normal window, or the reverse. */
static void window_set_override_redirect(struct wl_listener *listener,
                                         void *data) {
  X11Window *w = wl_container_of(listener, w, set_override_redirect);
  if (w->shown == SHOWN_NOT)
    return;
  const bool mapped = w->xs->surface->mapped;
  if (mapped)
    window_unmap(&w->unmap, NULL);
  stop_showing(w);
  show(w);
  if (mapped && w->shown != SHOWN_NOT)
    window_map(&w->map, NULL);
}

static void window_request_configure(struct wl_listener *listener,
                                     void *data) {
  X11Window *w = wl_container_of(listener, w, request_configure);
  const struct wlr_xwayland_surface_configure_event *event = data;
  if (w->shown != SHOWN_AS_TOPLEVEL || !w->toplevel.surface->mapped) {
    configure(w, event->x, event->y, event->width, event->height);
  } else if (w->maximized) {
    /* An answer is due even if nothing changes. */
    configure(w, w->x, w->y, w->width, w->height);
  } else {
    /* The size is the client's choice, and the frame follows when it commits;
     * the position is ours. */
    configure(w, w->x, w->y, event->width, event->height);
  }
}

static void window_set_geometry(struct wl_listener *listener, void *data) {
  X11Window *w = wl_container_of(listener, w, set_geometry);
  if (w->shown == SHOWN_AS_POPUP && w->popup_tree)
    wlr_scene_node_set_position(&w->popup_tree->node, w->xs->x, w->xs->y);
}

static void window_destroy(struct wl_listener *listener, void *data) {
  X11Window *w = wl_container_of(listener, w, destroy);
  stop_showing(w); /* dissociated already, but to be sure */
  struct wl_listener *listeners[] = {
      &w->destroy,           &w->associate,    &w->dissociate,
      &w->request_configure, &w->set_geometry, &w->set_override_redirect,
  };
  for (size_t i = 0; i < sizeof(listeners) / sizeof(listeners[0]); i++)
    wl_list_remove(&listeners[i]->link);
  free(w);
}

static void server_new_surface(struct wl_listener *listener, void *data) {
  WlrServer *s = wl_container_of(listener, s, xwayland_new_surface);
  struct wlr_xwayland_surface *xs = data;

  X11Window *w = calloc(1, sizeof(*w));
  if (!w)
    return;
  w->server = s;
  w->xs = xs;
  listen(&xs->events.destroy, &w->destroy, window_destroy);
  listen(&xs->events.associate, &w->associate, window_associate);
  listen(&xs->events.dissociate, &w->dissociate, window_dissociate);
  listen(&xs->events.request_configure, &w->request_configure,
         window_request_configure);
  listen(&xs->events.set_geometry, &w->set_geometry, window_set_geometry);
  listen(&xs->events.set_override_redirect, &w->set_override_redirect,
         window_set_override_redirect);
}

/* ------------------------------------------------------------- lifecycle */

/* Each time Xwayland has started: it exits when there are no clients left. */
static void server_ready(struct wl_listener *listener, void *data) {
  WlrServer *s = wl_container_of(listener, s, xwayland_ready);
  wlr_log(WLR_INFO, "Xwayland is ready");
  /* For the clipboard. Forgotten when Xwayland exits. */
  wlr_xwayland_set_seat(s->xwayland, s->seat);
}

static void server_xwayland_destroy(struct wl_listener *listener, void *data) {
  WlrServer *s = wl_container_of(listener, s, xwayland_destroy);
  wl_list_remove(&s->xwayland_ready.link);
  wl_list_remove(&s->xwayland_new_surface.link);
  wl_list_remove(&s->xwayland_destroy.link);
  s->xwayland = NULL;
}

/* Xwayland's private protocol is for it alone. */
static bool filter_global(const struct wl_client *client,
                          const struct wl_global *global, void *data) {
  const WlrServer *s = data;
  if (s->xwayland && s->xwayland->shell_v1 &&
      global == s->xwayland->shell_v1->global)
    return s->xwayland->server && client == s->xwayland->server->client;
  return true;
}

void xwayland_setup(WlrServer *s) {
  /* Where the outputs are: X11 clients place their popups by that. */
  wlr_xdg_output_manager_v1_create(s->display, s->output_layout);

  s->xwayland = wlr_xwayland_create(s->display, s->compositor, true);
  if (!s->xwayland) {
    wlr_log(WLR_ERROR, "no Xwayland: X11 programs won't run");
    return;
  }
  wl_display_set_global_filter(s->display, filter_global, s);
  listen(&s->xwayland->events.ready, &s->xwayland_ready, server_ready);
  listen(&s->xwayland->events.new_surface, &s->xwayland_new_surface,
         server_new_surface);
  listen(&s->xwayland->events.destroy, &s->xwayland_destroy,
         server_xwayland_destroy);

  /* For clients that set none; X has an ugly cross. */
  struct wlr_xcursor *cursor =
      wlr_xcursor_manager_get_xcursor(s->xcur_mgr, "default", 1);
  if (cursor && cursor->image_count > 0) {
    struct wlr_xcursor_image *image = cursor->images[0];
    wlr_xwayland_set_cursor(s->xwayland, wlr_xcursor_image_get_buffer(image),
                            (int32_t)image->hotspot_x,
                            (int32_t)image->hotspot_y);
  }
}

const char *xwayland_display_name(const WlrServer *s) {
  return s->xwayland ? s->xwayland->display_name : NULL;
}

void xwayland_finish(WlrServer *s) {
  if (s->xwayland)
    wlr_xwayland_destroy(s->xwayland); /* clears it */
}

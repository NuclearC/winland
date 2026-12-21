
#define _POSIX_C_SOURCE 200809L

#include "wlrinternal.h"

#include <drm_fourcc.h>
#include <stdlib.h>
#include <string.h>
#include <wayland-server-core.h>
#include <wlr/render/wlr_renderer.h>
#include <wlr/types/wlr_buffer.h>
#include <wlr/types/wlr_compositor.h>
#include <wlr/types/wlr_cursor.h>
#include <wlr/types/wlr_data_device.h>
#include <wlr/types/wlr_keyboard.h>
#include <wlr/types/wlr_pointer.h>
#include <wlr/types/wlr_scene.h>
#include <wlr/types/wlr_seat.h>
#include <wlr/types/wlr_subcompositor.h>
#include <wlr/types/wlr_xcursor_manager.h>
#include <wlr/types/wlr_xdg_decoration_v1.h>
#include <wlr/types/wlr_xdg_dialog_v1.h>
#include <wlr/types/wlr_xdg_shell.h>
#include <wlr/types/wlr_xdg_toplevel_icon_v1.h>
#include <wlr/util/log.h>

/* How a Wayland client gets a window on screen:
 *
 *  1. It connects to our socket (WAYLAND_DISPLAY) and binds the globals
 *     created in shell_setup: wl_compositor to make surfaces, wl_shm /
 *     linux-dmabuf to share buffers, xdg_wm_base to make them windows,
 *     wl_seat for input.
 *  2. It creates a wl_surface and gives it the xdg_toplevel role, then
 *     commits once with no buffer (the "initial commit").
 *  3. We answer with a configure: the size we'd like (0 x 0: "you choose")
 *     and states (activated, maximized, ...).
 *  4. It acks the configure, draws, and commits a buffer. The surface is now
 *     mapped: it has content and should be shown.
 *  5. From then on, every size or state change goes the same way: we send a
 *     configure, it commits when ready. The size it commits is the truth;
 *     ours was only a request.
 *
 * Content is shown with the scene helpers: wlr_scene_xdg_surface_create
 * makes a scene tree that tracks the surface, its subsurfaces and popups.
 * Input goes through the seat: we tell it which surface has pointer and
 * keyboard focus, and it sends events to that client. */

#define XDG_SHELL_VERSION 3
#define COMPOSITOR_VERSION 6
#define XDG_DIALOG_VERSION 1
#define XDG_TOPLEVEL_ICON_VERSION 1
#define MAX_ICON_SIZE 1024 /* bigger ones are ignored */

struct WlrToplevel {
  WlrServer *server;
  struct wl_list link; /* WlrServer.toplevels */
  struct wlr_xdg_toplevel *xdg;
  /* Shows the client; NULL once destroyed (with a window it was attached
   * to, or by the scene on shutdown). */
  struct wlr_scene_tree *tree;
  /* The part of tree showing the client's surface and subsurfaces, without
   * its popups. Gone with tree. */
  struct wlr_scene_tree *content;
  int crop_width, crop_height; /* what of content may show; 0: everything */
  struct wlr_xdg_toplevel_decoration_v1 *decoration;
  WlrToplevelListener listener;
  WlrToplevelIcon icon; /* a copy of our own; pixels is NULL without one */

  struct wl_listener map;
  struct wl_listener unmap;
  struct wl_listener commit;
  struct wl_listener destroy;
  struct wl_listener request_move;
  struct wl_listener request_resize;
  struct wl_listener request_maximize;
  struct wl_listener request_fullscreen;
  struct wl_listener request_minimize;
  struct wl_listener request_menu;
  struct wl_listener set_title;
  struct wl_listener tree_destroy;
  struct wl_listener decoration_destroy;
  struct wl_listener decoration_request_mode;
};

/* A menu, tooltip, ... of a client. Shown in its parent's scene tree. */
typedef struct {
  struct wlr_xdg_popup *xdg;
  struct wl_listener commit;
  struct wl_listener destroy;
} WlrPopup;

struct wlr_scene_tree *toplevel_scene_tree(WlrToplevel *t) {
  return t ? t->tree : NULL;
}

/* Crops the client to the area it was given, so it can't draw over the frame
 * around it: when it is slower to shrink than the frame, or draws shadows
 * outside its window geometry. Only the content, as popups may stick out. */
static void toplevel_apply_crop(WlrToplevel *t) {
  if (!t->tree)
    return;
  /* In surface coordinates, where the window starts at its geometry. */
  const struct wlr_box clip = {
      .x = t->xdg->base->geometry.x,
      .y = t->xdg->base->geometry.y,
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

/* ------------------------------------------------------------ decoration */

/* We draw the frames, so ask for server-side decorations. Clients that
 * don't support the protocol (e.g. GTK) draw their own title bar anyway. */
static void decoration_apply(WlrToplevel *t) {
  if (t->decoration && t->xdg->base->initialized)
    wlr_xdg_toplevel_decoration_v1_set_mode(
        t->decoration, WLR_XDG_TOPLEVEL_DECORATION_V1_MODE_SERVER_SIDE);
}

static void decoration_request_mode(struct wl_listener *listener,
                                    void *data) {
  WlrToplevel *t = wl_container_of(listener, t, decoration_request_mode);
  decoration_apply(t);
}

static void decoration_destroy(struct wl_listener *listener, void *data) {
  WlrToplevel *t = wl_container_of(listener, t, decoration_destroy);
  wl_list_remove(&t->decoration_destroy.link);
  wl_list_remove(&t->decoration_request_mode.link);
  t->decoration = NULL;
}

static void server_new_decoration(struct wl_listener *listener, void *data) {
  WlrServer *s = wl_container_of(listener, s, new_decoration);
  struct wlr_xdg_toplevel_decoration_v1 *decoration = data;

  WlrToplevel *t;
  wl_list_for_each(t, &s->toplevels, link) {
    if (t->xdg != decoration->toplevel || t->decoration)
      continue;
    t->decoration = decoration;
    t->decoration_destroy.notify = decoration_destroy;
    wl_signal_add(&decoration->events.destroy, &t->decoration_destroy);
    t->decoration_request_mode.notify = decoration_request_mode;
    wl_signal_add(&decoration->events.request_mode,
                  &t->decoration_request_mode);
    decoration_apply(t); /* now if possible, else on the initial commit */
    return;
  }
}

/* ------------------------------------------------------------------ icon */

/* Copies the picture, so it doesn't matter what the client does to it later.
 * Leaves `icon` empty if that fails. */
static void icon_copy(struct wlr_buffer *buffer, WlrToplevelIcon *icon) {
  const size_t width = buffer->width, height = buffer->height;
  void *data;
  uint32_t format;
  size_t stride;
  if (!wlr_buffer_begin_data_ptr_access(
          buffer, WLR_BUFFER_DATA_PTR_ACCESS_READ, &data, &format, &stride))
    return;
  /* The formats every client can count on. */
  const bool opaque = format == DRM_FORMAT_XRGB8888;
  uint32_t *pixels = NULL;
  if (opaque || format == DRM_FORMAT_ARGB8888)
    pixels = malloc(width * height * sizeof(*pixels));
  if (pixels) {
    for (size_t y = 0; y < height; y++)
      memcpy(pixels + y * width, (const char *)data + y * stride,
             width * sizeof(*pixels));
    for (size_t i = 0; opaque && i < width * height; i++)
      pixels[i] |= 0xff000000;
    *icon = (WlrToplevelIcon){buffer->width, buffer->height, pixels};
  }
  wlr_buffer_end_data_ptr_access(buffer);
}

/* The smallest that is big enough, or else the biggest. NULL if there is none,
 * e.g. as the client only gave a name, for icon themes: we have none. */
static struct wlr_buffer *icon_choose(struct wlr_xdg_toplevel_icon_v1 *icon) {
  struct wlr_buffer *best = NULL;
  struct wlr_xdg_toplevel_icon_v1_buffer *entry;
  wl_list_for_each(entry, &icon->buffers, link) {
    struct wlr_buffer *buffer = entry->buffer;
    if (buffer->width <= 0 || buffer->height <= 0 ||
        buffer->width > MAX_ICON_SIZE || buffer->height > MAX_ICON_SIZE)
      continue;
    if (!best || (best->width < WLR_TOPLEVEL_ICON_SIZE
                      ? buffer->width > best->width
                      : buffer->width >= WLR_TOPLEVEL_ICON_SIZE &&
                            buffer->width < best->width))
      best = buffer;
  }
  return best;
}

static void server_set_icon(struct wl_listener *listener, void *data) {
  WlrServer *s = wl_container_of(listener, s, set_icon);
  const struct wlr_xdg_toplevel_icon_manager_v1_set_icon_event *event = data;

  WlrToplevel *t;
  wl_list_for_each(t, &s->toplevels, link) {
    if (t->xdg != event->toplevel)
      continue;
    free((void *)t->icon.pixels);
    t->icon = (WlrToplevelIcon){0};
    struct wlr_buffer *buffer = event->icon ? icon_choose(event->icon) : NULL;
    if (buffer)
      icon_copy(buffer, &t->icon);
    if (t->listener.icon_changed)
      t->listener.icon_changed(t->listener.user_data);
    return;
  }
}

/* -------------------------------------------------------------- toplevel */

static void toplevel_map(struct wl_listener *listener, void *data) {
  WlrToplevel *t = wl_container_of(listener, t, map);
  wlr_log(WLR_INFO, "client window mapped: app_id=%s title=%s %dx%d",
          WlrToplevelGetAppId(t), WlrToplevelGetTitle(t),
          t->xdg->base->geometry.width, t->xdg->base->geometry.height);
  if (t->listener.map)
    t->listener.map(t->listener.user_data);
}

static void toplevel_unmap(struct wl_listener *listener, void *data) {
  WlrToplevel *t = wl_container_of(listener, t, unmap);
  wlr_log(WLR_INFO, "client window unmapped: %s", WlrToplevelGetAppId(t));
  /* Don't leave input going to a surface that is gone. */
  struct wlr_seat *seat = t->server->seat;
  if (seat->pointer_state.focused_surface == t->xdg->base->surface)
    WlrSeatClearPointerFocus(t->server);
  if (seat->keyboard_state.focused_surface == t->xdg->base->surface)
    wlr_seat_keyboard_clear_focus(seat);
  if (t->listener.unmap)
    t->listener.unmap(t->listener.user_data);
}

static void toplevel_commit(struct wl_listener *listener, void *data) {
  WlrToplevel *t = wl_container_of(listener, t, commit);
  if (t->xdg->base->initial_commit) {
    /* Step 3 above: let the client pick its size. Configures can't be
     * sent before this point. */
    wlr_xdg_toplevel_set_size(t->xdg, 0, 0);
    decoration_apply(t);
    wlr_log(WLR_INFO, "client window initial commit: configure sent");
    return;
  }
  toplevel_apply_crop(t); /* the geometry may have moved */
  if (t->listener.commit)
    t->listener.commit(t->listener.user_data);
}

static void toplevel_request_move(struct wl_listener *listener, void *data) {
  WlrToplevel *t = wl_container_of(listener, t, request_move);
  if (t->listener.request_move)
    t->listener.request_move(t->listener.user_data);
}

static void toplevel_request_resize(struct wl_listener *listener,
                                    void *data) {
  WlrToplevel *t = wl_container_of(listener, t, request_resize);
  const struct wlr_xdg_toplevel_resize_event *event = data;
  if (t->listener.request_resize)
    t->listener.request_resize(t->listener.user_data, event->edges);
}

/* The protocol wants a configure in reply to state requests, followed or
 * not. Setting a state also schedules one, so this is a no-op then. */
static void reply_with_configure(WlrToplevel *t) {
  if (t->xdg->base->initialized)
    wlr_xdg_surface_schedule_configure(t->xdg->base);
}

static void toplevel_request_maximize(struct wl_listener *listener,
                                      void *data) {
  WlrToplevel *t = wl_container_of(listener, t, request_maximize);
  if (t->listener.request_maximize)
    t->listener.request_maximize(t->listener.user_data,
                                 t->xdg->requested.maximized);
  reply_with_configure(t);
}

/* Not supported yet: just answer. */
static void toplevel_request_fullscreen(struct wl_listener *listener,
                                        void *data) {
  WlrToplevel *t = wl_container_of(listener, t, request_fullscreen);
  reply_with_configure(t);
}

static void toplevel_request_minimize(struct wl_listener *listener,
                                      void *data) {
  WlrToplevel *t = wl_container_of(listener, t, request_minimize);
  if (t->listener.request_minimize)
    t->listener.request_minimize(t->listener.user_data);
}

static void toplevel_request_menu(struct wl_listener *listener, void *data) {
  WlrToplevel *t = wl_container_of(listener, t, request_menu);
  if (t->listener.request_menu)
    t->listener.request_menu(t->listener.user_data);
}

static void toplevel_set_title(struct wl_listener *listener, void *data) {
  WlrToplevel *t = wl_container_of(listener, t, set_title);
  if (t->listener.set_title)
    t->listener.set_title(t->listener.user_data);
}

void toplevel_menus_changed(WlrServer *s, const struct wlr_surface *surface) {
  WlrToplevel *t;
  wl_list_for_each(t, &s->toplevels, link) {
    if (t->xdg->base->surface != surface)
      continue;
    if (t->listener.menus_changed)
      t->listener.menus_changed(t->listener.user_data);
    return;
  }
}

static void toplevel_tree_destroy(struct wl_listener *listener, void *data) {
  WlrToplevel *t = wl_container_of(listener, t, tree_destroy);
  wl_list_remove(&t->tree_destroy.link);
  t->tree = NULL;
  t->content = NULL;
  t->xdg->base->data = NULL; /* no parent tree for new popups */
}

static void toplevel_destroy(struct wl_listener *listener, void *data) {
  WlrToplevel *t = wl_container_of(listener, t, destroy);
  wlr_log(WLR_INFO, "client window destroyed: %s", WlrToplevelGetAppId(t));
  if (t->listener.destroy)
    t->listener.destroy(t->listener.user_data);

  /* The scene tree goes away by itself with the xdg_surface. */
  if (t->tree)
    wl_list_remove(&t->tree_destroy.link);
  if (t->decoration) {
    wl_list_remove(&t->decoration_destroy.link);
    wl_list_remove(&t->decoration_request_mode.link);
  }
  struct wl_listener *listeners[] = {
      &t->map,          &t->unmap,
      &t->commit,       &t->destroy,
      &t->request_move, &t->request_resize,
      &t->request_maximize, &t->request_fullscreen,
      &t->request_minimize, &t->request_menu,
      &t->set_title,
  };
  for (size_t i = 0; i < sizeof(listeners) / sizeof(listeners[0]); i++)
    wl_list_remove(&listeners[i]->link);
  wl_list_remove(&t->link);
  free((void *)t->icon.pixels);
  free(t);
}

static void server_new_xdg_toplevel(struct wl_listener *listener,
                                    void *data) {
  WlrServer *s = wl_container_of(listener, s, new_xdg_toplevel);
  struct wlr_xdg_toplevel *xdg = data;

  wlr_log(WLR_INFO, "new client window");
  WlrToplevel *t = calloc(1, sizeof(*t));
  if (!t)
    return;
  t->server = s;
  t->xdg = xdg;
  /* In the window layer until attached to a window. */
  t->tree = wlr_scene_xdg_surface_create(s->windows, xdg->base);
  if (!t->tree) {
    free(t);
    return;
  }
  /* The helper's tree holds just the surface's tree for now; popups are added
   * next to it later. */
  struct wlr_scene_node *content =
      wl_container_of(t->tree->children.next, content, link);
  t->content = wlr_scene_tree_from_node(content);
  /* Popups find their parent's scene tree here. */
  xdg->base->data = t->tree;
  wl_list_insert(&s->toplevels, &t->link);

  t->tree_destroy.notify = toplevel_tree_destroy;
  wl_signal_add(&t->tree->node.events.destroy, &t->tree_destroy);

  struct wlr_surface *surface = xdg->base->surface;
  t->map.notify = toplevel_map;
  wl_signal_add(&surface->events.map, &t->map);
  t->unmap.notify = toplevel_unmap;
  wl_signal_add(&surface->events.unmap, &t->unmap);
  t->commit.notify = toplevel_commit;
  wl_signal_add(&surface->events.commit, &t->commit);
  t->destroy.notify = toplevel_destroy;
  wl_signal_add(&xdg->events.destroy, &t->destroy);
  t->request_move.notify = toplevel_request_move;
  wl_signal_add(&xdg->events.request_move, &t->request_move);
  t->request_resize.notify = toplevel_request_resize;
  wl_signal_add(&xdg->events.request_resize, &t->request_resize);
  t->request_maximize.notify = toplevel_request_maximize;
  wl_signal_add(&xdg->events.request_maximize, &t->request_maximize);
  t->request_fullscreen.notify = toplevel_request_fullscreen;
  wl_signal_add(&xdg->events.request_fullscreen, &t->request_fullscreen);
  t->request_minimize.notify = toplevel_request_minimize;
  wl_signal_add(&xdg->events.request_minimize, &t->request_minimize);
  t->request_menu.notify = toplevel_request_menu;
  wl_signal_add(&xdg->events.request_show_window_menu, &t->request_menu);
  t->set_title.notify = toplevel_set_title;
  wl_signal_add(&xdg->events.set_title, &t->set_title);

  if (s->create_info.toplevel_added)
    s->create_info.toplevel_added(s->create_info.user_data, t);
}

/* ----------------------------------------------------------------- popup */

static void popup_commit(struct wl_listener *listener, void *data) {
  WlrPopup *p = wl_container_of(listener, p, commit);
  /* Popups need a configure too. Their position comes from the rules the
   * client sent (no keeping them on screen yet). */
  if (p->xdg->base->initial_commit)
    wlr_xdg_surface_schedule_configure(p->xdg->base);
}

static void popup_destroy(struct wl_listener *listener, void *data) {
  WlrPopup *p = wl_container_of(listener, p, destroy);
  wl_list_remove(&p->commit.link);
  wl_list_remove(&p->destroy.link);
  free(p);
}

static void server_new_xdg_popup(struct wl_listener *listener, void *data) {
  struct wlr_xdg_popup *xdg = data;

  /* The parent is a toplevel's or another popup's surface; both keep their
   * scene tree in data. */
  struct wlr_xdg_surface *parent =
      xdg->parent ? wlr_xdg_surface_try_from_wlr_surface(xdg->parent) : NULL;
  if (!parent || !parent->data)
    return; /* e.g. a layer-shell parent: not supported */

  WlrPopup *p = calloc(1, sizeof(*p));
  if (!p)
    return;
  p->xdg = xdg;
  xdg->base->data = wlr_scene_xdg_surface_create(parent->data, xdg->base);

  p->commit.notify = popup_commit;
  wl_signal_add(&xdg->base->surface->events.commit, &p->commit);
  p->destroy.notify = popup_destroy;
  wl_signal_add(&xdg->events.destroy, &p->destroy);
}

/* ------------------------------------------------------------------ seat */

/* A client sets its own cursor image, allowed only while it has the
 * pointer. */
static void seat_request_set_cursor(struct wl_listener *listener,
                                    void *data) {
  WlrServer *s = wl_container_of(listener, s, request_set_cursor);
  const struct wlr_seat_pointer_request_set_cursor_event *event = data;
  if (event->seat_client == s->seat->pointer_state.focused_client)
    wlr_cursor_set_surface(s->cursor, event->surface, event->hotspot_x,
                           event->hotspot_y);
}

/* Scrolling goes to our own controls, and the client that has the pointer. */
static void cursor_axis(struct wl_listener *listener, void *data) {
  WlrServer *s = wl_container_of(listener, s, cursor_axis);
  const struct wlr_pointer_axis_event *event = data;
  if (!pointer_emit_scroll(event))
    return;
  wlr_seat_pointer_notify_axis(s->seat, event->time_msec, event->orientation,
                               event->delta, event->delta_discrete,
                               event->source, event->relative_direction);
}

/* Groups the events since the last frame for the client. */
static void cursor_frame(struct wl_listener *listener, void *data) {
  WlrServer *s = wl_container_of(listener, s, cursor_frame);
  wlr_seat_pointer_notify_frame(s->seat);
}

void shell_reset_cursor_image(WlrServer *s) {
  if (s->cursor && s->xcur_mgr)
    wlr_cursor_set_xcursor(s->cursor, s->xcur_mgr, "default");
}

/* ------------------------------------------------------------- lifecycle */

bool shell_setup(WlrServer *s) {
  wl_list_init(&s->toplevels);

  /* wl_shm and linux-dmabuf: how clients hand us their buffers. */
  if (!wlr_renderer_init_wl_display(s->renderer, s->display))
    return false;

  s->compositor =
      wlr_compositor_create(s->display, COMPOSITOR_VERSION, s->renderer);
  if (!s->compositor || !wlr_subcompositor_create(s->display) ||
      !wlr_data_device_manager_create(s->display))
    return false;

  s->xdg_shell = wlr_xdg_shell_create(s->display, XDG_SHELL_VERSION);
  if (!s->xdg_shell)
    return false;
  s->new_xdg_toplevel.notify = server_new_xdg_toplevel;
  wl_signal_add(&s->xdg_shell->events.new_toplevel, &s->new_xdg_toplevel);
  s->new_xdg_popup.notify = server_new_xdg_popup;
  wl_signal_add(&s->xdg_shell->events.new_popup, &s->new_xdg_popup);

  s->decoration_manager = wlr_xdg_decoration_manager_v1_create(s->display);
  if (s->decoration_manager) {
    s->new_decoration.notify = server_new_decoration;
    wl_signal_add(&s->decoration_manager->events.new_toplevel_decoration,
                  &s->new_decoration);
  }

  /* Optional: without it there are just no modal windows. */
  s->dialog_manager =
      wlr_xdg_wm_dialog_v1_create(s->display, XDG_DIALOG_VERSION);

  /* Optional too: without it, windows have the icons we choose. */
  s->icon_manager = wlr_xdg_toplevel_icon_manager_v1_create(
      s->display, XDG_TOPLEVEL_ICON_VERSION);
  if (s->icon_manager) {
    int size = WLR_TOPLEVEL_ICON_SIZE;
    wlr_xdg_toplevel_icon_manager_v1_set_sizes(s->icon_manager, &size, 1);
    s->set_icon.notify = server_set_icon;
    wl_signal_add(&s->icon_manager->events.set_icon, &s->set_icon);
  }

  s->seat = wlr_seat_create(s->display, "seat0");
  if (!s->seat)
    return false;
  wlr_seat_set_capabilities(s->seat, WL_SEAT_CAPABILITY_POINTER |
                                         WL_SEAT_CAPABILITY_KEYBOARD);
  s->request_set_cursor.notify = seat_request_set_cursor;
  wl_signal_add(&s->seat->events.request_set_cursor, &s->request_set_cursor);

  s->cursor_axis.notify = cursor_axis;
  wl_signal_add(&s->cursor->events.axis, &s->cursor_axis);
  s->cursor_frame.notify = cursor_frame;
  wl_signal_add(&s->cursor->events.frame, &s->cursor_frame);

  s->socket = wl_display_add_socket_auto(s->display);
  if (!s->socket) {
    wlr_log(WLR_ERROR, "failed to open a Wayland socket for clients");
    return false;
  }
  return true;
}

void shell_finish(WlrServer *s) {
  /* A listener is registered only if its notify function is set. */
  struct wl_listener *listeners[] = {
      &s->new_xdg_toplevel,   &s->new_xdg_popup, &s->new_decoration,
      &s->request_set_cursor, &s->cursor_axis,   &s->cursor_frame,
      &s->set_icon,
  };
  for (size_t i = 0; i < sizeof(listeners) / sizeof(listeners[0]); i++)
    if (listeners[i]->notify) {
      wl_list_remove(&listeners[i]->link);
      listeners[i]->notify = NULL;
    }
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
  return t->xdg->title ? t->xdg->title : "";
}

const char *WlrToplevelGetAppId(const WlrToplevel *t) {
  return t->xdg->app_id ? t->xdg->app_id : "";
}

int WlrToplevelGetIcon(const WlrToplevel *t, WlrToplevelIcon *icon) {
  *icon = t->icon;
  return icon->pixels != NULL;
}

WlrToplevel *WlrToplevelGetParent(const WlrToplevel *t) {
  WlrToplevel *other;
  wl_list_for_each(other, &t->server->toplevels, link) {
    if (other->xdg == t->xdg->parent)
      return other;
  }
  return NULL;
}

int WlrToplevelIsModal(const WlrToplevel *t) {
  const struct wlr_xdg_dialog_v1 *dialog =
      wlr_xdg_dialog_v1_try_from_wlr_xdg_toplevel(t->xdg);
  return dialog && dialog->modal;
}

int WlrToplevelHasMenuBar(const WlrToplevel *t) {
  return surface_has_menu_bar(t->server, t->xdg->base->surface);
}

size_t WlrToplevelGetMenuItems(const WlrToplevel *t,
                               const WlrMenuItem **items) {
  return surface_get_menu_items(t->server, t->xdg->base->surface, items);
}

void WlrToplevelChooseMenuItem(WlrToplevel *t, uint32_t id) {
  surface_send_menu_item(t->server, t->xdg->base->surface, id);
}

int WlrToplevelIsFixedSize(const WlrToplevel *t) {
  const struct wlr_xdg_toplevel_state *state = &t->xdg->current;
  return state->max_width > 0 && state->max_height > 0 &&
         state->min_width == state->max_width &&
         state->min_height == state->max_height;
}

int WlrToplevelIsMapped(const WlrToplevel *t) {
  return t->xdg->base->surface->mapped;
}

void WlrToplevelGetSize(const WlrToplevel *t, int *width, int *height) {
  *width = t->xdg->base->geometry.width;
  *height = t->xdg->base->geometry.height;
}

uint32_t WlrToplevelSetSize(WlrToplevel *t, int width, int height) {
  if (!t->xdg->base->initialized)
    return 0;
  return wlr_xdg_toplevel_set_size(t->xdg, width, height);
}

uint32_t WlrToplevelGetCommittedSerial(const WlrToplevel *t) {
  return t->xdg->base->current.configure_serial;
}

void WlrToplevelSetActivated(WlrToplevel *t, int activated) {
  if (t->xdg->base->initialized)
    wlr_xdg_toplevel_set_activated(t->xdg, activated != 0);

  struct wlr_seat *seat = t->server->seat;
  struct wlr_surface *surface = t->xdg->base->surface;
  if (activated) {
    /* Hand it the keyboard, with the keys already held down. */
    struct wlr_keyboard *keyboard = wlr_seat_get_keyboard(seat);
    if (keyboard)
      wlr_seat_keyboard_notify_enter(seat, surface, keyboard->keycodes,
                                     keyboard->num_keycodes,
                                     &keyboard->modifiers);
    else
      wlr_seat_keyboard_notify_enter(seat, surface, NULL, 0, NULL);
  } else if (seat->keyboard_state.focused_surface == surface) {
    wlr_seat_keyboard_clear_focus(seat);
  }
}

void WlrToplevelSetMaximized(WlrToplevel *t, int maximized) {
  if (t->xdg->base->initialized)
    wlr_xdg_toplevel_set_maximized(t->xdg, maximized != 0);
}

void WlrToplevelClose(WlrToplevel *t) { wlr_xdg_toplevel_send_close(t->xdg); }

int WlrToplevelPointerMotion(WlrToplevel *t, uint32_t time_msec, double lx,
                             double ly) {
  WlrServer *s = t->server;
  struct wlr_seat *seat = s->seat;

  /* Implicit grab: while a button is held, the surface that got the press
   * keeps getting the motion, even outside itself. */
  if (seat->pointer_state.button_count > 0 &&
      seat->pointer_state.focused_surface) {
    wlr_seat_pointer_notify_motion(seat, time_msec, lx - s->pointer_origin_x,
                                   ly - s->pointer_origin_y);
    return 1;
  }

  if (!t->tree)
    return 0;
  double sx, sy;
  struct wlr_scene_node *node =
      wlr_scene_node_at(&t->tree->node, lx, ly, &sx, &sy);
  struct wlr_scene_surface *scene_surface = NULL;
  if (node && node->type == WLR_SCENE_NODE_BUFFER)
    scene_surface =
        wlr_scene_surface_try_from_buffer(wlr_scene_buffer_from_node(node));
  if (!scene_surface) {
    WlrSeatClearPointerFocus(s);
    return 0;
  }

  /* Enter does nothing if the surface already has the pointer. */
  wlr_seat_pointer_notify_enter(seat, scene_surface->surface, sx, sy);
  wlr_seat_pointer_notify_motion(seat, time_msec, sx, sy);
  s->pointer_origin_x = lx - sx;
  s->pointer_origin_y = ly - sy;
  return 1;
}

void WlrSeatClearPointerFocus(WlrServer *s) {
  if (!s || !s->seat || !s->seat->pointer_state.focused_surface)
    return;
  wlr_seat_pointer_clear_focus(s->seat);
  shell_reset_cursor_image(s);
}

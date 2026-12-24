/* Shared by the wlr*.c files only. Never include this from C++. */
#ifndef WINLAND_BACKEND_WLRINTERNAL_H_
#define WINLAND_BACKEND_WLRINTERNAL_H_

#include "wlrbackend.h"

#include <stdbool.h>
#include <time.h>
#include <wayland-server-core.h>
#include <wlr/util/box.h>

#include <stddef.h>

struct wlr_buffer;
struct wlr_input_device;
struct wlr_output;
struct wlr_scene_node;
struct wlr_scene_tree;
struct wlr_surface;

struct WlrServer {
  struct wl_display *display;
  struct wl_event_source *sigint, *sigterm;
  struct wlr_backend *backend;
  struct wlr_session *session; /* NULL when nested (no VTs to switch) */
  struct wlr_renderer *renderer;
  struct wlr_allocator *allocator;

  struct wlr_output_layout *output_layout;
  struct wlr_scene *scene;
  struct wlr_scene_output_layout *scene_layout;

  struct wlr_scene_tree *background;
  struct wlr_scene_tree *canvas; /* one framebuffer node per output */
  struct wlr_scene_tree *windows;
  struct wlr_scene_tree *overlay;

  struct wlr_scene_rect *background_rect;

  struct wlr_cursor *cursor;
  struct wlr_xcursor_manager *xcur_mgr;

  /* ---- Clients (wlrshell.c) ---- */
  const char *socket; /* WAYLAND_DISPLAY clients connect to */
  struct wlr_compositor *compositor;
  struct wlr_xdg_shell *xdg_shell;
  struct wlr_xdg_decoration_manager_v1 *decoration_manager;
  struct wlr_xdg_wm_dialog_v1 *dialog_manager; /* lets clients say "modal" */
  struct wlr_xdg_toplevel_icon_manager_v1 *icon_manager;
  struct wlr_seat *seat;
  struct wl_list toplevels; /* WlrToplevel.link */
  WlrToplevel *active_toplevel; /* the desktop gave it the keyboard, or NULL */

  /* Where the surface with pointer focus has its origin, in layout
   * coordinates, so motion during a button grab can be sent to it without
   * a hit test. */
  double pointer_origin_x, pointer_origin_y;

  struct wl_listener new_xdg_toplevel;
  struct wl_listener new_xdg_popup;
  struct wl_listener new_decoration;
  struct wl_listener set_icon;
  struct wl_listener request_set_cursor;
  struct wl_listener request_set_selection;
  struct wl_listener cursor_axis;
  struct wl_listener cursor_frame;

  /* ---- X11 clients (wlrxwayland.c) ---- */
  struct wlr_xwayland *xwayland; /* NULL without */
  struct wl_listener xwayland_ready;
  struct wl_listener xwayland_new_surface;
  struct wl_listener xwayland_destroy;

  /* ---- Theme for clients (wlrtheme.c) ---- */
  struct ThemeColorEntry *theme_colors; /* NULL until set */
  size_t theme_color_count;
  struct ThemeFontEntry *theme_fonts;
  size_t theme_font_count;
  struct ThemeOptionEntry *theme_options;
  size_t theme_option_count;
  struct wl_list theme_resources; /* wl_resource_get_link() */

  /* ---- Clients' menus (wlrwinlandshell.c) ---- */
  struct wl_list shell_windows; /* ShellWindow.link */

  struct wl_listener new_output;
  struct wl_listener new_input;
  struct wl_listener cursor_motion;
  struct wl_listener cursor_motion_absolute;
  struct wl_listener cursor_button;

  WlrCreateInfo create_info;
};

/* wlrbackend.c */
void server_update_pointer_rect(WlrServer *s);
void server_update_background(WlrServer *s);

/* wlrpointer.c: creates s->cursor and hooks up its events. */
bool pointer_setup_cursor(WlrServer *s);
void pointer_create(WlrServer *s, struct wlr_input_device *device);
struct wlr_pointer_axis_event;
/* Tells the pointer's listener. Returns whether the default handling should
 * run. */
bool pointer_emit_scroll(const struct wlr_pointer_axis_event *event);

/* wlrkeyboard.c */
void keyboard_create(WlrServer *s, struct wlr_input_device *device);

/* wlrcanvas.c: CPU memory ARGB8888 buffer, freed with wlr_buffer_drop(). */
struct wlr_buffer *canvas_buffer_create(int width, int height);
void *canvas_buffer_data(struct wlr_buffer *buffer, size_t *stride);

/* wlroutput.c */
void output_create(WlrServer *s, struct wlr_output *wlr_output);

/* wlrtheme.c */
bool theme_setup(WlrServer *s);
void theme_finish(WlrServer *s); /* after the clients are gone */

/* wlrwinlandshell.c: what a client said about a window (winland_shell_v1). */
bool winland_shell_setup(WlrServer *s);
bool surface_has_menu_bar(WlrServer *s, const struct wlr_surface *surface);
/* Returns how many there are. They are valid until the client changes them. */
size_t surface_get_menu_items(WlrServer *s, const struct wlr_surface *surface,
                              const WlrMenuItem **items);
void surface_send_menu_item(WlrServer *s, const struct wlr_surface *surface,
                            uint32_t id);

/* wlrshell.c: Wayland globals for clients, the seat, xdg-shell. */
bool shell_setup(WlrServer *s);
void shell_finish(WlrServer *s); /* removes listeners; before the display */
/* Back to the compositor's own cursor image. */
void shell_reset_cursor_image(WlrServer *s);

/* wlrxwayland.c: X11 clients. Optional: goes on without if it fails. */
void xwayland_setup(WlrServer *s);
void xwayland_finish(WlrServer *s); /* before the display */
/* The DISPLAY for clients; NULL without Xwayland. */
const char *xwayland_display_name(const WlrServer *s);

/* ---- wlrtoplevel.c: clients' windows of either kind ---- */

/* What depends on the kind of window. The strings may be NULL. For the rest,
 * see the WlrToplevel function of the same name. */
typedef struct {
  const char *(*get_title)(const WlrToplevel *t);
  const char *(*get_app_id)(const WlrToplevel *t);
  WlrToplevel *(*get_parent)(const WlrToplevel *t);
  bool (*is_modal)(const WlrToplevel *t);
  bool (*is_fixed_size)(const WlrToplevel *t);
  /* The part of the surface that is the window proper. */
  struct wlr_box (*get_geometry)(const WlrToplevel *t);
  uint32_t (*set_size)(WlrToplevel *t, int width, int height);
  uint32_t (*get_committed_serial)(const WlrToplevel *t);
  void (*set_activated)(WlrToplevel *t, bool activated); /* not the keyboard */
  void (*set_maximized)(WlrToplevel *t, bool maximized);
  void (*close)(WlrToplevel *t);
  /* Optional: the window has a new place in the layout; the scene tree is gone.
   */
  void (*moved)(WlrToplevel *t);
  void (*tree_destroyed)(WlrToplevel *t);
} WlrToplevelImpl;

/* Part of a bigger struct of each kind's own. */
struct WlrToplevel {
  WlrServer *server;
  const WlrToplevelImpl *impl;
  struct wl_list link; /* WlrServer.toplevels */
  struct wlr_surface *surface;
  /* Shows the client; NULL once destroyed (with a window it was attached
   * to, or by the scene on shutdown). */
  struct wlr_scene_tree *tree;
  /* The part of tree showing the client's surface and subsurfaces, without
   * its popups. Gone with tree. */
  struct wlr_scene_tree *content;
  int crop_width, crop_height; /* what of content may show; 0: everything */
  WlrToplevelListener listener;
  WlrToplevelIcon icon; /* a copy of our own; pixels is NULL without one */
  struct wl_listener tree_destroy;
};

void toplevel_init(WlrToplevel *t, WlrServer *s, const WlrToplevelImpl *impl,
                   struct wlr_surface *surface, struct wlr_scene_tree *tree,
                   struct wlr_scene_tree *content);
/* Frees what it holds, but not the struct, nor the tree. */
void toplevel_finish(WlrToplevel *t);
/* Whether a picture of this size is a better icon than the best so far (0 wide
 * if there is none). */
bool icon_suits_better(int width, int height, int best_width);
/* Takes the pixels, and tells the listener. */
void toplevel_set_icon(WlrToplevel *t, WlrToplevelIcon icon);

/* Gives the surface the keyboard. */
void seat_give_keyboard(WlrServer *s, struct wlr_surface *surface);
/* Leaves no input going to a surface that is about to go. */
void seat_release_surface(WlrServer *s, struct wlr_surface *surface);
/* Gives the pointer to the client's surface at (lx, ly) in `root`, and sends
 * the motion. Returns false if there is none. */
bool seat_pointer_motion_in(WlrServer *s, struct wlr_scene_node *root,
                            uint32_t time_msec, double lx, double ly);
/* While a button is held, sends the motion to the surface that has the pointer.
 * Returns false if it isn't, or none has. */
bool seat_pointer_motion_grabbed(WlrServer *s, uint32_t time_msec, double lx,
                                 double ly);

/* Tells the listener of the surface's toplevel, if it has one, that what the
 * functions above return has changed. */
void toplevel_menus_changed(WlrServer *s, const struct wlr_surface *surface);
/* The scene tree showing a client's window; NULL if gone. */
struct wlr_scene_tree *toplevel_scene_tree(WlrToplevel *toplevel);
/* Limits how much of the client shows, from its top-left corner; popups are
 * not limited. An empty size shows everything. */
void toplevel_set_crop(WlrToplevel *toplevel, int width, int height);
void toplevel_apply_crop(WlrToplevel *toplevel); /* its geometry changed */
/* The window showing it has a new position. */
void toplevel_moved(WlrToplevel *toplevel);

#endif

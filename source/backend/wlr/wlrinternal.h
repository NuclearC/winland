/* Shared by the wlr*.c files only. Never include this from C++. */
#ifndef WINLAND_BACKEND_WLRINTERNAL_H_
#define WINLAND_BACKEND_WLRINTERNAL_H_

#include "wlrbackend.h"

#include <stdbool.h>
#include <time.h>
#include <wayland-server-core.h>

#include <stddef.h>

struct wlr_buffer;
struct wlr_input_device;
struct wlr_output;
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

  /* Where the surface with pointer focus has its origin, in layout
   * coordinates, so motion during a button grab can be sent to it without
   * a hit test. */
  double pointer_origin_x, pointer_origin_y;

  struct wl_listener new_xdg_toplevel;
  struct wl_listener new_xdg_popup;
  struct wl_listener new_decoration;
  struct wl_listener set_icon;
  struct wl_listener request_set_cursor;
  struct wl_listener cursor_axis;
  struct wl_listener cursor_frame;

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
/* Tells the listener of the surface's toplevel, if it has one, that what the
 * functions above return has changed. */
void toplevel_menus_changed(WlrServer *s, const struct wlr_surface *surface);
/* The scene tree showing a client's window; NULL if gone. */
struct wlr_scene_tree *toplevel_scene_tree(WlrToplevel *toplevel);
/* Limits how much of the client shows, from its top-left corner; popups are
 * not limited. An empty size shows everything. */
void toplevel_set_crop(WlrToplevel *toplevel, int width, int height);

#endif

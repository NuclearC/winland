
#define _POSIX_C_SOURCE 200809L

#include "wlrinternal.h"

#include <signal.h>
#include <stdlib.h>
#include <time.h>
#include <wayland-server-core.h>
#include <wlr/backend.h>
#include <wlr/render/allocator.h>
#include <wlr/render/wlr_renderer.h>
#include <wlr/types/wlr_cursor.h>
#include <wlr/types/wlr_input_device.h>
#include <wlr/types/wlr_output.h>
#include <wlr/types/wlr_output_layout.h>
#include <wlr/types/wlr_scene.h>
#include <wlr/types/wlr_xcursor_manager.h>
#include <wlr/util/box.h>
#include <wlr/util/log.h>

#define CURSOR_SIZE 16

/* ----------------------------------------------------------------- scene */

/* Stretches the background_rect over all outputs. Costs nothing when the
 * layout hasn't changed: the scene ignores repeated values. */
void server_update_background(WlrServer *s) {
  struct wlr_box box;
  wlr_output_layout_get_box(s->output_layout, NULL, &box);
  wlr_scene_node_set_position(&s->background_rect->node, box.x, box.y);
  wlr_scene_rect_set_size(s->background_rect, box.width, box.height);
}

/* -------------------------------------------------------------- dispatch */

static void server_new_output(struct wl_listener *listener, void *data) {
  WlrServer *s = wl_container_of(listener, s, new_output);
  output_create(s, data);
}

static void server_new_input(struct wl_listener *listener, void *data) {
  WlrServer *s = wl_container_of(listener, s, new_input);
  struct wlr_input_device *device = data;

  switch (device->type) {
  case WLR_INPUT_DEVICE_KEYBOARD:
    keyboard_create(s, device);
    break;
  case WLR_INPUT_DEVICE_POINTER:
    pointer_create(s, device);
    break;
  default:
    break; /* touch, tablet, switch, ... not handled */
  }
}

/* ------------------------------------------------------------- lifecycle */

static int on_signal(int sig, void *data) {
  wl_display_terminate(data);
  return 0;
}

static bool create_scene(WlrServer *s) {
  s->output_layout = wlr_output_layout_create(s->display);
  s->scene = wlr_scene_create();
  if (!s->output_layout || !s->scene)
    return false;
  s->scene_layout = wlr_scene_attach_output_layout(s->scene, s->output_layout);

  s->background = wlr_scene_tree_create(&s->scene->tree);
  s->canvas = wlr_scene_tree_create(&s->scene->tree);
  s->windows = wlr_scene_tree_create(&s->scene->tree);
  s->overlay = wlr_scene_tree_create(&s->scene->tree);
  if (!s->scene_layout || !s->background || !s->canvas || !s->windows ||
      !s->overlay)
    return false;

  s->background_rect = wlr_scene_rect_create(s->background, 0, 0,
                                             s->create_info.background_color);
  return s->background_rect;
}

static bool initialize(WlrServer *s) {
  s->display = wl_display_create();
  if (!s->display)
    return false;

  struct wl_event_loop *loop = wl_display_get_event_loop(s->display);
  s->sigint = wl_event_loop_add_signal(loop, SIGINT, on_signal, s->display);
  s->sigterm = wl_event_loop_add_signal(loop, SIGTERM, on_signal, s->display);

  s->backend = wlr_backend_autocreate(loop, &s->session);
  if (!s->backend)
    return false;
  s->renderer = wlr_renderer_autocreate(s->backend);
  if (!s->renderer)
    return false;
  s->allocator = wlr_allocator_autocreate(s->backend, s->renderer);
  if (!s->allocator || !create_scene(s))
    return false;

  if (!pointer_setup_cursor(s))
    return false;
  /* After the cursor: the seat and client cursor images use it. */
  if (!shell_setup(s) || !theme_setup(s) || !winland_shell_setup(s))
    return false;
  xwayland_setup(s);

  s->new_output.notify = server_new_output;
  wl_signal_add(&s->backend->events.new_output, &s->new_output);
  s->new_input.notify = server_new_input;
  wl_signal_add(&s->backend->events.new_input, &s->new_input);

  return true;
}

WlrServer *WlrCreate(const WlrCreateInfo *create_info) {
  /* WINLAND_DEBUG=1 for wlroots' debug messages too. */
  wlr_log_init(getenv("WINLAND_DEBUG") ? WLR_DEBUG : WLR_INFO, NULL);

  WlrServer *s = calloc(1, sizeof(*s));
  if (!s)
    return NULL;

  if (create_info)
    s->create_info = *create_info;
  if (!initialize(s)) {
    wlr_log(WLR_ERROR, "failed to initialize the compositor");
    WlrDestroy(s);
    return NULL;
  }
  return s;
}

int WlrRun(WlrServer *server) {
  if (!wlr_backend_start(server->backend)) {
    wlr_log(WLR_ERROR, "failed to start backend");
    return 0; /* WlrDestroy() cleans up */
  }
  /* Clients started from here on (and their children) find us. */
  if (server->socket) {
    setenv("WAYLAND_DISPLAY", server->socket, 1);
    wlr_log(WLR_INFO, "clients can connect on WAYLAND_DISPLAY=%s",
            server->socket);
  }
  const char *x11_display = xwayland_display_name(server);
  if (x11_display) {
    setenv("DISPLAY", x11_display, 1);
    wlr_log(WLR_INFO, "X11 clients can connect on DISPLAY=%s", x11_display);
  }
  wl_display_run(server->display);
  return 1;
}

void WlrScheduleFrame(WlrServer *s) {
  if (!s || !s->output_layout)
    return;
  struct wlr_output_layout_output *lo;
  wl_list_for_each(lo, &s->output_layout->outputs, link)
    wlr_output_schedule_frame(lo->output);
}

int WlrGetOutputAreaAt(WlrServer *s, int x, int y, WlrOutputArea *area) {
  if (!s || !s->output_layout || wl_list_empty(&s->output_layout->outputs))
    return 0;
  double closest_x, closest_y;
  wlr_output_layout_closest_point(s->output_layout, NULL, x, y, &closest_x,
                                  &closest_y);
  struct wlr_output *output =
      wlr_output_layout_output_at(s->output_layout, closest_x, closest_y);
  if (!output)
    return 0;
  struct wlr_box box;
  wlr_output_layout_get_box(s->output_layout, output, &box);
  *area = (WlrOutputArea){box.x, box.y, box.width, box.height};
  return 1;
}

void WlrSetBackgroundColor(WlrServer *s, const float color[4]) {
  if (s)
    wlr_scene_rect_set_color(s->background_rect, color);
}

struct WlrFdWatch {
  struct wl_event_source *source;
  WlrFdReadyFn ready;
  void *user_data;
};

static int on_fd_ready(int fd, uint32_t mask, void *data) {
  WlrFdWatch *watch = data;
  watch->ready(watch->user_data);
  return 0;
}

WlrFdWatch *WlrWatchFd(WlrServer *s, int fd, WlrFdReadyFn ready,
                       void *user_data) {
  if (!s || fd < 0)
    return NULL;
  WlrFdWatch *watch = calloc(1, sizeof(*watch));
  if (!watch)
    return NULL;
  watch->ready = ready;
  watch->user_data = user_data;
  watch->source = wl_event_loop_add_fd(wl_display_get_event_loop(s->display),
                                       fd, WL_EVENT_READABLE, on_fd_ready,
                                       watch);
  if (!watch->source) {
    free(watch);
    return NULL;
  }
  return watch;
}

void WlrUnwatchFd(WlrFdWatch *watch) {
  if (!watch)
    return;
  wl_event_source_remove(watch->source);
  free(watch);
}

void WlrStop(WlrServer *server) { wl_display_terminate(server->display); }

/* Also handles a partially initialized server. */
void WlrDestroy(WlrServer *s) {
  if (!s)
    return;
  xwayland_finish(s);
  if (s->display)
    wl_display_destroy_clients(s->display);
  shell_finish(s);
  theme_finish(s);

  /* A listener is registered only if its notify function is set. */
  struct wl_listener *listeners[] = {
      &s->new_output, &s->new_input, &s->cursor_motion,
      &s->cursor_motion_absolute, &s->cursor_button};
  for (size_t i = 0; i < sizeof(listeners) / sizeof(listeners[0]); i++)
    if (listeners[i]->notify)
      wl_list_remove(&listeners[i]->link);
  if (s->xcur_mgr)
    wlr_xcursor_manager_destroy(s->xcur_mgr);
  if (s->cursor)
    wlr_cursor_destroy(s->cursor);
  if (s->scene)
    wlr_scene_node_destroy(&s->scene->tree.node);
  if (s->allocator)
    wlr_allocator_destroy(s->allocator);
  if (s->renderer)
    wlr_renderer_destroy(s->renderer);
  if (s->backend)
    wlr_backend_destroy(s->backend); /* destroys outputs and inputs */
  if (s->sigint)
    wl_event_source_remove(s->sigint);
  if (s->sigterm)
    wl_event_source_remove(s->sigterm);
  if (s->display)
    wl_display_destroy(s->display); /* also destroys the output layout */
  free(s);
}


#define _POSIX_C_SOURCE 200809L

#include "wlrinternal.h"

#include <stdlib.h>
#include <wlr/types/wlr_cursor.h>
#include <wlr/types/wlr_input_device.h>
#include <wlr/types/wlr_pointer.h>
#include <wlr/types/wlr_scene.h>
#include <wlr/types/wlr_seat.h>
#include <wlr/types/wlr_xcursor_manager.h>

struct WlrPointer {
  WlrServer *server;
  struct wlr_pointer *wlr_pointer;
  WlrPointerListener listener;

  struct wl_listener destroy;
};

/* The wlr_cursor aggregates all pointers; device->data leads back to ours. */
static WlrPointer *pointer_from_wlr(struct wlr_pointer *wlr_pointer) {
  return wlr_pointer ? wlr_pointer->base.data : NULL;
}

/* Returns whether the default handling should run. */
static int emit_motion(WlrPointer *p, uint32_t time_msec, double dx,
                       double dy) {
  if (!p || !p->listener.motion)
    return 1;
  WlrPointerMotionArgs args = {
      .time_msec = time_msec,
      .x = p->server->cursor->x,
      .y = p->server->cursor->y,
      .dx = dx,
      .dy = dy,
  };
  return p->listener.motion(p->listener.user_data, &args);
}

/* ------------------------------------------------------- cursor handlers */

static void cursor_motion(struct wl_listener *listener, void *data) {
  WlrServer *s = wl_container_of(listener, s, cursor_motion);
  const struct wlr_pointer_motion_event *event = data;

  if (!emit_motion(pointer_from_wlr(event->pointer), event->time_msec,
                   event->delta_x, event->delta_y))
    return;

  /* wlr_cursor keeps the position inside the output layout for us. */
  wlr_cursor_move(s->cursor, &event->pointer->base, event->delta_x,
                  event->delta_y);
}

static void cursor_motion_absolute(struct wl_listener *listener, void *data) {
  WlrServer *s = wl_container_of(listener, s, cursor_motion_absolute);
  const struct wlr_pointer_motion_absolute_event *event = data;

  double lx, ly;
  wlr_cursor_absolute_to_layout_coords(s->cursor, &event->pointer->base,
                                       event->x, event->y, &lx, &ly);

  if (!emit_motion(pointer_from_wlr(event->pointer), event->time_msec,
                   lx - s->cursor->x, ly - s->cursor->y))
    return;

  wlr_cursor_warp_closest(s->cursor, &event->pointer->base, lx, ly);
}

static void cursor_button(struct wl_listener *listener, void *data) {
  WlrServer *s = wl_container_of(listener, s, cursor_button);
  const struct wlr_pointer_button_event *event = data;
  bool pressed = event->state == WL_POINTER_BUTTON_STATE_PRESSED;

  WlrPointer *p = pointer_from_wlr(event->pointer);
  if (p && p->listener.button) {
    WlrPointerButtonArgs args = {
        .time_msec = event->time_msec,
        .button = event->button,
        .pressed = pressed,
    };
    if (!p->listener.button(p->listener.user_data, &args))
      return;
  }
  /* Default handling: the client with pointer focus gets the button (no
   * one does while the pointer is over the compositor's own controls). */
  wlr_seat_pointer_notify_button(s->seat, event->time_msec, event->button,
                                 event->state);
}

bool pointer_emit_scroll(const struct wlr_pointer_axis_event *event) {
  /* Touchpads have no steps: about what a wheel's step sends as its delta. */
  static const double step_delta = 15.0;

  WlrPointer *p = pointer_from_wlr(event->pointer);
  if (!p || !p->listener.scroll)
    return true;
  double steps =
      event->delta_discrete
          ? (double)event->delta_discrete / WLR_POINTER_AXIS_DISCRETE_STEP
          : event->delta / step_delta;
  if (steps == 0) /* a finger was lifted */
    return true;
  bool horizontal = event->orientation == WL_POINTER_AXIS_HORIZONTAL_SCROLL;
  WlrPointerScrollArgs args = {
      .time_msec = event->time_msec,
      .dx = horizontal ? steps : 0,
      .dy = horizontal ? 0 : steps,
  };
  return p->listener.scroll(p->listener.user_data, &args);
}

bool pointer_setup_cursor(WlrServer *s) {
  s->cursor = wlr_cursor_create();
  if (!s->cursor)
    return false;
  wlr_cursor_attach_output_layout(s->cursor, s->output_layout);

  s->xcur_mgr = wlr_xcursor_manager_create(NULL, 24);
  wlr_xcursor_manager_load(s->xcur_mgr, 1.0f);

  wlr_cursor_set_xcursor(s->cursor, s->xcur_mgr, "left_ptr");

  s->cursor_motion.notify = cursor_motion;
  wl_signal_add(&s->cursor->events.motion, &s->cursor_motion);
  s->cursor_motion_absolute.notify = cursor_motion_absolute;
  wl_signal_add(&s->cursor->events.motion_absolute, &s->cursor_motion_absolute);
  s->cursor_button.notify = cursor_button;
  wl_signal_add(&s->cursor->events.button, &s->cursor_button);
  return true;
}

/* ---------------------------------------------------------------- device */

/* wlr_cursor detaches the device on its own. */
static void pointer_destroy(struct wl_listener *listener, void *data) {
  WlrPointer *p = wl_container_of(listener, p, destroy);
  if (p->listener.destroy)
    p->listener.destroy(p->listener.user_data);

  p->wlr_pointer->base.data = NULL;
  wl_list_remove(&p->destroy.link);
  free(p);
}

void pointer_create(WlrServer *s, struct wlr_input_device *device) {
  WlrPointer *p = calloc(1, sizeof(*p));
  if (!p)
    return;
  p->server = s;
  p->wlr_pointer = wlr_pointer_from_input_device(device);
  device->data = p;

  p->destroy.notify = pointer_destroy;
  wl_signal_add(&device->events.destroy, &p->destroy);

  wlr_cursor_attach_input_device(s->cursor, device);

  if (s->create_info.pointer_added)
    s->create_info.pointer_added(s->create_info.user_data, p);
}

/* ------------------------------------------------------------ public API */

void WlrSetPointerShape(WlrServer *s, WlrPointerShape shape) {
  /* Themes don't all have the same names: the new ones, those of X11, and
   * then the ones in wlroots' built-in theme, used if none is installed. */
  static const char *const names[][3] = {
      [WLR_POINTER_SHAPE_ARROW] = {"default", "left_ptr", NULL},
      [WLR_POINTER_SHAPE_RESIZE_EW] = {"ew-resize", "sb_h_double_arrow",
                                       "right_side"},
      [WLR_POINTER_SHAPE_RESIZE_NS] = {"ns-resize", "sb_v_double_arrow",
                                       "bottom_side"},
      [WLR_POINTER_SHAPE_RESIZE_NWSE] = {"nwse-resize", "bd_double_arrow",
                                         "bottom_right_corner"},
      [WLR_POINTER_SHAPE_RESIZE_NESW] = {"nesw-resize", "fd_double_arrow",
                                         "bottom_left_corner"},
      [WLR_POINTER_SHAPE_TEXT] = {"text", "xterm", NULL},
  };
  if (!s || !s->cursor || !s->xcur_mgr)
    return;
  const char *name = "default"; /* wlroots always finds something for it */
  for (size_t i = 0; i < 3 && names[shape][i]; i++) {
    if (wlr_xcursor_manager_get_xcursor(s->xcur_mgr, names[shape][i], 1.0f)) {
      name = names[shape][i];
      break;
    }
  }
  wlr_cursor_set_xcursor(s->cursor, s->xcur_mgr, name);
}

void WlrPointerSetListener(WlrPointer *pointer,
                           const WlrPointerListener *listener) {
  if (listener)
    pointer->listener = *listener;
  else
    pointer->listener = (WlrPointerListener){0};
}

const char *WlrPointerGetName(const WlrPointer *pointer) {
  const char *name = pointer->wlr_pointer->base.name;
  return name ? name : "";
}

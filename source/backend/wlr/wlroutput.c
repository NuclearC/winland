
#define _POSIX_C_SOURCE 200809L

#include "wlrinternal.h"

#include <stdlib.h>
#include <time.h>
#include <wlr/types/wlr_buffer.h>
#include <wlr/types/wlr_cursor.h>
#include <wlr/types/wlr_output.h>
#include <wlr/types/wlr_output_layout.h>
#include <wlr/types/wlr_scene.h>
#include <wlr/util/box.h>

struct WlrOutput {
  WlrServer *server;
  struct wlr_output *wlr_output;
  struct wlr_scene_output *scene_output;
  WlrOutputListener listener;

  /* What the frame callback draws into, shown by the canvas node. */
  struct wlr_buffer *canvas_buffer;
  struct wlr_scene_buffer *canvas; /* NULL once the scene destroyed it */

  struct wl_listener canvas_destroy;
  struct wl_listener frame;
  struct wl_listener request_state;
  struct wl_listener destroy;
};

/* (Re)allocates the canvas buffer when the output's pixel size changed.
 * Sets *fresh if it did (the new buffer is cleared). */
static bool ensure_canvas_buffer(WlrOutput *o, bool *fresh) {
  *fresh = false;
  int width = o->wlr_output->width, height = o->wlr_output->height;
  if (o->canvas_buffer && o->canvas_buffer->width == width &&
      o->canvas_buffer->height == height)
    return true;

  if (o->canvas_buffer) {
    if (o->canvas)
      wlr_scene_buffer_set_buffer(o->canvas, NULL);
    wlr_buffer_drop(o->canvas_buffer);
    o->canvas_buffer = NULL;
  }
  if (width <= 0 || height <= 0)
    return false;
  o->canvas_buffer = canvas_buffer_create(width, height);
  *fresh = o->canvas_buffer != NULL;
  return o->canvas_buffer != NULL;
}

/* Keeps the canvas over the output's area (the layout may have moved it),
 * and uploads its pixels again if they were drawn into. */
static void present_canvas(WlrOutput *o, bool damaged) {
  if (!o->canvas || !o->canvas_buffer)
    return;
  struct wlr_box box;
  wlr_output_layout_get_box(o->server->output_layout, o->wlr_output, &box);
  wlr_scene_node_set_position(&o->canvas->node, box.x, box.y);
  wlr_scene_buffer_set_dest_size(o->canvas, box.width, box.height);
  if (damaged)
    /* NULL damage: the whole buffer changed. Also drops the cached texture. */
    wlr_scene_buffer_set_buffer_with_damage(o->canvas, o->canvas_buffer, NULL);
}

static void output_frame(struct wl_listener *listener, void *data) {
  WlrOutput *o = wl_container_of(listener, o, frame);
  struct timespec now;
  clock_gettime(CLOCK_MONOTONIC, &now);

  int render = 1;
  bool drawn = false, damaged = false;
  if (o->listener.frame) {
    WlrOutputFrameArgs args = {
        .time_nsec = (uint64_t)now.tv_sec * 1000000000ull + now.tv_nsec,
        .damaged = 1,
    };
    bool fresh;
    if (ensure_canvas_buffer(o, &fresh)) {
      size_t stride;
      args.pixels = canvas_buffer_data(o->canvas_buffer, &stride);
      args.width = o->canvas_buffer->width;
      args.height = o->canvas_buffer->height;
      args.stride = (int)stride;
      args.fresh = fresh;
      drawn = true;
    }
    render = o->listener.frame(o->listener.user_data, &args);
    damaged = args.damaged != 0;
  }

  if (render) {
    server_update_background(o->server);
    if (drawn)
      present_canvas(o, damaged);
    /* The scene tracks damage and renders only what changed. */
    wlr_scene_output_commit(o->scene_output, NULL);
    wlr_scene_output_send_frame_done(o->scene_output, &now);
  }
  /* Don't schedule the next frame here: that would render all the time. The
   * scene asks for one when it or a client changes, our controls through
   * WlrScheduleFrame. */
}

/* Only fires on nested backends (e.g. the window was resized). */
static void output_request_state(struct wl_listener *listener, void *data) {
  WlrOutput *o = wl_container_of(listener, o, request_state);
  const struct wlr_output_event_request_state *event = data;
  wlr_output_commit_state(o->wlr_output, event->state);
}

/* The scene is destroyed before the backend on shutdown, taking the node. */
static void canvas_destroy(struct wl_listener *listener, void *data) {
  WlrOutput *o = wl_container_of(listener, o, canvas_destroy);
  wl_list_remove(&o->canvas_destroy.link);
  o->canvas = NULL;
}

/* The layout entry and scene output are removed by wlroots itself. */
static void output_destroy(struct wl_listener *listener, void *data) {
  WlrOutput *o = wl_container_of(listener, o, destroy);
  if (o->listener.destroy)
    o->listener.destroy(o->listener.user_data);

  if (o->canvas) {
    wl_list_remove(&o->canvas_destroy.link);
    wlr_scene_node_destroy(&o->canvas->node);
  }
  if (o->canvas_buffer)
    wlr_buffer_drop(o->canvas_buffer);

  o->wlr_output->data = NULL;
  wl_list_remove(&o->frame.link);
  wl_list_remove(&o->request_state.link);
  wl_list_remove(&o->destroy.link);
  free(o);
}

void output_create(WlrServer *s, struct wlr_output *wo) {
  if (!wlr_output_init_render(wo, s->allocator, s->renderer))
    return;

  struct wlr_output_state state;
  wlr_output_state_init(&state);
  wlr_output_state_set_enabled(&state, true);
  struct wlr_output_mode *mode = wlr_output_preferred_mode(wo);
  if (mode)
    wlr_output_state_set_mode(&state, mode);
  bool committed = wlr_output_commit_state(wo, &state);
  wlr_output_state_finish(&state);
  if (!committed)
    return;

  WlrOutput *o = calloc(1, sizeof(*o));
  if (!o)
    return;
  o->server = s;
  o->wlr_output = wo;

  bool first = wl_list_empty(&s->output_layout->outputs);
  struct wlr_output_layout_output *lo =
      wlr_output_layout_add_auto(s->output_layout, wo);
  o->scene_output = wlr_scene_output_create(s->scene, wo);
  o->canvas = wlr_scene_buffer_create(s->canvas, NULL);
  if (!lo || !o->scene_output || !o->canvas) {
    if (o->canvas)
      wlr_scene_node_destroy(&o->canvas->node);
    if (o->scene_output)
      wlr_scene_output_destroy(o->scene_output);
    if (lo)
      wlr_output_layout_remove(s->output_layout, wo);
    free(o);
    return;
  }
  wlr_scene_output_layout_add_output(s->scene_layout, lo, o->scene_output);
  wo->data = o;

  o->canvas_destroy.notify = canvas_destroy;
  wl_signal_add(&o->canvas->node.events.destroy, &o->canvas_destroy);

  o->frame.notify = output_frame;
  wl_signal_add(&wo->events.frame, &o->frame);
  o->request_state.notify = output_request_state;
  wl_signal_add(&wo->events.request_state, &o->request_state);
  o->destroy.notify = output_destroy;
  wl_signal_add(&wo->events.destroy, &o->destroy);

  if (s->create_info.output_added)
    s->create_info.output_added(s->create_info.user_data, o);
}

/* ------------------------------------------------------------ public API */

void WlrOutputSetListener(WlrOutput *output,
                          const WlrOutputListener *listener) {
  if (listener)
    output->listener = *listener;
  else
    output->listener = (WlrOutputListener){0};
}

const char *WlrOutputGetName(const WlrOutput *output) {
  const char *name = output->wlr_output->name;
  return name ? name : "";
}

int WlrOutputGetWidth(const WlrOutput *output) {
  return output->wlr_output->width;
}

int WlrOutputGetHeight(const WlrOutput *output) {
  return output->wlr_output->height;
}

int WlrOutputGetRefresh(const WlrOutput *output) {
  return output->wlr_output->refresh;
}

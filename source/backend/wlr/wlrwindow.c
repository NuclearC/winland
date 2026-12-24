
#define _POSIX_C_SOURCE 200809L

#include "wlrinternal.h"

#include <stdlib.h>
#include <wlr/types/wlr_buffer.h>
#include <wlr/types/wlr_scene.h>
#include <wlr/util/box.h>

/* Buffers are allocated in steps of this many pixels per side, so an
 * interactive resize doesn't allocate on every pointer motion. */
#define WINDOW_SIZE_STEP 64

/* Scene layout of a window:
 *
 *   tree            positioned, raised and hidden as a whole
 *   +- node         our image (the frame), at (0, 0)
 *   +- client tree  an attached client's content, above the image
 */
struct WlrWindow {
  struct wlr_scene_tree *tree;   /* NULL once the scene destroyed it */
  struct wlr_scene_buffer *node; /* child of tree, gone with it */
  struct wlr_buffer *buffer;     /* may be bigger than what is shown */
  int width, height;             /* the part of the buffer shown */

  struct wl_listener tree_destroy;
};

static int round_up(int value) {
  return (value + WINDOW_SIZE_STEP - 1) / WINDOW_SIZE_STEP * WINDOW_SIZE_STEP;
}

/* The scene is destroyed before the server is freed, taking the tree. */
static void window_tree_destroy(struct wl_listener *listener, void *data) {
  WlrWindow *w = wl_container_of(listener, w, tree_destroy);
  wl_list_remove(&w->tree_destroy.link);
  w->tree = NULL;
  w->node = NULL;
}

WlrWindow *WlrWindowCreate(WlrServer *s) {
  if (!s || !s->windows)
    return NULL;
  WlrWindow *w = calloc(1, sizeof(*w));
  if (!w)
    return NULL;
  w->tree = wlr_scene_tree_create(s->windows);
  if (!w->tree) {
    free(w);
    return NULL;
  }
  w->node = wlr_scene_buffer_create(w->tree, NULL);
  if (!w->node) {
    wlr_scene_node_destroy(&w->tree->node);
    free(w);
    return NULL;
  }
  w->tree_destroy.notify = window_tree_destroy;
  wl_signal_add(&w->tree->node.events.destroy, &w->tree_destroy);
  return w;
}

void WlrWindowDestroy(WlrWindow *w) {
  if (!w)
    return;
  if (w->tree) {
    wl_list_remove(&w->tree_destroy.link);
    /* Releases the buffer lock, and takes an attached client's content
     * along (the client then shows nothing until attached again). */
    wlr_scene_node_destroy(&w->tree->node);
  }
  if (w->buffer)
    wlr_buffer_drop(w->buffer);
  free(w);
}

void *WlrWindowMap(WlrWindow *w, int width, int height, int *stride) {
  if (!w || width <= 0 || height <= 0)
    return NULL;

  const int want_w = round_up(width), want_h = round_up(height);
  if (w->buffer) {
    const int have_w = w->buffer->width, have_h = w->buffer->height;
    const bool fits = width <= have_w && height <= have_h;
    const bool wasteful = have_w > 2 * want_w || have_h > 2 * want_h;
    if (!fits || wasteful) {
      if (w->node)
        wlr_scene_buffer_set_buffer(w->node, NULL);
      wlr_buffer_drop(w->buffer);
      w->buffer = NULL;
    }
  }
  if (!w->buffer) {
    w->buffer = canvas_buffer_create(want_w, want_h);
    if (!w->buffer)
      return NULL;
  }

  w->width = width;
  w->height = height;
  size_t row_bytes;
  void *data = canvas_buffer_data(w->buffer, &row_bytes);
  *stride = (int)row_bytes;
  return data;
}

void WlrWindowCommit(WlrWindow *w) {
  if (!w || !w->node || !w->buffer)
    return;
  /* Show only the drawn part of a possibly bigger buffer, unscaled. */
  const struct wlr_fbox source = {0, 0, w->width, w->height};
  wlr_scene_buffer_set_source_box(w->node, &source);
  wlr_scene_buffer_set_dest_size(w->node, w->width, w->height);
  /* NULL damage: the whole buffer changed. Also drops the cached texture. */
  wlr_scene_buffer_set_buffer_with_damage(w->node, w->buffer, NULL);
}

/* Tells attached clients where they are now. */
static void notify_toplevels(WlrWindow *w) {
  struct wlr_scene_node *child;
  wl_list_for_each(child, &w->tree->children, link) {
    if (child->data) /* set by toplevel_init */
      toplevel_moved(child->data);
  }
}

void WlrWindowSetPosition(WlrWindow *w, int x, int y) {
  if (!w || !w->tree || (w->tree->node.x == x && w->tree->node.y == y))
    return;
  wlr_scene_node_set_position(&w->tree->node, x, y);
  notify_toplevels(w);
}

void WlrWindowRaiseToTop(WlrWindow *w) {
  if (w && w->tree)
    wlr_scene_node_raise_to_top(&w->tree->node);
}

void WlrWindowSetVisible(WlrWindow *w, int visible) {
  if (w && w->tree)
    wlr_scene_node_set_enabled(&w->tree->node, visible != 0);
}

void WlrWindowAttachToplevel(WlrWindow *w, WlrToplevel *toplevel, int x,
                             int y, int width, int height) {
  struct wlr_scene_tree *client = toplevel_scene_tree(toplevel);
  if (!w || !w->tree || !client)
    return;
  wlr_scene_node_reparent(&client->node, w->tree); /* no-op if already */
  wlr_scene_node_raise_to_top(&client->node);     /* above our image */
  wlr_scene_node_set_position(&client->node, x, y);
  toplevel_set_crop(toplevel, width, height);
  toplevel_moved(toplevel);
}

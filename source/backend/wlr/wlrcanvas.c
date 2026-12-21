
#define _POSIX_C_SOURCE 200809L

#include "wlrinternal.h"

#include <drm_fourcc.h>
#include <stdlib.h>
#include <wlr/interfaces/wlr_buffer.h>

/* A CPU memory wlr_buffer. Renderers read it through data_ptr access: gles2
 * uploads it to a texture, pixman reads it directly. */
struct canvas_buffer {
  struct wlr_buffer base;
  void *data;
  size_t stride;
};

static const struct wlr_buffer_impl canvas_buffer_impl;

static struct canvas_buffer *canvas_from_buffer(struct wlr_buffer *buffer) {
  return buffer->impl == &canvas_buffer_impl
             ? wl_container_of(buffer, (struct canvas_buffer *)NULL, base)
             : NULL;
}

static void canvas_buffer_destroy(struct wlr_buffer *buffer) {
  struct canvas_buffer *c = canvas_from_buffer(buffer);
  wlr_buffer_finish(&c->base);
  free(c->data);
  free(c);
}

static bool canvas_buffer_begin_data_ptr_access(struct wlr_buffer *buffer,
                                                uint32_t flags, void **data,
                                                uint32_t *format,
                                                size_t *stride) {
  struct canvas_buffer *c = canvas_from_buffer(buffer);
  *data = c->data;
  *format = DRM_FORMAT_ARGB8888;
  *stride = c->stride;
  return true;
}

static void canvas_buffer_end_data_ptr_access(struct wlr_buffer *buffer) {}

static const struct wlr_buffer_impl canvas_buffer_impl = {
    .destroy = canvas_buffer_destroy,
    .begin_data_ptr_access = canvas_buffer_begin_data_ptr_access,
    .end_data_ptr_access = canvas_buffer_end_data_ptr_access,
};

struct wlr_buffer *canvas_buffer_create(int width, int height) {
  struct canvas_buffer *c = calloc(1, sizeof(*c));
  if (!c)
    return NULL;
  c->stride = (size_t)width * 4; /* multiple of 4, as cairo requires */
  c->data = calloc(height, c->stride);
  if (!c->data) {
    free(c);
    return NULL;
  }
  wlr_buffer_init(&c->base, &canvas_buffer_impl, width, height);
  return &c->base;
}

void *canvas_buffer_data(struct wlr_buffer *buffer, size_t *stride) {
  struct canvas_buffer *c = canvas_from_buffer(buffer);
  if (!c)
    return NULL;
  *stride = c->stride;
  return c->data;
}

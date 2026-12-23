#define _POSIX_C_SOURCE 200809L

/* The winland_theme_v1 global: tells clients the theme's colours, fonts
 * and options. */

#include "wlrinternal.h"

#include "winland-theme-v1-server-protocol.h"

#include <stdlib.h>
#include <string.h>

#define THEME_VERSION 3

struct ThemeColorEntry {
  char *name;
  uint32_t rgb;
};

struct ThemeFontEntry {
  char *name;
  char *path;
};

struct ThemeOptionEntry {
  char *name;
  bool enabled;
};

static void send_theme(WlrServer *s, struct wl_resource *resource) {
  for (size_t i = 0; i < s->theme_color_count; i++)
    winland_theme_v1_send_color(resource, s->theme_colors[i].name,
                                s->theme_colors[i].rgb);
  if (wl_resource_get_version(resource) >= WINLAND_THEME_V1_FONT_SINCE_VERSION)
    for (size_t i = 0; i < s->theme_font_count; i++)
      winland_theme_v1_send_font(resource, s->theme_fonts[i].name,
                                 s->theme_fonts[i].path);
  if (wl_resource_get_version(resource) >=
      WINLAND_THEME_V1_OPTION_SINCE_VERSION)
    for (size_t i = 0; i < s->theme_option_count; i++)
      winland_theme_v1_send_option(resource, s->theme_options[i].name,
                                   s->theme_options[i].enabled ? 1 : 0);
  winland_theme_v1_send_done(resource);
}

static void theme_handle_destroy(struct wl_client *client,
                                 struct wl_resource *resource) {
  wl_resource_destroy(resource);
}

static const struct winland_theme_v1_interface theme_implementation = {
    .destroy = theme_handle_destroy,
};

static void theme_resource_destroy(struct wl_resource *resource) {
  wl_list_remove(wl_resource_get_link(resource));
}

static void theme_bind(struct wl_client *client, void *data, uint32_t version,
                       uint32_t id) {
  WlrServer *s = data;
  struct wl_resource *resource = wl_resource_create(
      client, &winland_theme_v1_interface, (int)version, id);
  if (!resource) {
    wl_client_post_no_memory(client);
    return;
  }
  wl_resource_set_implementation(resource, &theme_implementation, s,
                                 theme_resource_destroy);
  wl_list_insert(&s->theme_resources, wl_resource_get_link(resource));
  if (s->theme_colors)
    send_theme(s, resource);
}

static void free_colors(struct ThemeColorEntry *colors, size_t count) {
  for (size_t i = 0; i < count; i++)
    free(colors[i].name);
  free(colors);
}

static void free_fonts(struct ThemeFontEntry *fonts, size_t count) {
  for (size_t i = 0; i < count; i++) {
    free(fonts[i].name);
    free(fonts[i].path);
  }
  free(fonts);
}

static void free_options(struct ThemeOptionEntry *options, size_t count) {
  for (size_t i = 0; i < count; i++)
    free(options[i].name);
  free(options);
}

/* NULL if out of memory. */
static struct ThemeColorEntry *copy_colors(const WlrThemeColor *colors,
                                           size_t count) {
  struct ThemeColorEntry *copy = calloc(count, sizeof(*copy));
  if (!copy)
    return NULL;
  for (size_t i = 0; i < count; i++) {
    copy[i].name = strdup(colors[i].name);
    copy[i].rgb = colors[i].rgb;
    if (!copy[i].name) {
      free_colors(copy, count);
      return NULL;
    }
  }
  return copy;
}

static struct ThemeFontEntry *copy_fonts(const WlrThemeFont *fonts,
                                         size_t count) {
  struct ThemeFontEntry *copy = calloc(count, sizeof(*copy));
  if (!copy)
    return NULL;
  for (size_t i = 0; i < count; i++) {
    copy[i].name = strdup(fonts[i].name);
    copy[i].path = strdup(fonts[i].path);
    if (!copy[i].name || !copy[i].path) {
      free_fonts(copy, count);
      return NULL;
    }
  }
  return copy;
}

static struct ThemeOptionEntry *copy_options(const WlrThemeOption *options,
                                             size_t count) {
  struct ThemeOptionEntry *copy = calloc(count, sizeof(*copy));
  if (!copy)
    return NULL;
  for (size_t i = 0; i < count; i++) {
    copy[i].name = strdup(options[i].name);
    copy[i].enabled = options[i].enabled;
    if (!copy[i].name) {
      free_options(copy, count);
      return NULL;
    }
  }
  return copy;
}

bool theme_setup(WlrServer *s) {
  wl_list_init(&s->theme_resources);
  /* Destroyed with the display. */
  return wl_global_create(s->display, &winland_theme_v1_interface,
                          THEME_VERSION, s, theme_bind) != NULL;
}

void theme_finish(WlrServer *s) {
  free_colors(s->theme_colors, s->theme_color_count);
  s->theme_colors = NULL;
  s->theme_color_count = 0;
  free_fonts(s->theme_fonts, s->theme_font_count);
  s->theme_fonts = NULL;
  s->theme_font_count = 0;
  free_options(s->theme_options, s->theme_option_count);
  s->theme_options = NULL;
  s->theme_option_count = 0;
}

/* ------------------------------------------------------------ public API */

void WlrSetTheme(WlrServer *s, const WlrThemeColor *colors, size_t color_count,
                 const WlrThemeFont *fonts, size_t font_count,
                 const WlrThemeOption *options, size_t option_count) {
  if (!s || color_count == 0 || font_count == 0 || option_count == 0)
    return;
  struct ThemeColorEntry *new_colors = copy_colors(colors, color_count);
  struct ThemeFontEntry *new_fonts = copy_fonts(fonts, font_count);
  struct ThemeOptionEntry *new_options = copy_options(options, option_count);
  if (!new_colors || !new_fonts || !new_options) {
    if (new_colors)
      free_colors(new_colors, color_count);
    if (new_fonts)
      free_fonts(new_fonts, font_count);
    if (new_options)
      free_options(new_options, option_count);
    return;
  }
  theme_finish(s);
  s->theme_colors = new_colors;
  s->theme_color_count = color_count;
  s->theme_fonts = new_fonts;
  s->theme_font_count = font_count;
  s->theme_options = new_options;
  s->theme_option_count = option_count;

  struct wl_resource *resource;
  wl_resource_for_each(resource, &s->theme_resources)
    send_theme(s, resource);
}

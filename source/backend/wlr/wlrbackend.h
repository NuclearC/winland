#ifndef WINLAND_BACKEND_WLRBACKEND_H_
#define WINLAND_BACKEND_WLRBACKEND_H_

#include "wlrkeyboard.h"
#include "wlroutput.h"
#include "wlrpointer.h"
#include "wlrtoplevel.h"
#include "wlrwindow.h"

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Called when a device appears. The handle stays valid until the device's
 * destroy callback fires (see Wlr*SetListener). */
typedef void (*WlrPointerAddedFn)(void *user_data, WlrPointer *pointer);
typedef void (*WlrKeyboardAddedFn)(void *user_data, WlrKeyboard *keyboard);
typedef void (*WlrOutputAddedFn)(void *user_data, WlrOutput *output);
/* A client created a window. Its content isn't shown until it maps. */
typedef void (*WlrToplevelAddedFn)(void *user_data, WlrToplevel *toplevel);

/* A client asks to end the session (winland_shell_v1). */
typedef void (*WlrLogOffFn)(void *user_data);

typedef struct {
  void *user_data;
  WlrPointerAddedFn pointer_added;
  WlrKeyboardAddedFn keyboard_added;
  WlrOutputAddedFn output_added;
  WlrToplevelAddedFn toplevel_added;
  WlrLogOffFn log_off;
  float background_color[4]; /* behind everything; RGBA, 0 to 1 */
} WlrCreateInfo;

typedef struct WlrServer WlrServer; /* opaque, defined in wlrinternal.h */

/* Sets up display, backend, renderer and scene. Returns NULL on failure. */
WlrServer *WlrCreate(const WlrCreateInfo *create_info);

/* Starts the backend and blocks until SIGINT, SIGTERM or WlrStop().
 * Returns 0 if the backend could not be started. */
int WlrRun(WlrServer *server);

/* Makes every output call its frame callback soon. Frames only come when
 * something changed: the scene and clients ask for them by themselves, other
 * changes (to what the callback draws) need this. Cheap to call repeatedly.
 * NULL is allowed. */
void WlrScheduleFrame(WlrServer *server);

/* The area, in layout coordinates, of the output at (x, y), or of the closest
 * one if there is none there. Returns 0 without any output. NULL is allowed
 * as the server. */
int WlrGetOutputAreaAt(WlrServer *server, int x, int y, WlrOutputArea *area);

/* Changes WlrCreateInfo.background_color. NULL is allowed as the server. */
void WlrSetBackgroundColor(WlrServer *server, const float color[4]);

typedef struct {
  const char *name;
  uint32_t rgb; /* 0xRRGGBB */
} WlrThemeColor;

typedef struct {
  const char *name;
  const char *path; /* absolute */
} WlrThemeFont;

typedef struct {
  const char *name;
  bool enabled;
} WlrThemeOption;

/* Tells clients that ask (winland_theme_v1) the theme's colours, fonts and
 * options, now and when they connect. Copies them. NULL is allowed as the
 * server. */
void WlrSetTheme(WlrServer *server, const WlrThemeColor *colors,
                 size_t color_count, const WlrThemeFont *fonts,
                 size_t font_count, const WlrThemeOption *options,
                 size_t option_count);

/* Calls `ready` from WlrRun() whenever `fd` is readable, until WlrUnwatchFd().
 * It should read what is there, or it is called again at once. The fd stays
 * the caller's. Returns NULL on failure. */
typedef void (*WlrFdReadyFn)(void *user_data);
typedef struct WlrFdWatch WlrFdWatch;
WlrFdWatch *WlrWatchFd(WlrServer *server, int fd, WlrFdReadyFn ready,
                       void *user_data);
/* Call before WlrDestroy(). NULL is allowed. */
void WlrUnwatchFd(WlrFdWatch *watch);

/* Makes WlrRun() return. Call from the compositor thread only. */
void WlrStop(WlrServer *server);

/* Frees everything. NULL is allowed. */
void WlrDestroy(WlrServer *server);

#ifdef __cplusplus
}
#endif

#endif

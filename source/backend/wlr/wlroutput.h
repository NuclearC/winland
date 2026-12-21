#ifndef WINLAND_BACKEND_WLROUTPUT_H_
#define WINLAND_BACKEND_WLROUTPUT_H_

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct WlrOutput WlrOutput; /* opaque, one per output */

typedef struct WlrOutputFrameArgs {
  uint64_t time_nsec; /* CLOCK_MONOTONIC */

  /* The output's framebuffer: width x height pixels, 32-bit premultiplied
   * ARGB in native byte order (DRM ARGB8888 = cairo CAIRO_FORMAT_ARGB32),
   * stride in bytes. It keeps its contents between frames and is shown
   * above the wallpaper once the callback returns nonzero. pixels is NULL
   * if it could not be allocated. */
  void *pixels;
  int width, height, stride;

  /* In: nonzero if pixels is a new, cleared buffer (the first frame, or the
   * output's size changed), so whatever was drawn before is gone. */
  int fresh;
  /* Out: set to zero if nothing was drawn into pixels this frame, so the
   * canvas is not uploaded again. Starts nonzero. */
  int damaged;
} WlrOutputFrameArgs;

typedef struct {
  void *user_data;
  /* Draw into args->pixels. Return zero to skip rendering this frame. */
  int (*frame)(void *user_data, WlrOutputFrameArgs *args);
  /* The handle is freed right after this returns. */
  void (*destroy)(void *user_data);
} WlrOutputListener;

/* Copies the listener. NULL detaches it. */
void WlrOutputSetListener(WlrOutput *output, const WlrOutputListener *listener);

const char *WlrOutputGetName(const WlrOutput *output);
int WlrOutputGetWidth(const WlrOutput *output);
int WlrOutputGetHeight(const WlrOutput *output);
int WlrOutputGetRefresh(const WlrOutput *output); /* mHz, 0 if unknown */

typedef struct {
  int x, y, width, height;
} WlrOutputArea;

#ifdef __cplusplus
}
#endif

#endif

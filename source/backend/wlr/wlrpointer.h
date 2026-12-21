#ifndef WINLAND_BACKEND_WLRPOINTER_H_
#define WINLAND_BACKEND_WLRPOINTER_H_

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct WlrPointer WlrPointer; /* opaque, one per pointer device */

typedef struct WlrPointerMotionArgs {
  uint32_t time_msec;
  double x, y;   /* cursor position in layout coordinates, before the move */
  double dx, dy; /* requested movement (absolute devices: target - x/y) */
} WlrPointerMotionArgs;

typedef struct WlrPointerButtonArgs {
  uint32_t time_msec;
  uint32_t button; /* evdev code, e.g. BTN_LEFT */
  int pressed;
} WlrPointerButtonArgs;

typedef struct WlrPointerScrollArgs {
  uint32_t time_msec;
  double dx, dy; /* steps of the wheel, or parts of one; positive is
                  * right / down */
} WlrPointerScrollArgs;

/* Event callbacks return nonzero to let the server run its default handling
 * (motion: move the cursor; button, scroll: send it to the client with
 * pointer focus), zero to suppress it. */
typedef struct {
  void *user_data;
  int (*motion)(void *user_data, const WlrPointerMotionArgs *args);
  int (*button)(void *user_data, const WlrPointerButtonArgs *args);
  int (*scroll)(void *user_data, const WlrPointerScrollArgs *args);
  /* The handle is freed right after this returns. */
  void (*destroy)(void *user_data);
} WlrPointerListener;

/* Copies the listener. NULL detaches it. */
void WlrPointerSetListener(WlrPointer *pointer,
                           const WlrPointerListener *listener);

typedef enum {
  WLR_POINTER_SHAPE_ARROW = 0,
  WLR_POINTER_SHAPE_RESIZE_EW,
  WLR_POINTER_SHAPE_RESIZE_NS,
  WLR_POINTER_SHAPE_RESIZE_NWSE,
  WLR_POINTER_SHAPE_RESIZE_NESW,
  WLR_POINTER_SHAPE_TEXT,
} WlrPointerShape;

struct WlrServer;
/* Shows one of the compositor's own cursor images, until a client with pointer
 * focus sets another. Cheap to call repeatedly. NULL is allowed. */
void WlrSetPointerShape(struct WlrServer *server, WlrPointerShape shape);

const char *WlrPointerGetName(const WlrPointer *pointer);

#ifdef __cplusplus
}
#endif

#endif

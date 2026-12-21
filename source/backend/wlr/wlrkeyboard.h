#ifndef WINLAND_BACKEND_WLRKEYBOARD_H_
#define WINLAND_BACKEND_WLRKEYBOARD_H_

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct WlrKeyboard WlrKeyboard; /* opaque, one per keyboard device */

typedef struct WlrKeyboardKeyArgs {
  uint32_t time_msec;
  uint32_t keycode;   /* evdev code, e.g. KEY_ESC */
  uint32_t keysym;    /* xkb keysym, e.g. XKB_KEY_Escape */
  uint32_t modifiers; /* WLR_MODIFIER_* mask, state before this key */
  int pressed;
} WlrKeyboardKeyArgs;

typedef struct {
  void *user_data;
  /* Return nonzero to pass the key on to the client with keyboard focus,
   * zero if the compositor used it (e.g. a shortcut). */
  int (*key)(void *user_data, const WlrKeyboardKeyArgs *args);
  /* The handle is freed right after this returns. */
  void (*destroy)(void *user_data);
} WlrKeyboardListener;

/* Copies the listener. NULL detaches it. */
void WlrKeyboardSetListener(WlrKeyboard *keyboard,
                            const WlrKeyboardListener *listener);

const char *WlrKeyboardGetName(const WlrKeyboard *keyboard);

#ifdef __cplusplus
}
#endif

#endif

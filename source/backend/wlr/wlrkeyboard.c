
#define _POSIX_C_SOURCE 200809L

#include "wlrinternal.h"

#include <stdlib.h>
#include <wlr/types/wlr_input_device.h>
#include <wlr/types/wlr_keyboard.h>
#include <wlr/backend/session.h>
#include <wlr/types/wlr_seat.h>
#include <wlr/util/log.h>
#include <xkbcommon/xkbcommon.h>

#define REPEAT_RATE_HZ 25
#define REPEAT_DELAY_MS 600

struct WlrKeyboard {
  WlrServer *server;
  struct wlr_keyboard *wlr_keyboard;
  WlrKeyboardListener listener;

  struct wl_listener key;
  struct wl_listener modifiers;
  struct wl_listener destroy;
};

static void keyboard_key(struct wl_listener *listener, void *data) {
  WlrKeyboard *k = wl_container_of(listener, k, key);
  const struct wlr_keyboard_key_event *event = data;

  /* Ctrl+Alt+F1..F12 switch VTs. On a VT, the compositor has to do it: the
   * kernel leaves the keyboard to us. Before anything else, so it works
   * however stuck the rest is. */
  if (k->server->session && event->state == WL_KEYBOARD_KEY_STATE_PRESSED &&
      k->wlr_keyboard->xkb_state) {
    xkb_keysym_t vt_sym = xkb_state_key_get_one_sym(
        k->wlr_keyboard->xkb_state, event->keycode + 8);
    if (vt_sym >= XKB_KEY_XF86Switch_VT_1 &&
        vt_sym <= XKB_KEY_XF86Switch_VT_12) {
      wlr_session_change_vt(k->server->session,
                            vt_sym - XKB_KEY_XF86Switch_VT_1 + 1);
      return;
    }
  }

  /* Default handling: the client with keyboard focus gets the key. */
  int forward = 1;

  if (k->listener.key) {
    /* Emitted before the xkb state is updated, so the keysym and modifiers
     * are those in effect for this key. xkb keycodes are evdev codes + 8. */
    xkb_keysym_t sym = XKB_KEY_NoSymbol;
    if (k->wlr_keyboard->xkb_state)
      sym = xkb_state_key_get_one_sym(k->wlr_keyboard->xkb_state,
                                      event->keycode + 8);

    WlrKeyboardKeyArgs args = {
        .time_msec = event->time_msec,
        .keycode = event->keycode,
        .keysym = sym,
        .modifiers = wlr_keyboard_get_modifiers(k->wlr_keyboard),
        .pressed = event->state == WL_KEYBOARD_KEY_STATE_PRESSED,
    };
    forward = k->listener.key(k->listener.user_data, &args);
  }

  if (forward) {
    /* The seat sends the keymap of its current keyboard; make it this
     * one, in case several are plugged in. */
    wlr_seat_set_keyboard(k->server->seat, k->wlr_keyboard);
    wlr_seat_keyboard_notify_key(k->server->seat, event->time_msec,
                                 event->keycode, event->state);
  }
}

/* Shift, Ctrl, ... and lock state always go to the focused client, so it
 * reads later keys right. */
static void keyboard_modifiers(struct wl_listener *listener, void *data) {
  WlrKeyboard *k = wl_container_of(listener, k, modifiers);
  wlr_seat_set_keyboard(k->server->seat, k->wlr_keyboard);
  wlr_seat_keyboard_notify_modifiers(k->server->seat,
                                     &k->wlr_keyboard->modifiers);
}

static void keyboard_destroy(struct wl_listener *listener, void *data) {
  WlrKeyboard *k = wl_container_of(listener, k, destroy);
  if (k->listener.destroy)
    k->listener.destroy(k->listener.user_data);

  k->wlr_keyboard->base.data = NULL;
  wl_list_remove(&k->key.link);
  wl_list_remove(&k->modifiers.link);
  wl_list_remove(&k->destroy.link);
  free(k);
}

/* Default keymap from XKB_DEFAULT_* environment variables (or "us"). */
static void set_default_keymap(struct wlr_keyboard *kb) {
  struct xkb_context *ctx = xkb_context_new(XKB_CONTEXT_NO_FLAGS);
  if (!ctx) {
    wlr_log(WLR_ERROR, "failed to create xkb context");
    return;
  }
  struct xkb_keymap *keymap =
      xkb_keymap_new_from_names(ctx, NULL, XKB_KEYMAP_COMPILE_NO_FLAGS);
  if (keymap) {
    wlr_keyboard_set_keymap(kb, keymap); /* takes its own reference */
    xkb_keymap_unref(keymap);
  } else {
    wlr_log(WLR_ERROR, "failed to compile the default keymap");
  }
  xkb_context_unref(ctx);
}

void keyboard_create(WlrServer *s, struct wlr_input_device *device) {
  WlrKeyboard *k = calloc(1, sizeof(*k));
  if (!k)
    return;
  k->server = s;
  k->wlr_keyboard = wlr_keyboard_from_input_device(device);
  device->data = k;

  set_default_keymap(k->wlr_keyboard);
  wlr_keyboard_set_repeat_info(k->wlr_keyboard, REPEAT_RATE_HZ,
                               REPEAT_DELAY_MS);

  k->key.notify = keyboard_key;
  wl_signal_add(&k->wlr_keyboard->events.key, &k->key);
  k->modifiers.notify = keyboard_modifiers;
  wl_signal_add(&k->wlr_keyboard->events.modifiers, &k->modifiers);
  wlr_seat_set_keyboard(s->seat, k->wlr_keyboard);
  k->destroy.notify = keyboard_destroy;
  wl_signal_add(&device->events.destroy, &k->destroy);

  if (s->create_info.keyboard_added)
    s->create_info.keyboard_added(s->create_info.user_data, k);
}

/* ------------------------------------------------------------ public API */

void WlrKeyboardSetListener(WlrKeyboard *keyboard,
                            const WlrKeyboardListener *listener) {
  if (listener)
    keyboard->listener = *listener;
  else
    keyboard->listener = (WlrKeyboardListener){0};
}

const char *WlrKeyboardGetName(const WlrKeyboard *keyboard) {
  const char *name = keyboard->wlr_keyboard->base.name;
  return name ? name : "";
}

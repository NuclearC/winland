#ifndef WINLAND_BACKEND_WLRTOPLEVEL_H_
#define WINLAND_BACKEND_WLRTOPLEVEL_H_

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct WlrServer WlrServer;
typedef struct WlrToplevel WlrToplevel; /* opaque, one per client window */

/* Edges a client asks to resize from; same bits as xdg_toplevel. */
enum {
  WLR_TOPLEVEL_EDGE_TOP = 1,
  WLR_TOPLEVEL_EDGE_BOTTOM = 2,
  WLR_TOPLEVEL_EDGE_LEFT = 4,
  WLR_TOPLEVEL_EDGE_RIGHT = 8,
};

/* What a client's window does. All optional. The client's content shows in
 * the scene once mapped; see WlrWindowAttachToplevel to put it in a window.
 */
typedef struct {
  void *user_data;
  /* The window has content and should be shown / hidden again. */
  void (*map)(void *user_data);
  void (*unmap)(void *user_data);
  /* A new state was committed; the size may have changed. Frequent. */
  void (*commit)(void *user_data);
  /* The client asks to start an interactive move / resize, usually from a
   * button press on its own title bar. Only meaningful while a button is
   * held. */
  void (*request_move)(void *user_data);
  void (*request_resize)(void *user_data, uint32_t edges);
  /* The client asks to be (un)maximized / minimized. A configure is sent
   * back whether or not the request is followed (the protocol needs one). */
  void (*request_maximize)(void *user_data, int maximized);
  void (*request_minimize)(void *user_data);
  /* The client asks for the window's system menu. */
  void (*request_menu)(void *user_data);
  void (*set_title)(void *user_data);
  /* WlrToplevelHasMenuBar or WlrToplevelGetMenuItems changed. */
  void (*menus_changed)(void *user_data);
  /* WlrToplevelGetIcon changed. */
  void (*icon_changed)(void *user_data);
  /* The handle is freed right after this returns. */
  void (*destroy)(void *user_data);
} WlrToplevelListener;

/* Copies the listener. NULL detaches it. */
void WlrToplevelSetListener(WlrToplevel *toplevel,
                            const WlrToplevelListener *listener);

const char *WlrToplevelGetTitle(const WlrToplevel *toplevel);  /* never NULL */
const char *WlrToplevelGetAppId(const WlrToplevel *toplevel);  /* never NULL */
int WlrToplevelIsMapped(const WlrToplevel *toplevel);

/* The size in pixels, each way, that clients are told icons should have. */
#define WLR_TOPLEVEL_ICON_SIZE 32

typedef struct {
  int width, height;
  /* 0xAARRGGBB, premultiplied; rows from the top, without gaps. */
  const uint32_t *pixels;
} WlrToplevelIcon;

/* The icon the client gave the window (xdg_toplevel_icon_v1), in whichever of
 * its sizes suits best. Returns 0 if there is none. The pixels are valid until
 * icon_changed or destroy. */
int WlrToplevelGetIcon(const WlrToplevel *toplevel, WlrToplevelIcon *icon);

/* The window this one belongs to, e.g. a dialog's; NULL if none. */
WlrToplevel *WlrToplevelGetParent(const WlrToplevel *toplevel);
/* The client wants no input for the parent while this window is open. */
int WlrToplevelIsModal(const WlrToplevel *toplevel);
/* The client's minimum and maximum sizes are the same. */
int WlrToplevelIsFixedSize(const WlrToplevel *toplevel);

/* ---- What winland's own clients say (winland_shell_v1) ---- */

/* The client draws a menu bar in the window, which Alt is for. */
int WlrToplevelHasMenuBar(const WlrToplevel *toplevel);

/* An item the client wants in the window's system menu. */
typedef struct {
  uint32_t id;
  const char *label; /* NULL: a separator */
  int enabled;
} WlrMenuItem;

/* Returns how many there are. They are valid until menus_changed. */
size_t WlrToplevelGetMenuItems(const WlrToplevel *toplevel,
                               const WlrMenuItem **items);
/* Tells the client that the user chose one. */
void WlrToplevelChooseMenuItem(WlrToplevel *toplevel, uint32_t id);

/* The client's window geometry: the part of its surface that is the window
 * proper (without client-side shadows), as last committed. 0 x 0 before the
 * first buffer. */
void WlrToplevelGetSize(const WlrToplevel *toplevel, int *width, int *height);

/* Asks the client to take this size (0 lets it choose). It answers with a
 * commit, at this size or one it prefers. Returns the configure's serial (0
 * if none could be sent yet). */
uint32_t WlrToplevelSetSize(WlrToplevel *toplevel, int width, int height);

/* The serial of the last configure the client acknowledged and committed:
 * the window's current state answers every configure up to this one. */
uint32_t WlrToplevelGetCommittedSerial(const WlrToplevel *toplevel);

/* Draws itself as focused, and gets the keyboard. */
void WlrToplevelSetActivated(WlrToplevel *toplevel, int activated);
void WlrToplevelSetMaximized(WlrToplevel *toplevel, int maximized);
/* Asks the client to close the window; it may refuse or ask the user. */
void WlrToplevelClose(WlrToplevel *toplevel);

/* Pointer over this client's surfaces (the window, its subsurfaces and
 * popups) at (lx, ly) in layout coordinates. Gives the pointer to the
 * surface under it and sends the motion; returns nonzero if there is one.
 * While a button is held, keeps sending to the surface that has the
 * pointer, wherever it is. */
int WlrToplevelPointerMotion(WlrToplevel *toplevel, uint32_t time_msec,
                             double lx, double ly);

/* The same for the menus, tooltips, ... of X11 clients. Those are above every
 * window, wherever the client put them, so ask this first. While a button is
 * held, returns nonzero only if one of them got the press. NULL is allowed as
 * the server. */
int WlrX11PopupPointerMotion(WlrServer *server, uint32_t time_msec, double lx,
                             double ly);

/* No client has the pointer: its next button presses go nowhere, and the
 * cursor shows the compositor's image again. */
void WlrSeatClearPointerFocus(WlrServer *server);

#ifdef __cplusplus
}
#endif

#endif

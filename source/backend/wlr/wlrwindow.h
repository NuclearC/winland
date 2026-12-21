#ifndef WINLAND_BACKEND_WLRWINDOW_H_
#define WINLAND_BACKEND_WLRWINDOW_H_

#ifdef __cplusplus
extern "C" {
#endif

typedef struct WlrServer WlrServer;
typedef struct WlrWindow WlrWindow; /* opaque */
typedef struct WlrToplevel WlrToplevel;

/* A CPU-drawn image shown in the scene's window layer (above the per-output
 * canvases), in layout coordinates. Windows stack in creation order until
 * raised. Starts empty (shows nothing) at (0, 0).
 *
 * The window may outlive the server: once the scene is gone the calls below
 * do nothing, and WlrWindowDestroy only frees memory. */
WlrWindow *WlrWindowCreate(WlrServer *server);
/* NULL is allowed. */
void WlrWindowDestroy(WlrWindow *window);

/* Returns pixels to draw a width x height image into: 32-bit premultiplied
 * ARGB, native byte order, *stride bytes per row. The memory may be bigger
 * than asked for and is reused between calls, so it holds the previous
 * image unless the size grew (or shrank a lot), in which case it is new and
 * cleared. Shown only after WlrWindowCommit. NULL on failure. */
void *WlrWindowMap(WlrWindow *window, int width, int height, int *stride);

/* Shows what was drawn since the last WlrWindowMap. */
void WlrWindowCommit(WlrWindow *window);

void WlrWindowSetPosition(WlrWindow *window, int x, int y);
/* Moves the window above all others. */
void WlrWindowRaiseToTop(WlrWindow *window);
void WlrWindowSetVisible(WlrWindow *window, int visible);

/* Shows a client's content inside the window, above its own image, with
 * the client's top-left corner at (x, y) in the window, cropped to
 * width x height (its popups aren't; an empty area doesn't crop). It then
 * moves, stacks and hides with the window. Call again to change the area. */
void WlrWindowAttachToplevel(WlrWindow *window, WlrToplevel *toplevel, int x,
                             int y, int width, int height);

#ifdef __cplusplus
}
#endif

#endif

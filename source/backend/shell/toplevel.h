#ifndef WINLAND_BACKEND_SHELL_TOPLEVEL_H_
#define WINLAND_BACKEND_SHELL_TOPLEVEL_H_

#include "backend/event/event.h"
#include "draw/buffer.h"

#include <cstdint>
#include <string>
#include <vector>

struct WlrToplevel;

namespace NC::Winland::Backend::Shell {

// Edges a client asks to resize from (args.resize.edges), as bits.
enum ResizeEdge : std::uint32_t {
  kResizeEdgeTop = 1,
  kResizeEdgeBottom = 2,
  kResizeEdgeLeft = 4,
  kResizeEdgeRight = 8,
};

enum class ToplevelEventType : size_t {
  kDestroy = 0, // the client closed the window; the wrapper turns inert
  kMap,         // it has content: show it
  kUnmap,       // hide it again
  kCommit,      // new state; the size may have changed (frequent)
  kRequestMove,     // start an interactive move (a button is held)
  kRequestResize,   // args.resize: start an interactive resize
  kRequestMaximize, // args.maximize
  kRequestMinimize,
  kRequestMenu, // open the window's system menu
  kSetTitle,
  kMenusChanged, // HasMenuBar or GetMenuItems
  kIconChanged,

  NUM_EVENTS
};

// An item a client wants in its window's system menu. Without a label, a
// separator.
struct SystemMenuItem {
  std::uint32_t id;
  std::string label; // `&` marks the mnemonic
  bool enabled;
};

// A client's window (an xdg_toplevel, or an X11 window). The client draws it; we decide where
// it goes, how big it should be, and whether it has the keyboard.
//
// Sizes are a conversation: SetSize asks, the client answers by committing
// whatever size it settles on (kCommit, then GetWidth / GetHeight). Treat
// the committed size as the truth.
class Toplevel : public Event::Observable {
public:
  explicit Toplevel(WlrToplevel *handle);
  Toplevel(const Toplevel &) = delete; // the C side holds a pointer to us
  Toplevel &operator=(const Toplevel &) = delete;
  ~Toplevel();

  // False once the client destroyed the window (after kDestroy).
  bool IsConnected() const { return handle_ != nullptr; }
  bool IsMapped() const;

  std::string GetTitle() const;
  std::string GetAppId() const;
  // A copy of the icon the client gave the window, of whatever size. Empty if
  // it didn't.
  Draw::Buffer GetIcon() const;

  // The window this one belongs to, e.g. a dialog's, as its GetHandle. Null if
  // none.
  WlrToplevel *GetParentHandle() const;
  // The client wants no input for that window while this one is open.
  bool IsModal() const;
  // The client allows only one size.
  bool IsFixedSize() const;

  // The client draws a menu bar in the window, which Alt is for. Only clients
  // that know winland say so (protocol/winland-shell-v1.xml).
  bool HasMenuBar() const;
  // What those want in the system menu, and telling them it was chosen.
  std::vector<SystemMenuItem> GetMenuItems() const;
  void ChooseMenuItem(std::uint32_t id);

  // The window's committed size, without client-side shadows. 0 before the
  // first commit with content.
  int GetWidth() const;
  int GetHeight() const;

  // Asks the client to take this size; 0 lets it choose. The client answers
  // in its own time: until HasCaughtUp() its commits may still be at older
  // sizes.
  void SetSize(int width, int height);
  // Whether the client's current state answers the last SetSize. Commits
  // before that are stale: they show what it drew for an earlier request.
  bool HasCaughtUp() const;
  // Activated windows draw as focused and get the keyboard.
  void SetActivated(bool activated);
  void SetMaximized(bool maximized);
  // Asks the client to close; it may refuse or ask the user first.
  void Close();

  // The pointer is at (x, y) in layout coordinates, over this client's area.
  // Gives the pointer to its surface there (window, subsurface or popup) and
  // sends the motion. Returns false if none is there: the client then
  // doesn't have the pointer. While a button is held, the surface that got
  // the press keeps getting motion wherever the pointer goes.
  bool PointerMotion(std::uint32_t time_msec, double x, double y);

  // For other backend classes.
  WlrToplevel *GetHandle() const { return handle_; }

private:
  WlrToplevel *handle_; // null once the client destroyed the window
  std::uint32_t pending_serial_ = 0; // of the last SetSize, 0 if none

  static void OnMap(void *user_data);
  static void OnUnmap(void *user_data);
  static void OnCommit(void *user_data);
  static void OnRequestMove(void *user_data);
  static void OnRequestResize(void *user_data, std::uint32_t edges);
  static void OnRequestMaximize(void *user_data, int maximized);
  static void OnRequestMinimize(void *user_data);
  static void OnRequestMenu(void *user_data);
  static void OnSetTitle(void *user_data);
  static void OnMenusChanged(void *user_data);
  static void OnIconChanged(void *user_data);
  static void OnDestroy(void *user_data);
};

} // namespace NC::Winland::Backend::Shell

#endif


#ifndef WINLAND_DRAW_CONTROLS_FRAME_H_
#define WINLAND_DRAW_CONTROLS_FRAME_H_

#include "draw/controls/double_click.h"
#include "draw/controls/frame/frame_flags.h"
#include "draw/controls/frame/frame_metrics.h"
#include "draw/controls/menu.h"
#include "draw/controls/text/text_control.h"

#include <array>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

namespace NC::Winland::Draw::Controls {

class CaptionButton;
class DragOutline;
class FrameDrag;
class MenuBar;
class SystemMenu;
class SystemMenuBox;

// A top-level window frame: border, caption bar and client area.
//
// Children are positioned relative to the frame's top-left corner, but only
// show (and get pointer input) inside the client area: they can't cover the
// border or caption. A top bar (Control::IsTopBar, e.g. a MenuBar) at the top
// of the client area is kept clear in the same way.
//
// Windows that are resizable get the thick sizing border. All other windows
// get only a 1px black outline, with the caption directly inside it.
//
// Any mouse button pressed anywhere on the frame, children included,
// activates it. kMovable frames move by dragging the caption with the left
// button; kResizable frames resize by dragging the border, or a corner (the
// part of the border past the notches) to resize two sides at once. A double
// click on the caption of a kMaximizeBox frame maximizes or restores it.
//
// In the active frame, Tab and Shift+Tab move the keyboard focus through its
// controls, in the order they were put in, and so do the arrow keys if the
// control with the focus has no use for them. Frames inside the frame are left
// out: the focus gets there when they are activated.
//
// Pressing and releasing Alt goes to the system menu's box if the frame has
// neither a menu bar (which gets it then, see MenuBar) nor the kMenuBar flag:
// Down, Up, Enter or Space then opens the menu, and Escape, Alt or a mouse
// button leaves the box. Not in kChild frames: there Alt is for the window
// around them.
//
// The frame itself keeps the state and decides what happens. Its parts are in
// draw/controls/frame/: where they are (FrameMetrics), how they look
// (FramePainter), following the pointer (FrameDrag), and the controls on the
// caption (CaptionButton, SystemMenuBox, SystemMenu).
//
// A maximized kChild frame given its parent window's menu bar
// (SetMenuBarHost) shows no caption, as an MDI child in Windows: its system
// menu box goes to the left end of that bar and its caption buttons to the
// right end, and only its client area shows. A menu bar of its own stays at
// the top of that, under the parent's.
class Frame : public TextControl {
public:
  // Frame::kEdgeLeft etc., for BeginResize.
  using Edge = FrameEdge;
  using enum FrameEdge;

  explicit Frame(FrameFlags flags);
  ~Frame() override;

  FrameFlags GetFlags() const { return flags_; }
  void SetFlags(FrameFlags flags);

  // The active frame draws its caption in the highlight color, and what is in
  // it can look active too. While the window around it isn't active, it looks
  // inactive but stays the active one among its siblings (IsWindowActive tells
  // how it looks).
  bool IsActive() const { return active_; }
  void SetActive(bool active);

  // Makes this the active frame: deactivates its sibling frames and brings
  // it to the front. The control in it that had the focus last gets it back.
  // With a frame modal to it, that is activated instead.
  void Activate();

  // ---- Modal frames --------------------------------------------------------

  // Makes this frame modal to `owner`, a sibling: until that ends, it stays
  // right in front of the owner, which gets no pointer input and can't be
  // activated, moved or closed. If another frame is modal to the owner already,
  // this one goes in front of that. Null ends it, as does destroying either.
  void SetModalOwner(Frame *owner);
  Frame *GetModalOwner() const { return owner_; }
  // Whether another frame is modal to this one.
  bool IsBlocked() const { return blocker_ != nullptr; }

  // ---- Minimize / maximize -------------------------------------------------

  // Grows the frame over its parent's whole content area (the client area, if
  // the parent is a frame), or in a root with several screens, over the one the
  // frame's center is on (Control::FindScreenAt), and remembers the current
  // bounds for Restore. It keeps filling the area when the parent changes size,
  // until restored. A maximized frame has no border, and can't be moved or
  // resized by dragging. Does nothing without a parent with a non-empty
  // content area.
  void Maximize();
  // Puts a maximized frame back where it was.
  void Restore();
  bool IsMaximized() const { return maximized_; }

  // Moves the frame back if it starts past the right or bottom edge of an area
  // of this size (in the parent's coordinates), so its caption can be reached.
  // For a maximized frame, that goes for where Restore puts it, and it
  // fills its area anew, as its screen may have moved or gone.
  void PullInside(Size area);
  bool FillsParent() const override { return maximized_; }

  // Called by the minimize button, the system menu's Minimize item, or
  // RequestMinimize. What minimizing means (hiding the frame,
  // showing an icon, ...) is up to the owner; without a callback the button
  // does nothing.
  void SetOnMinimize(std::function<void()> on_minimize) {
    on_minimize_ = std::move(on_minimize);
  }
  void RequestMinimize();

  // ---- Closing -------------------------------------------------------------

  // Called by the system menu's Close item, or RequestClose. What closing
  // means (destroying the frame, asking a client, ...) is up to the owner;
  // without a callback Close is greyed out and RequestClose does nothing.
  void SetOnClose(std::function<void()> on_close) {
    on_close_ = std::move(on_close);
  }
  void RequestClose();

  // ---- Child frames --------------------------------------------------------

  // For a kChild frame: the menu bar of the window it is in, to take its
  // system menu box and caption buttons while it is maximized and shown (see
  // above). One frame at a time: when another frame with the same bar
  // maximizes, this one is restored, and activating a sibling while one is
  // in the bar maximizes it in its place. The bar must outlive the frame.
  // Null for none.
  void SetMenuBarHost(MenuBar *bar);
  // Whether the parts are in the host menu bar now.
  bool IsInMenuBar() const { return in_menu_bar_; }

  // ---- What the user can do ------------------------------------------------

  // Whether the flags, callbacks and current state allow it.
  bool CanMove() const;
  bool CanResize() const;
  bool CanMinimize() const;
  bool CanMaximize() const;
  bool CanClose() const { return static_cast<bool>(on_close_); }

  // ---- System menu ---------------------------------------------------------

  // Opens the system menu below its box, with the items that don't apply
  // right now greyed out. False without kMenu. `with_key` highlights the first
  // item and shows the mnemonics.
  //
  // If the frame has a menu bar, its own, a host's or that of a window around
  // it, Left and Right in the menu go on along that (see MenuBar).
  bool OpenSystemMenu(bool with_key = false);
  // Opens the same menu at `position` (canvas coordinates) for the icon of the
  // frame while it is minimized, i.e. hidden. `unminimize` should show it
  // again: Restore and Maximize call it.
  void OpenIconMenu(Point position, std::function<void()> unminimize);
  // For MenuBar: the bar that has this frame's system menu box selected with
  // the keyboard, which draws it dark. Null for none.
  void SetSelectingBar(MenuBar *bar);
  // To add items of one's own (the standard ones come first). They stay
  // enabled unless their owner disables them.
  Menu &GetSystemMenu();

  // ---- Client area ---------------------------------------------------------

  // The area for the frame's content: inside the border, below the caption.
  // Relative to the frame's top-left corner.
  Point GetClientOffset() const;
  Size GetClientSize() const;
  // The client area without the top bars, if there are any.
  Rectangle GetContentArea() const override;
  // The frame size whose client area is `client` (with the current flags).
  Size GetSizeForClient(Size client) const;

  // ---- Interactive move / resize -------------------------------------------

  // Starts a move, or a resize of `edges`, as if the left button had just
  // been pressed on the caption / border with the cursor at `cursor`
  // (canvas coordinates). It follows the pointer until the left button is
  // released. For when the content asks, e.g. a client dragging its own
  // title bar. Only an outline does, and the frame at the end, if
  // Theme::drag_full_windows is off. False if the flags don't allow it or the frame is maximized.
  bool BeginMove(Point cursor);
  bool BeginResize(uint8_t edges, Point cursor);
  // A move or resize is following the pointer.
  bool IsDragging() const { return drag_ != nullptr; }

  // ---- Notifications -------------------------------------------------------

  // Called when IsActive changes.
  void SetOnActiveChanged(std::function<void(bool active)> on_active_changed) {
    on_active_changed_ = std::move(on_active_changed);
  }
  // Called when the client area may have moved or changed size, or the
  // frame was maximized / restored.
  void SetOnLayoutChanged(std::function<void()> on_layout_changed) {
    on_layout_changed_ = std::move(on_layout_changed);
  }

  // Smallest size a resize can make the frame.
  static constexpr Size GetMinimumSize() {
    return MakeSize(2 * FrameMetrics::kCornerSize,
                    2 * FrameMetrics::kCornerSize);
  }

protected:
  // Draws the whole frame into the control's rectangle.
  void Draw(Canvas &cv) override;

  // Keeps content off the border, the caption and top bars.
  std::optional<Rectangle> GetChildClip(const Control &child) const override;

  // Activates the frame on a press anywhere in it, before children see it.
  bool OnPreviewInput(const Input &input) override;

  // Start / continue / end moves and resizes. Frames are opaque: other
  // pointer input on them that no child handled stops here instead of
  // reaching whatever is behind.
  bool OnMotion(const Input &input) override;
  bool OnButton(const Input &input) override;
  bool OnScroll(const Input & /*input*/) override { return true; }

  // Keys that no control in the frame took: moves the focus.
  bool OnKey(const Input &input) override;

  void OnCaptureLost() override;
  void OnKeyCaptureLost() override { LeaveSystemBox(); }

  bool ActivatesContent() const override { return active_; }
  void OnWindowActiveChanged() override;

  // Arrows over the border, along the way it can be dragged.
  std::optional<PointerShape> GetPointerShape(Point cursor) const override;

  void OnResized() override;

  // A maximized frame follows its parent's size.
  void OnParentResized() override;

  // Moves the parts into the host menu bar, or out of it.
  void OnVisibilityChanged() override { LayoutCaption(); }

private:
  FrameMetrics GetMetrics() const {
    return {flags_, GetSize(), maximized_};
  }

  // A left press on the caption, outside the parts on it.
  void OnCaptionPress(const Input &input);
  void StartDrag(std::unique_ptr<FrameDrag> drag);
  // Moves the frame, or just the outline, along with the pointer.
  void UpdateDrag(Point cursor);
  // The button was released: puts the frame where the outline is, if any.
  void FinishDrag(Point cursor);
  // Leaves the frame where it is. Does nothing if none is in progress.
  void EndDrag();

  void NotifyLayoutChanged();

  // Brings the frames this one is modal to, to the front, in their order.
  void RaiseOwners();

  // The other frames with the same parent.
  std::vector<Frame *> GetSiblingFrames() const;
  // Whether `other`'s parts are in the menu bar that is this frame's host too.
  bool IsInSameMenuBar(const Frame &other) const {
    return menu_bar_host_ && other.in_menu_bar_ &&
           other.menu_bar_host_ == menu_bar_host_;
  }

  // The parent's content area, or the frame's screen. None if there is no
  // parent or it is empty.
  std::optional<Rectangle> GetAreaToFill() const;
  // Call after maximizing or restoring, with the new bounds set.
  void OnMaximizedChanged();
  // Sets the bounds of a maximized frame from that area. Leaves them alone
  // if there is none.
  void FillParent();

  // ---- Parts on the caption ------------------------------------------------

  // Shows the parts the flags ask for and places them.
  void LayoutCaption();
  // A maximized kChild frame with a host bar: the caption is off the top.
  bool HidesCaption() const;
  // Puts the parts at the ends of the host bar, if they belong there. False
  // (and the parts back on the frame, without bounds) if they don't.
  bool PlaceInMenuBar();
  // Takes the parts back from the host bar, if they are there.
  void LeaveMenuBar();
  // Right to left.
  std::array<CaptionButton *, 2> GetCaptionButtons() const;
  // True if `child` is one of the frame's own parts, not content.
  bool IsCaptionPart(const Control &child) const;
  // What the parts leave of the caption: where the text goes. Relative to
  // the frame's top-left corner.
  Rectangle GetCaptionTextArea() const;

  void ToggleMaximized();
  void OnSystemMenuClosed();
  // Draws its box dark, as while the menu is open.
  void SetSystemBoxHighlighted(bool highlighted);
  // Highlights the system menu's box without opening the menu, and takes all
  // keys until LeaveSystemBox.
  void SelectSystemBox();
  void LeaveSystemBox();
  // Keys while it is selected that way.
  bool OnSystemBoxKey(const Input &input);
  bool FilterSystemMenuInput(const Input &input);
  // The menu bar the system menu is next to: the host's or the frame's own, or
  // for a child frame with neither, that of the nearest frame around it.
  MenuBar *FindMenuBar() const;

  FrameFlags flags_;
  bool active_ = false;
  // What this frame is modal to, and what is modal to it.
  Frame *owner_ = nullptr;
  Frame *blocker_ = nullptr;
  // The move or resize in progress, if any.
  std::unique_ptr<FrameDrag> drag_;
  // Whether it moves an outline instead of the frame, and that outline, once
  // the pointer has moved.
  bool drag_outlined_ = false;
  std::unique_ptr<DragOutline> outline_;

  DoubleClick caption_click_;
  Point caption_press_{0, 0}; // where the last press was (canvas coordinates)

  bool maximized_ = false;
  Point restore_position_{0, 0};
  Size restore_size_{0, 0};
  std::function<void()> on_minimize_;
  std::function<void()> on_close_;
  std::function<void(bool)> on_active_changed_;
  std::function<void()> on_layout_changed_;

  MenuBar *menu_bar_host_ = nullptr;
  bool in_menu_bar_ = false;
  MenuBar *selecting_bar_ = nullptr;

  // Children of this frame, hidden unless their flag is set.
  std::unique_ptr<CaptionButton> minimize_button_;
  std::unique_ptr<CaptionButton> maximize_button_;
  std::unique_ptr<SystemMenuBox> system_box_;

  // Lives in the root while open, not in the frame: it must not be clipped
  // to the frame.
  std::unique_ptr<SystemMenu> system_menu_;
  bool system_menu_with_key_ = false;
  bool box_selected_ = false;
  // The open system menu was opened from there: Escape goes back.
  bool menu_from_box_ = false;
};

} // namespace NC::Winland::Draw::Controls

#endif

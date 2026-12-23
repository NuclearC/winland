#ifndef WINLAND_DRAW_CONTROLS_CONTROL_H_
#define WINLAND_DRAW_CONTROLS_CONTROL_H_

#include "draw/canvas.h"
#include "draw/controls/geometry.h"
#include "draw/controls/input.h"
#include "draw/pointer_shape.h"
#include "draw/surface.h"

#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <type_traits>
#include <utility>
#include <vector>

namespace NC::Winland::Draw::Controls {

// Base class for everything drawable on screen: frames, buttons, etc.
//
// A control owns its geometry and visibility. Changing either, or calling
// RequestRedraw(), marks the control dirty; the request is forwarded to the
// parent so whoever owns the root knows something needs repainting.
//
// Controls form a tree through SetParent. A plain Control draws nothing and
// handles no input, so it can serve as the root holding everything else.
//
// To make a new control, derive from the class that has what it needs:
// Control, FontControl (a font to hand on), TextControl (a text of its own)
// or an existing control. Then override Draw, and OnMotion / OnButton / OnKey
// for the input it wants.
class Control {
public:
  Control() = default;
  Control(Point position, Size size);
  Control(const Control &) = delete;
  Control &operator=(const Control &) = delete;
  // Detaches from the parent and from all children (they become roots).
  virtual ~Control();

  // Draws the control at its own position, then its children, bottom to
  // top. Does nothing when hidden. Clears the dirty flag.
  //
  // Unless it is a root, the control and its children are clipped to its
  // bounds (within its parent's), so parts of a child sticking out of its
  // parent don't show. A parent can narrow that further (GetChildClip), e.g.
  // a frame keeping its content off its border. Input agrees: a child only
  // gets pointer input where it can show.
  void Paint(Canvas &cv);

  // ---- Redraw --------------------------------------------------------------

  // Marks this control (and its ancestors) as needing a repaint. Stops after
  // the first one with a surface: what is drawn there doesn't show in the
  // pixels of the controls above it.
  void RequestRedraw();
  // The same for the control and everything below it, with surfaces or not,
  // e.g. after the theme changed.
  void RequestRedrawAll();
  bool NeedsRedraw() const { return needs_redraw_; }

  // Called whenever anything in the tree needs showing: a redraw, or a
  // surface moving or restacking (which NeedsRedraw on the root doesn't
  // tell). May be called many times before the next frame. Set it on the
  // root.
  void SetOnFrameNeeded(std::function<void()> on_frame_needed) {
    tree_.on_frame_needed = std::move(on_frame_needed);
  }

  // Goes up each time the control starts needing a repaint, and never down.
  // For several canvases showing the same control (e.g. one per output):
  // each remembers the serial it last painted and paints again when it
  // differs, since Paint clears NeedsRedraw after the first.
  std::uint64_t GetRedrawSerial() const { return redraw_serial_; }

  // ---- Geometry ------------------------------------------------------------
  Point GetAbsolutePosition() const;
  Point GetPosition() const { return position_; }
  Size GetSize() const { return size_; }
  void SetPosition(Point position);
  void SetSize(Size size);
  void SetBounds(Point position, Size size);
  void SetBounds(Rectangle const &bounds) {
    SetBounds(TopLeft(bounds), SizeOf(bounds));
  }

  // The area for children, relative to this control's top-left corner: what a
  // maximized child frame fills. The whole control by default.
  virtual Rectangle GetContentArea() const {
    return {0, 0, size_.width, size_.height};
  }

  // The size the control would like to have where there is room for
  // `available`, which may be more than that. Containers that size their
  // content (e.g. ScrollView) ask for it. The size it has by default.
  virtual Size GetPreferredSize(Size /*available*/) const { return size_; }

  // Whether the control keeps itself as big as its parent's content area, e.g.
  // a maximized frame. False by default.
  virtual bool FillsParent() const { return false; }

  // returns the centered position
  Point GetCentered(Control const *child) const;

  // Whether the control sits along the top edge of its frame's client area,
  // above the rest of the content, e.g. a menu bar. The frame then keeps the
  // content below it. False by default.
  virtual bool IsTopBar() const { return false; }

  // True if `p` lies inside the control's rectangle. `p` is in the same
  // coordinates as GetPosition(), i.e. relative to the parent.
  bool Contains(Point p) const;

  // True if `p`, in canvas coordinates, lies inside the control.
  bool HitTest(Point p) const;

  // ---- State ---------------------------------------------------------------

  // Hidden controls don't draw and get no input.
  bool IsVisible() const { return visible_; }
  void SetVisible(bool visible);

  // Disabled controls get no input; it goes to what is underneath.
  bool IsEnabled() const { return enabled_; }
  void SetEnabled(bool enabled);

  // ---- Hierarchy -----------------------------------------------------------

  // Non-owning, both ways. A destroyed control detaches itself from its
  // parent and children, so neither side is left dangling.
  Control *GetParent() const { return parent_; }
  // Moves the control under `parent`, on top of its siblings. nullptr
  // detaches it.
  void SetParent(Control *parent);
  // Bottom to top.
  const std::vector<Control *> &GetChildren() const { return children_; }
  // Moves the control above its siblings, keeping the pointer capture.
  void BringToFront();
  // The root of the tree this control is in (itself if it has no parent).
  Control *GetRoot();
  const Control *GetRoot() const;

  // ---- Input ---------------------------------------------------------------

  // Offers `input` to this control's subtree: first this control's
  // OnPreviewInput, then the children, topmost first (pointer input only to
  // those under the cursor), each passing it down the same way; then this
  // control's own OnInput. Stops at the first control that handles it.
  // Returns whether one did.
  //
  // Call it on the root. While a control holds the pointer capture, pointer
  // input goes straight to it instead.
  //
  // Key input is offered to every control in the same order, so the first
  // one that wants it gets it. Controls that only want keys while they have
  // the focus (e.g. an edit box) check HasFocus.
  //
  // A press drops the keyboard focus unless it lands on the control that
  // has it.
  //
  // Controls must not be destroyed from inside OnInput (or callbacks it
  // runs) while the dispatch is still walking their siblings.
  bool DispatchInput(const Input &input);

  // What the pointer should look like at `p` (canvas coordinates), which is
  // up to the control that has the pointer capture, or else the topmost one
  // there that cares. Call it on the root after dispatching pointer input.
  PointerShape GetPointerShapeAt(Point p) const;

  // Scrolls whatever the control is in, as far as needed for `area` (relative
  // to this control) to show.
  void ScrollIntoView(Rectangle const &area);

  // ---- Keyboard focus ------------------------------------------------------

  // The control that typing is meant for, at most one per tree, e.g. the
  // edit box with the caret.
  //
  // Every frame remembers which of its controls has the focus, or which frame
  // inside it. Only the one in the active frame counts (HasFocus); when
  // another frame is activated, the focus goes to the control that had it
  // there. A control keeps its frame's focus until another one in the same
  // frame takes it, or it is hidden, disabled, moved elsewhere or destroyed.

  // Gives the control the focus within its frame. For a frame, see
  // Frame::Activate.
  void Focus();
  bool HasFocus() const;
  // The control in the whole tree that has the focus, if any.
  const Control *GetFocused() const { return FindFocused(); }
  // Whether the user can move the focus to the control with the keyboard.
  virtual bool TakesFocus() const { return false; }

  // ---- Active windows ------------------------------------------------------

  // Whether the window showing the whole tree is the active one, e.g. the
  // program's window on the desktop. It is by default. Calling it on any
  // control sets it for its whole tree.
  void SetWindowActive(bool active);
  // Whether that window and every frame around the control (or the control
  // itself, if it is one) are active. If not, the control should look
  // inactive: grey captions, no selection, no caret. It keeps its state
  // meanwhile, to show again later.
  bool IsWindowActive() const;

  // ---- Surfaces ------------------------------------------------------------

  // Gives the control (and its children) pixels of their own, e.g. a
  // top-level frame's scene buffer. Its parent's Paint then skips it;
  // PaintSurfaces draws it instead. Null takes the surface away again.
  void SetSurface(std::unique_ptr<Surface> surface);
  Surface *GetSurface() const { return surface_.get(); }

  // Brings every surface in the subtree up to date: draws those whose
  // control needs a redraw, and shows, moves and stacks them all to match
  // the tree (later siblings on top). Moving or raising a control with a
  // surface doesn't redraw it, and surfaces are only restacked when the
  // order may have changed. Call on the root each frame, along with
  // Paint for whatever has no surface.
  void PaintSurfaces();

  // Makes surfaces for controls that need one on demand, e.g. a menu that
  // must show above every window while open. Set it on the root; it is
  // shared by the whole tree.
  using SurfaceFactory = std::function<std::unique_ptr<Surface>()>;
  void SetSurfaceFactory(SurfaceFactory factory) {
    tree_.surface_factory = std::move(factory);
  }
  // A new surface from the root's factory. Null without one (the control
  // then draws into its parent's pixels).
  std::unique_ptr<Surface> CreateSurface() const;

  // Finds the area of the screen (monitor) at a point, or the closest one, both
  // in canvas coordinates: menus opening there stay inside it, and frames there
  // maximize to it. Set it on the root; it is shared by the whole tree.
  using ScreenFinder = std::function<std::optional<Rectangle>(Point)>;
  void SetScreenFinder(ScreenFinder finder) {
    tree_.screen_finder = std::move(finder);
  }
  // The area from the root's finder. Empty without one, or if it finds none:
  // the root is then all there is.
  std::optional<Rectangle> FindScreenAt(Point position) const;

  // ---- Mnemonics -----------------------------------------------------------

  // Whether mnemonics (see MnemonicText) are underlined, for the whole tree
  // (e.g. while Alt is held). Off by default. Calling it on any control sets
  // it for its whole tree, and redraws whatever has a mnemonic.
  void SetShowMnemonics(bool show);
  bool GetShowMnemonics() const { return GetRoot()->tree_.show_mnemonics; }

protected:
  // Draws the control itself (not its children) into the rectangle given by
  // GetAbsoluteBounds(). Draws nothing by default.
  virtual void Draw(Canvas & /*cv*/) {}
  // The control's rectangle in canvas coordinates.
  Rectangle GetAbsoluteBounds() const {
    return MakeRect(GetAbsolutePosition(), size_);
  }
  // From canvas coordinates to ones relative to the control, and back.
  Point ToLocal(Point p) const { return p - GetAbsolutePosition(); }
  Rectangle ToCanvas(Rectangle const &area) const {
    return Offset(area, GetAbsolutePosition());
  }

  // For setters of what shows: puts `value` in `member`, and requests a redraw
  // if that changes it. Returns whether it did.
  template <typename T>
  bool SetAndRedraw(T &member, std::type_identity_t<T> value) {
    if (member == value) {
      return false;
    }
    member = std::move(value);
    RequestRedraw();
    return true;
  }

  // The area (canvas coordinates) `child` may draw and get pointer input in,
  // if smaller than this control's own bounds. No further limit by default.
  // Doesn't apply to children with a surface of their own when drawing.
  virtual std::optional<Rectangle>
  GetChildClip(const Control & /*child*/) const {
    return std::nullopt;
  }

  // The area (canvas coordinates) that the controls around this one let it show
  // in. None if nothing limits it, e.g. for a window with a surface.
  std::optional<Rectangle> GetVisibleArea() const;

  // Handles input that reached this control. Return true to stop it from
  // propagating further. Passes it to the handler for its type by default;
  // override those instead, unless all input is treated alike.
  virtual bool OnInput(const Input &input);

  // Handle one type of input each, as OnInput does. Ignore it by default.
  virtual bool OnMotion(const Input & /*input*/) { return false; }
  virtual bool OnButton(const Input & /*input*/) { return false; }
  virtual bool OnKey(const Input & /*input*/) { return false; }
  virtual bool OnScroll(const Input & /*input*/) { return false; }

  // Sees input on its way down, before any child does, so a control can
  // react to input its children will handle (e.g. a frame activating on any
  // click inside it). Return true to stop it there. Ignores everything by
  // default. Not called for input routed by the pointer capture.
  virtual bool OnPreviewInput(const Input & /*input*/) { return false; }

  // What the pointer should look like over the control, at `cursor` (canvas
  // coordinates). None, the default, leaves it to the parent or whatever is
  // behind; an arrow if no one cares. Controls that cover others should
  // return a shape.
  virtual std::optional<PointerShape> GetPointerShape(Point /*cursor*/) const {
    return std::nullopt;
  }

  // Sends all pointer input to this control until released, wherever the
  // pointer goes (e.g. a pressed button tracking the release).
  void CapturePointer();
  void ReleasePointer();
  bool HasPointerCapture() const;

  // Called when the capture is taken away rather than released: another
  // control captured, or this one was hidden, disabled or moved to another
  // tree.
  virtual void OnCaptureLost() {}

  // Sends every key to this control's OnInput until released, before any other
  // control sees it and wherever the focus is, e.g. while moving along a menu
  // bar.
  void CaptureKeys();
  void ReleaseKeys();
  // Called when that is taken away rather than released: on a press of a
  // mouse button anywhere, or as with OnCaptureLost.
  virtual void OnKeyCaptureLost() {}

  // True for the release of an Alt key that was pressed on its own, with no
  // other key or button meanwhile: that goes to the menu bar.
  bool IsAltTap(const Input &input) const;

  // Makes the control remember a focus of its own for what is in it, as
  // frames do. The root always does. Call it in the constructor.
  void MakeFocusScope() { focus_scope_ = true; }
  // Whether the focus is, or would be, on a control directly in this scope,
  // and not in another one inside it.
  bool IsFocusedScope() const;
  // Moves this scope's focus to the next control that takes it (+1), or the
  // previous one (-1), wrapping around. False if there is none.
  bool MoveFocus(int direction);
  // For this scope's OnKey: does that for Tab, Shift+Tab and the arrow keys.
  // True if it used the key.
  bool MoveFocusWithKey(const Input &input);
  // Called when the control got or lost the keyboard focus, also because its
  // window became active or inactive.
  virtual void OnFocusChanged(bool /*has_focus*/) {}

  // Whether the control lets what is in it be active. For windows inside the
  // tree (Frame); they call NotifyWindowActiveChanged after it changed.
  virtual bool ActivatesContent() const { return true; }
  // Tells this control and everything below it that IsWindowActive changed,
  // unless it didn't, as a window further out is inactive anyway.
  void NotifyWindowActiveChanged();
  // Called when IsWindowActive changed. Redraw if it shows.
  virtual void OnWindowActiveChanged() {}

  // Called after the size changed, e.g. to lay out children.
  virtual void OnResized() {}

  // Called after SetVisible changed whether the control is shown.
  virtual void OnVisibilityChanged() {}

  // Called after the parent's content area may have changed size (and after
  // the parent's own OnResized), e.g. to keep filling it.
  virtual void OnParentResized() {}
  // Calls OnParentResized on every child. SetSize does it by itself; for
  // controls whose content area changes in other ways.
  void NotifyChildrenResized();

  // Tells the parent that GetPreferredSize may return something else now.
  void NotifyPreferredSizeChanged();
  // Called when a child did that.
  virtual void OnChildPreferredSizeChanged() {}

  // Called by ScrollIntoView for something inside this control, with its area in
  // canvas coordinates. For controls that scroll.
  virtual void OnShowArea(Rectangle const & /*area*/) {}

  // Called after a child moved, changed size, was shown or hidden, or came or
  // went (with SetParent; not when it is destroyed).
  virtual void OnChildBoundsChanged(const Control & /*child*/) {}

  // Called when the tree's mnemonics start or stop being shown.
  virtual void OnShowMnemonicsChanged() {}

private:
  // What the controls of a tree share. Every control has one, but only the
  // root's is used.
  struct TreeState {
    // The control holding the pointer capture.
    Control *pointer_capture = nullptr;
    // The control all keys go to.
    Control *key_capture = nullptr;
    // Since Alt was last pressed, nothing else was.
    bool alt_alone = false;
    bool window_active = true;
    bool show_mnemonics = false;
    // Surfaces were added, or their order may have changed.
    bool restack_needed = true;
    SurfaceFactory surface_factory;
    ScreenFinder screen_finder;
    std::function<void()> on_frame_needed;
  };

  // Calls OnShowMnemonicsChanged on every control in the subtree.
  void NotifyShowMnemonicsChanged();
  // Calls OnWindowActiveChanged on every control in the subtree.
  void CallOnWindowActiveChanged();
  // True if `c` is this control or one of its descendants.
  bool IsInSubtree(const Control *c) const;
  // For the root: keeps track of alt_alone, and lets a press end the key
  // capture.
  void TrackInput(const Input &input);
  // Takes the captures away if this control or a descendant holds them.
  void DropCaptureInSubtree();
  // Makes the scope around this control forget its focus, if that is this
  // control or a descendant. Scopes further in keep theirs.
  void DropFocusInSubtree();
  // The scope this control is in; null for the root.
  Control *GetFocusScope() const;
  // The innermost scope the focus is in, following it from this scope.
  const Control *FollowFocus() const;
  // The control that has the focus in this scope or one inside it. Doesn't
  // check whether this scope is active.
  Control *FindFocusedInside() const;
  // The one control in the tree with HasFocus, if any.
  Control *FindFocused() const;
  // Tells the controls, if FindFocused isn't `before` any more.
  void NotifyFocusMoved(Control *before) const;
  // Adds the controls below this one that the focus can move to, in order,
  // without those in scopes of their own.
  void CollectFocusable(std::vector<Control *> &out) const;

  // PaintSurfaces for this control and the ones below it.
  void PaintSurfaceTree(bool ancestors_visible, bool restack);
  // The same for this control's own surface; `shown` is whether the control
  // and all its ancestors are visible.
  void UpdateSurface(bool shown, bool restack);
  // Draws the control into its surface.
  void PaintSurface();
  // Calls the parent's OnChildBoundsChanged.
  void NotifyBoundsChanged();
  // Tells the root's SetOnFrameNeeded callback.
  void RequestFrame();
  // Has the next PaintSurfaces restack all surfaces.
  void RequestRestack();
  // GetPointerShapeAt for this subtree, without the capture.
  std::optional<PointerShape> FindPointerShape(Point p) const;
  // True if pointer input at `p` (canvas coordinates) can go to `child`.
  bool ReachesChild(const Control &child, Point p) const;

  Control *parent_ = nullptr;
  std::vector<Control *> children_;
  TreeState tree_;

  bool focus_scope_ = false;
  // Only used by scopes, and the root: the control with the focus, or the
  // scope inside this one that has it.
  Control *focus_ = nullptr;

  Point position_{0, 0};
  Size size_{0, 0};
  bool visible_ = true;
  bool enabled_ = true;
  bool needs_redraw_ = true;
  std::uint64_t redraw_serial_ = 0;

  std::unique_ptr<Surface> surface_;
};

} // namespace NC::Winland::Draw::Controls

#endif

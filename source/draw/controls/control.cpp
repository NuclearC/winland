#include "control.h"

#include <algorithm>
#include <optional>
#include <utility>

namespace NC::Winland::Draw::Controls {

namespace {

// Which way a key moves the focus: +1 to the next control, -1 to the previous
// one, 0 for other keys.
int GetFocusDirection(Key key, std::uint32_t modifiers) {
  if (modifiers & KeyModifier::kShortcut) {
    return 0;
  }
  const bool shift = modifiers & KeyModifier::kShift;
  switch (key) {
  case Key::kTab:
    return shift ? -1 : 1;
  case Key::kRight:
  case Key::kDown:
    return shift ? 0 : 1;
  case Key::kLeft:
  case Key::kUp:
    return shift ? 0 : -1;
  default:
    return 0;
  }
}

} // namespace

Control::Control(Point position, Size size)
    : position_(position), size_(size) {}

Control::~Control() {
  DropCaptureInSubtree();
  DropFocusInSubtree();
  if (parent_) {
    std::erase(parent_->children_, this);
  }
  for (Control *child : children_) {
    child->parent_ = nullptr;
  }
}

void Control::Paint(Canvas &cv) {
  needs_redraw_ = false;
  if (!visible_) {
    return;
  }

  // Nothing a control draws, itself or through its children, leaves its
  // bounds. A root stands for the whole canvas and doesn't clip.
  std::optional<Canvas::ClipScope> clip;
  if (parent_) {
    clip.emplace(cv, GetAbsoluteBounds());
    if (cv.IsClipEmpty()) {
      return; // scrolled away / outside its parent: nothing would show
    }
  }

  Draw(cv);
  for (Control *child : children_) {
    if (child->surface_) {
      continue; // draws into its own surface, in PaintSurfaces
    }
    std::optional<Canvas::ClipScope> child_clip;
    if (const auto area = GetChildClip(*child)) {
      child_clip.emplace(cv, *area);
    }
    child->Paint(cv);
  }
}

std::optional<Rectangle> Control::GetVisibleArea() const {
  // The same limits as in Paint.
  std::optional<Rectangle> visible;
  const auto limit = [&visible](Rectangle const &area) {
    visible = visible ? Intersect(*visible, area) : area;
  };
  for (const Control *c = this; c->parent_ && !c->surface_; c = c->parent_) {
    if (const auto area = c->parent_->GetChildClip(*c)) {
      limit(*area);
    }
    if (c->parent_->parent_) {
      limit(c->parent_->GetAbsoluteBounds());
    }
  }
  return visible;
}

// ---- Surfaces --------------------------------------------------------------

void Control::SetSurface(std::unique_ptr<Surface> surface) {
  surface_ = std::move(surface);
  RequestRestack(); // a new surface starts on top of the others
  // The parent's pixels gain or lose this control either way.
  if (parent_) {
    parent_->RequestRedraw();
  }
  needs_redraw_ = false; // so the request reaches the parent
  RequestRedraw();
}

void Control::PaintSurfaces() {
  PaintSurfaceTree(true, std::exchange(tree_.restack_needed, false));
}

void Control::RequestFrame() {
  if (const Control *root = GetRoot(); root->tree_.on_frame_needed) {
    root->tree_.on_frame_needed();
  }
}

void Control::RequestRestack() {
  GetRoot()->tree_.restack_needed = true;
  RequestFrame();
}

void Control::PaintSurfaceTree(bool ancestors_visible, bool restack) {
  const bool shown = ancestors_visible && visible_;
  if (surface_) {
    UpdateSurface(shown, restack);
  }
  for (Control *child : children_) {
    child->PaintSurfaceTree(shown, restack);
  }
}

void Control::UpdateSurface(bool shown, bool restack) {
  const bool has_area = size_.width > 0 && size_.height > 0;
  surface_->SetVisible(shown && has_area);
  // Visiting surfaces bottom to top and raising each puts them in tree
  // order; hidden ones too, for when they show. Only when needed: with
  // several surfaces every raise is a real change, which the scene answers
  // by rendering again.
  if (restack) {
    surface_->RaiseToTop();
  }
  if (!shown || !has_area) {
    return;
  }
  // Cheap when nothing changed: the scene ignores a repeated position.
  const Point abs = GetAbsolutePosition();
  surface_->SetPosition(abs.x, abs.y);
  if (needs_redraw_) {
    PaintSurface();
  }
}

void Control::PaintSurface() {
  const Surface::Pixels pixels = surface_->Map(size_.width, size_.height);
  if (!pixels.data) {
    return;
  }
  const Point abs = GetAbsolutePosition();
  Canvas cv(pixels.data, size_.width, size_.height, pixels.stride);
  cv.SetOrigin(abs.x, abs.y); // draw as if on the whole screen
  cv.Clear();
  Paint(cv);
  surface_->Commit();
}

std::unique_ptr<Surface> Control::CreateSurface() const {
  const SurfaceFactory &factory = GetRoot()->tree_.surface_factory;
  return factory ? factory() : nullptr;
}

std::optional<Rectangle> Control::FindScreenAt(Point position) const {
  const ScreenFinder &finder = GetRoot()->tree_.screen_finder;
  return finder ? finder(position) : std::nullopt;
}

// ---- Hierarchy -------------------------------------------------------------

Control *Control::GetRoot() {
  Control *c = this;
  while (c->parent_) {
    c = c->parent_;
  }
  return c;
}

const Control *Control::GetRoot() const {
  return const_cast<Control *>(this)->GetRoot();
}

bool Control::IsInSubtree(const Control *c) const {
  for (; c; c = c->parent_) {
    if (c == this) {
      return true;
    }
  }
  return false;
}

void Control::SetParent(Control *parent) {
  if (parent == parent_) {
    return;
  }
  // Attaching a control under itself would make a cycle.
  if (parent && IsInSubtree(parent)) {
    return;
  }
  // The capture lives on the root, which is about to change.
  DropCaptureInSubtree();
  DropFocusInSubtree();

  if (parent_) {
    std::erase(parent_->children_, this);
    parent_->RequestRedraw();
  }
  if (!focus_scope_) {
    focus_ = nullptr; // from when it was a root
  }
  Control *const old_parent = std::exchange(parent_, parent);
  if (parent_) {
    parent_->children_.push_back(this);
  }
  RequestRestack();
  needs_redraw_ = false; // so the request below reaches the new parent
  RequestRedraw();
  if (old_parent) {
    old_parent->OnChildBoundsChanged(*this);
  }
  NotifyBoundsChanged();
}

void Control::BringToFront() {
  if (!parent_ || parent_->children_.back() == this) {
    return;
  }
  // Not via SetParent: that would take the pointer capture away.
  std::erase(parent_->children_, this);
  parent_->children_.push_back(this);
  RequestRestack();
  // A surface is just restacked; its pixels stay the same.
  if (!surface_) {
    RequestRedraw();
  }
}

// ---- Input -----------------------------------------------------------------

bool Control::HitTest(Point p) const {
  return Controls::Contains(GetAbsoluteBounds(), p);
}

bool Control::ReachesChild(const Control &child, Point p) const {
  if (!child.HitTest(p)) {
    return false;
  }
  const auto area = GetChildClip(child);
  return !area || Controls::Contains(*area, p);
}

void Control::TrackInput(const Input &input) {
  if (input.IsPress()) {
    tree_.alt_alone = false;
    if (Control *holder = std::exchange(tree_.key_capture, nullptr)) {
      holder->OnKeyCaptureLost();
    }
  } else if (input.IsKeyPress()) {
    tree_.alt_alone = input.IsAltKey();
  }
}

bool Control::DispatchInput(const Input &input) {
  if (!parent_) {
    TrackInput(input);
    if (input.type == InputType::kKey && tree_.key_capture) {
      return tree_.key_capture->OnInput(input);
    }
  }

  // Pointer capture overrides the walk. Only the root holds one.
  if (input.IsPointer() && !parent_ && tree_.pointer_capture) {
    return tree_.pointer_capture->OnInput(input);
  }

  if (!visible_ || !enabled_) {
    return false;
  }

  // Ancestors see the input before their children do.
  if (OnPreviewInput(input)) {
    return true;
  }

  // Topmost child first. Indexed, so a handler adding children can't
  // invalidate the walk.
  for (size_t i = children_.size(); i-- > 0;) {
    if (i >= children_.size()) {
      continue; // a handler removed some children
    }
    Control *child = children_[i];
    if (input.IsPointer() && !ReachesChild(*child, input.cursor)) {
      continue;
    }
    if (child->DispatchInput(input)) {
      return true;
    }
  }
  return OnInput(input);
}

bool Control::OnInput(const Input &input) {
  switch (input.type) {
  case InputType::kMotion:
    return OnMotion(input);
  case InputType::kButton:
    return OnButton(input);
  case InputType::kKey:
    return OnKey(input);
  case InputType::kScroll:
    return OnScroll(input);
  }
  return false;
}

// ---- Pointer shape ---------------------------------------------------------

PointerShape Control::GetPointerShapeAt(Point p) const {
  const Control *captor = GetRoot()->tree_.pointer_capture;
  const auto shape = captor ? captor->GetPointerShape(p) : FindPointerShape(p);
  return shape.value_or(PointerShape::kArrow);
}

std::optional<PointerShape> Control::FindPointerShape(Point p) const {
  // The same way DispatchInput goes.
  if (!visible_ || !enabled_) {
    return std::nullopt;
  }
  for (size_t i = children_.size(); i-- > 0;) {
    if (!ReachesChild(*children_[i], p)) {
      continue;
    }
    if (const auto shape = children_[i]->FindPointerShape(p)) {
      return shape;
    }
  }
  return GetPointerShape(p);
}

// ---- Pointer capture -------------------------------------------------------

void Control::CapturePointer() {
  Control *root = GetRoot();
  Control *previous = std::exchange(root->tree_.pointer_capture, this);
  if (previous && previous != this) {
    previous->OnCaptureLost();
  }
}

void Control::ReleasePointer() {
  Control *root = GetRoot();
  if (root->tree_.pointer_capture == this) {
    root->tree_.pointer_capture = nullptr;
  }
}

bool Control::HasPointerCapture() const {
  return GetRoot()->tree_.pointer_capture == this;
}

void Control::CaptureKeys() {
  Control *previous = std::exchange(GetRoot()->tree_.key_capture, this);
  if (previous && previous != this) {
    previous->OnKeyCaptureLost();
  }
}

void Control::ReleaseKeys() {
  Control *root = GetRoot();
  if (root->tree_.key_capture == this) {
    root->tree_.key_capture = nullptr;
  }
}

bool Control::IsAltTap(const Input &input) const {
  return input.IsAltKey() && !input.args.key.pressed &&
         GetRoot()->tree_.alt_alone;
}

void Control::DropCaptureInSubtree() {
  Control *root = GetRoot();
  Control *keys = root->tree_.key_capture;
  if (keys && IsInSubtree(keys)) {
    root->tree_.key_capture = nullptr;
    keys->OnKeyCaptureLost();
  }
  Control *holder = root->tree_.pointer_capture;
  if (holder && IsInSubtree(holder)) {
    root->tree_.pointer_capture = nullptr;
    holder->OnCaptureLost();
  }
}

void Control::ScrollIntoView(Rectangle const &area) {
  for (Control *c = parent_; c; c = c->parent_) {
    // Worked out again each time: scrolling moves this control.
    c->OnShowArea(Offset(area, GetAbsolutePosition()));
  }
}

// ---- Keyboard focus --------------------------------------------------------

void Control::Focus() {
  Control *scope = GetFocusScope();
  if (!scope || scope->focus_ == this) {
    return;
  }
  Control *before = FindFocused();
  scope->focus_ = this;
  NotifyFocusMoved(before);
}

bool Control::HasFocus() const { return FindFocused() == this; }

void Control::DropFocusInSubtree() {
  Control *scope = GetFocusScope();
  if (!scope || !scope->focus_ || !IsInSubtree(scope->focus_)) {
    return;
  }
  Control *before = FindFocused();
  scope->focus_ = nullptr;
  NotifyFocusMoved(before);
}

Control *Control::GetFocusScope() const {
  Control *scope = parent_;
  while (scope && scope->parent_ && !scope->focus_scope_) {
    scope = scope->parent_;
  }
  return scope;
}

const Control *Control::FollowFocus() const {
  const Control *scope = this;
  while (scope->focus_ && scope->focus_->focus_scope_ &&
         scope->focus_->ActivatesContent()) {
    scope = scope->focus_;
  }
  return scope;
}

Control *Control::FindFocusedInside() const {
  Control *focus = FollowFocus()->focus_;
  // A scope here is an inactive one: what is in it doesn't count.
  return focus && !focus->focus_scope_ ? focus : nullptr;
}

Control *Control::FindFocused() const {
  const Control *root = GetRoot();
  return root->IsWindowActive() ? root->FindFocusedInside() : nullptr;
}

void Control::NotifyFocusMoved(Control *before) const {
  Control *after = FindFocused();
  if (after == before) {
    return;
  }
  if (before) {
    before->OnFocusChanged(false);
  }
  if (after) {
    after->OnFocusChanged(true);
  }
}

bool Control::IsFocusedScope() const {
  const Control *root = GetRoot();
  return root->IsWindowActive() && root->FollowFocus() == this;
}

bool Control::MoveFocus(int direction) {
  std::vector<Control *> controls;
  CollectFocusable(controls);
  if (controls.empty()) {
    return false;
  }
  const int count = static_cast<int>(controls.size());
  const auto it = std::ranges::find(controls, focus_);
  int index = direction > 0 ? 0 : count - 1; // if none has it yet
  if (it != controls.end()) {
    index = static_cast<int>(it - controls.begin());
    index = (index + direction + count) % count;
  }
  Control *next = controls[static_cast<size_t>(index)];
  next->Focus();
  next->ScrollIntoView(MakeRect(Point{0, 0}, next->GetSize()));
  return true;
}

bool Control::MoveFocusWithKey(const Input &input) {
  if (!input.IsKeyPress()) {
    return false;
  }
  const int direction =
      GetFocusDirection(input.GetKey(), input.args.key.modifiers);
  return direction != 0 && IsFocusedScope() && MoveFocus(direction);
}

void Control::CollectFocusable(std::vector<Control *> &out) const {
  for (Control *child : children_) {
    if (!child->visible_ || !child->enabled_ || child->focus_scope_) {
      continue;
    }
    if (child->TakesFocus()) {
      out.push_back(child);
    }
    child->CollectFocusable(out);
  }
}

// ---- Active windows --------------------------------------------------------

void Control::SetWindowActive(bool active) {
  Control *root = GetRoot();
  if (active != root->tree_.window_active) {
    root->tree_.window_active = active;
    root->tree_.alt_alone = false;
    root->NotifyWindowActiveChanged();
  }
}

bool Control::IsWindowActive() const {
  for (const Control *c = this; c; c = c->parent_) {
    if (!c->ActivatesContent()) {
      return false;
    }
  }
  return GetRoot()->tree_.window_active;
}

void Control::NotifyWindowActiveChanged() {
  if (parent_ && !parent_->IsWindowActive()) {
    return;
  }
  CallOnWindowActiveChanged();
  if (focus_scope_ || !parent_) {
    if (Control *holder = FindFocusedInside()) {
      holder->OnFocusChanged(holder->HasFocus());
    }
  }
}

void Control::CallOnWindowActiveChanged() {
  OnWindowActiveChanged();
  // Indexed, so a handler changing the children can't invalidate the walk.
  for (size_t i = 0; i < children_.size(); ++i) {
    // Nothing changes inside a frame that is inactive itself.
    if (children_[i]->ActivatesContent()) {
      children_[i]->CallOnWindowActiveChanged();
    }
  }
}

// ---- Redraw ----------------------------------------------------------------

void Control::RequestRedraw() {
  RequestFrame();
  // Walk up until an ancestor that already knows; it has told its own
  // parents already. Stop at a control with a surface: its parent's pixels
  // don't include it.
  for (Control *c = this; c && !c->needs_redraw_; c = c->parent_) {
    c->needs_redraw_ = true;
    ++c->redraw_serial_;
    if (c->surface_) {
      break;
    }
  }
}

void Control::RequestRedrawAll() {
  RequestRedraw();
  for (Control *child : children_) {
    child->RequestRedrawAll();
  }
}

// ---- Geometry --------------------------------------------------------------

Point Control::GetCentered(Control const *child) const {
  const Size inner = child->GetSize();
  return MakePoint(size_.width / 2 - inner.width / 2,
                   size_.height / 2 - inner.height / 2);
}

Point Control::GetAbsolutePosition() const {
  return parent_ ? parent_->GetAbsolutePosition() + position_ : position_;
}

void Control::SetPosition(Point position) {
  if (position == position_) {
    return;
  }
  position_ = position;
  // A surface just moves; its pixels stay the same.
  if (surface_) {
    RequestFrame();
  } else {
    RequestRedraw();
  }
  NotifyBoundsChanged();
}

void Control::SetSize(Size size) {
  if (size == size_) {
    return;
  }
  size_ = size;
  OnResized();
  NotifyChildrenResized();
  RequestRedraw();
  NotifyBoundsChanged();
}

void Control::NotifyBoundsChanged() {
  if (parent_) {
    parent_->OnChildBoundsChanged(*this);
  }
}

void Control::NotifyChildrenResized() {
  // Indexed, so a handler changing the children can't invalidate the walk.
  for (size_t i = 0; i < children_.size(); ++i) {
    children_[i]->OnParentResized();
  }
}

void Control::NotifyPreferredSizeChanged() {
  if (parent_) {
    parent_->OnChildPreferredSizeChanged();
  }
}

void Control::SetBounds(Point position, Size size) {
  SetPosition(position);
  SetSize(size);
}

bool Control::Contains(Point p) const {
  return Controls::Contains(MakeRect(position_, size_), p);
}

// ---- State -----------------------------------------------------------------

void Control::SetVisible(bool visible) {
  if (visible == visible_) {
    return;
  }
  visible_ = visible;
  if (!visible_) {
    DropCaptureInSubtree();
    DropFocusInSubtree();
  }
  RequestRedraw();
  NotifyBoundsChanged();
  OnVisibilityChanged();
}

void Control::SetEnabled(bool enabled) {
  if (enabled == enabled_) {
    return;
  }
  enabled_ = enabled;
  if (!enabled_) {
    DropCaptureInSubtree();
    DropFocusInSubtree();
  }
  RequestRedraw();
}

// ---- Mnemonics -------------------------------------------------------------

void Control::SetShowMnemonics(bool show) {
  Control *root = GetRoot();
  if (show == root->tree_.show_mnemonics) {
    return;
  }
  root->tree_.show_mnemonics = show;
  root->NotifyShowMnemonicsChanged();
}

void Control::NotifyShowMnemonicsChanged() {
  OnShowMnemonicsChanged();
  for (Control *child : children_) {
    child->NotifyShowMnemonicsChanged();
  }
}

} // namespace NC::Winland::Draw::Controls

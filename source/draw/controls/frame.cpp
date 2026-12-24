#include "frame.h"

#include "draw/controls/frame/caption_button.h"
#include "draw/controls/frame/drag_outline.h"
#include "draw/controls/frame/frame_drag.h"
#include "draw/controls/frame/frame_painter.h"
#include "draw/controls/frame/system_menu.h"
#include "draw/controls/frame/system_menu_box.h"
#include "draw/controls/menu_bar.h"
#include "draw/theme.h"

#include <algorithm>
#include <cstdint>

namespace NC::Winland::Draw::Controls {
namespace {

// How far (pixels) the pointer may move between the presses of a double click.
constexpr int kDoubleClickDistance = 4;

} // namespace

Frame::Frame(FrameFlags flags)
    : flags_(flags), minimize_button_(std::make_unique<CaptionButton>(
                         CaptionButton::Glyph::kMinimize)),
      maximize_button_(
          std::make_unique<CaptionButton>(CaptionButton::Glyph::kMaximize)),
      system_box_(std::make_unique<SystemMenuBox>(*this)),
      system_menu_(std::make_unique<SystemMenu>(*this)) {
  MakeFocusScope();
  minimize_button_->SetParent(this);
  maximize_button_->SetParent(this);
  system_box_->SetParent(this);

  minimize_button_->SetOnClick(std::bind_front(&Frame::RequestMinimize, this));
  maximize_button_->SetOnClick(std::bind_front(&Frame::ToggleMaximized, this));
  system_menu_->SetOnClose(std::bind_front(&Frame::OnSystemMenuClosed, this));
  system_menu_->SetInputFilter(
      std::bind_front(&Frame::FilterSystemMenuInput, this));

  LayoutCaption();
}

Frame::~Frame() {
  SetModalOwner(nullptr);
  if (blocker_) {
    blocker_->owner_ = nullptr;
  }
  // The parts then go with the frame, detaching themselves from the bar.
  if (in_menu_bar_) {
    menu_bar_host_->SetReservedEnds(0, 0);
  }
  if (selecting_bar_) {
    selecting_bar_->ForgetFrame(*this);
  }
}

// ---- State -----------------------------------------------------------------

void Frame::SetFlags(FrameFlags flags) {
  if (flags == flags_) {
    return;
  }
  flags_ = flags;
  LeaveSystemBox(); // it may not be for this frame anymore
  if (maximized_) {
    FillParent();
  }
  LayoutCaption();
  RequestRedraw();
  NotifyLayoutChanged(); // the border, and so the client area, may change
  NotifyChildrenResized();
}

void Frame::SetActive(bool active) {
  if (active == active_) {
    return;
  }
  active_ = active;
  NotifyWindowActiveChanged(); // redraws it
  if (on_active_changed_) {
    on_active_changed_(active_);
  }
}

std::vector<Frame *> Frame::GetSiblingFrames() const {
  std::vector<Frame *> frames;
  if (const Control *parent = GetParent()) {
    for (Control *sibling : parent->GetChildren()) {
      auto *frame = dynamic_cast<Frame *>(sibling);
      if (frame && frame != this) {
        frames.push_back(frame);
      }
    }
  }
  return frames;
}

void Frame::SetModalOwner(Frame *owner) {
  if (owner_) {
    // What was modal to this one is now to the owner.
    owner_->blocker_ = blocker_;
    if (blocker_) {
      blocker_->owner_ = owner_;
    }
    owner_ = blocker_ = nullptr;
  }
  if (!owner) {
    return;
  }
  while (owner->blocker_) {
    owner = owner->blocker_;
  }
  for (const Frame *frame = owner; frame; frame = frame->owner_) {
    if (frame == this) {
      return; // the owner is modal to this one, or is this one
    }
  }
  owner->EndDrag();
  owner_ = owner;
  owner->blocker_ = this;
}

void Frame::RaiseOwners() {
  if (owner_) {
    owner_->RaiseOwners();
    owner_->BringToFront();
  }
}

void Frame::Activate() {
  if (blocker_) {
    blocker_->Activate();
    return;
  }
  bool sibling_in_bar = false;
  for (Frame *frame : GetSiblingFrames()) {
    frame->SetActive(false);
    sibling_in_bar = sibling_in_bar || IsInSameMenuBar(*frame);
  }
  SetActive(true);
  Focus(); // in the frame around it, or the root
  RaiseOwners();
  BringToFront();
  // While one child is maximized, whichever is active is.
  if (sibling_in_bar && flags_.HasAny(FrameFlag::kChild) &&
      flags_.HasAny(FrameFlag::kMaximizeBox)) {
    Maximize();
  }
}

// ---- Child frames ----------------------------------------------------------

void Frame::SetMenuBarHost(MenuBar *bar) {
  if (bar == menu_bar_host_) {
    return;
  }
  LeaveMenuBar();
  if (selecting_bar_) {
    selecting_bar_->ForgetFrame(*this);
    SetSelectingBar(nullptr);
  }
  menu_bar_host_ = bar;
  if (maximized_) {
    FillParent(); // the caption may go off the top, or come back
  }
  LayoutCaption();
  NotifyLayoutChanged();
}

bool Frame::HidesCaption() const {
  return maximized_ && menu_bar_host_ && flags_.HasAny(FrameFlag::kChild);
}

bool Frame::PlaceInMenuBar() {
  if (!HidesCaption() || !IsVisible()) {
    LeaveMenuBar();
    return false;
  }
  if (!in_menu_bar_) {
    // The bar has room for one frame's parts: restore whoever has it.
    for (Frame *frame : GetSiblingFrames()) {
      if (IsInSameMenuBar(*frame)) {
        frame->Restore();
      }
    }
  }
  in_menu_bar_ = true;

  MenuBar &bar = *menu_bar_host_;
  const int height = bar.GetTitleHeight();
  system_box_->SetParent(&bar);
  // A square with the line on its right, as on the caption.
  system_box_->SetBounds({0, 0}, MakeSize(height + 1, height));
  const int left = system_box_->IsVisible() ? height + 1 : 0;

  // Their outlines on the line under the bar, on each other, and over the
  // top and right edges, as on the caption.
  const int size = height + 2;
  int right = 0;
  for (CaptionButton *button : GetCaptionButtons()) {
    button->SetParent(&bar);
    if (button->IsVisible()) {
      right += size - 1;
      button->SetBounds(MakePoint(bar.GetSize().width - right, -1),
                        MakeSize(size, size));
    }
  }
  bar.SetReservedEnds(left, right);
  return true;
}

void Frame::LeaveMenuBar() {
  if (!in_menu_bar_) {
    return;
  }
  in_menu_bar_ = false;
  system_box_->SetParent(this);
  for (CaptionButton *button : GetCaptionButtons()) {
    button->SetParent(this);
  }
  menu_bar_host_->SetReservedEnds(0, 0);
}

// ---- What the user can do --------------------------------------------------

bool Frame::CanMove() const {
  return flags_.HasAny(FrameFlag::kMovable) && !maximized_ && !blocker_;
}

bool Frame::CanResize() const {
  return flags_.HasAny(FrameFlag::kResizable) && !maximized_ && !blocker_;
}

bool Frame::CanMinimize() const {
  return flags_.HasAny(FrameFlag::kMinimizeBox) && on_minimize_ && !blocker_;
}

bool Frame::CanMaximize() const {
  return flags_.HasAny(FrameFlag::kMaximizeBox) && !maximized_;
}

void Frame::RequestMinimize() {
  if (on_minimize_) {
    on_minimize_();
  }
}

void Frame::RequestClose() {
  if (blocker_) {
    Activate(); // that has to be closed first
  } else if (on_close_) {
    on_close_();
  }
}

// ---- Caption ---------------------------------------------------------------

std::array<CaptionButton *, 2> Frame::GetCaptionButtons() const {
  return {maximize_button_.get(), minimize_button_.get()};
}

bool Frame::IsCaptionPart(const Control &child) const {
  return &child == minimize_button_.get() || &child == maximize_button_.get() ||
         &child == system_box_.get();
}

void Frame::LayoutCaption() {
  // A maximized child keeps only restore (Minimize stays in the system menu).
  minimize_button_->SetVisible(
      flags_.HasAny(FrameFlag::kMinimizeBox) &&
      !(maximized_ && flags_.HasAny(FrameFlag::kChild)));
  maximize_button_->SetVisible(flags_.HasAny(FrameFlag::kMaximizeBox));
  maximize_button_->SetGlyph(maximized_ ? CaptionButton::Glyph::kRestore
                                        : CaptionButton::Glyph::kMaximize);

  const bool has_menu = flags_.HasAny(FrameFlag::kMenu);
  system_box_->SetVisible(has_menu);
  if (!has_menu) {
    system_menu_->Close();
  }

  if (PlaceInMenuBar()) {
    return;
  }

  const FrameMetrics metrics = GetMetrics();
  system_box_->SetBounds(metrics.GetSystemBox());

  int index = 0;
  for (CaptionButton *button : GetCaptionButtons()) {
    if (button->IsVisible()) {
      button->SetBounds(metrics.GetCaptionButton(index++));
    }
  }
}

Rectangle Frame::GetCaptionTextArea() const {
  const Rectangle caption = GetMetrics().GetCaption();
  const int left =
      system_box_->IsVisible() ? FrameMetrics::kCaptionPartWidth : 0;
  int right = 0;
  for (const CaptionButton *button : GetCaptionButtons()) {
    if (button->IsVisible()) {
      right += FrameMetrics::kCaptionPartWidth;
    }
  }
  return MakeRect(caption.x + left, caption.y, caption.width - left - right,
                  caption.height);
}

// ---- System menu -----------------------------------------------------------

Menu &Frame::GetSystemMenu() { return *system_menu_; }

bool Frame::OpenSystemMenu(bool with_key) {
  if (!flags_.HasAny(FrameFlag::kMenu)) {
    return false;
  }
  system_menu_->UpdateItems();
  system_menu_->SetFont(GetFont());

  Point position;
  if (in_menu_bar_) {
    // Under the bar, as its own menus open.
    const Point bar = menu_bar_host_->GetAbsolutePosition();
    position = MakePoint(system_box_->GetAbsolutePosition().x,
                         bar.y + menu_bar_host_->GetSize().height);
  } else {
    position = GetAbsolutePosition() + GetMetrics().GetSystemMenuPosition();
  }
  system_menu_->Open(*this, position);
  system_box_->RequestRedraw(); // it draws dark while the menu is open
  if (with_key) {
    system_menu_->HighlightFirst();
    system_menu_with_key_ = true;
    SetShowMnemonics(true);
  }
  return true;
}

void Frame::OpenIconMenu(Point position, std::function<void()> unminimize) {
  if (!flags_.HasAny(FrameFlag::kMenu)) {
    return;
  }
  system_menu_->UpdateItems(std::move(unminimize));
  system_menu_->SetFont(GetFont());
  system_menu_->Open(*this, position);
}

void Frame::OnSystemMenuClosed() {
  menu_from_box_ = false;
  system_box_->RequestRedraw();
  if (std::exchange(system_menu_with_key_, false)) {
    SetShowMnemonics(false);
  }
}

void Frame::SetSystemBoxHighlighted(bool highlighted) {
  system_box_->SetHighlighted(highlighted);
}

void Frame::SetSelectingBar(MenuBar *bar) {
  selecting_bar_ = bar;
  SetSystemBoxHighlighted(bar != nullptr);
}

void Frame::SelectSystemBox() {
  box_selected_ = true;
  SetSystemBoxHighlighted(true);
  CaptureKeys();
}

void Frame::LeaveSystemBox() {
  if (std::exchange(box_selected_, false)) {
    SetSystemBoxHighlighted(false);
    ReleaseKeys();
  }
}

bool Frame::OnSystemBoxKey(const Input &input) {
  if (IsAltTap(input)) {
    LeaveSystemBox();
    return true;
  }
  if (!input.IsKeyPress() || input.IsAltKey()) {
    return true;
  }
  if (input.HasShortcutModifier()) {
    LeaveSystemBox();
    return false; // a shortcut, e.g. Alt+F4
  }
  const Key key = input.GetKey();
  if (key == Key::kEscape) {
    LeaveSystemBox();
  } else if (key == Key::kDown || key == Key::kUp || key == Key::kSpace ||
             key == Key::kEnter) {
    LeaveSystemBox(); // the open menu takes the keys
    menu_from_box_ = OpenSystemMenu(true);
  }
  return true;
}

MenuBar *Frame::FindMenuBar() const {
  for (const Control *c = this; c; c = c->GetParent()) {
    const auto *frame = dynamic_cast<const Frame *>(c);
    if (frame && frame->menu_bar_host_) {
      return frame->menu_bar_host_;
    }
    for (Control *child : c->GetChildren()) {
      if (auto *bar = dynamic_cast<MenuBar *>(child)) {
        return bar;
      }
    }
    if (frame && !frame->flags_.HasAny(FrameFlag::kChild)) {
      break; // what is around it is another window
    }
  }
  return nullptr;
}

bool Frame::FilterSystemMenuInput(const Input &input) {
  if (!input.IsKeyPress() || system_menu_->IsForIcon()) {
    return false; // an icon has no box or menu bar to go to
  }
  if (menu_from_box_ && input.GetKey() == Key::kEscape) {
    system_menu_->Close();
    SelectSystemBox();
    return true;
  }
  MenuBar *bar = FindMenuBar();
  return bar && bar->OnSystemMenuKey(*this, input.GetKey());
}

// ---- Client area -----------------------------------------------------------

Point Frame::GetClientOffset() const {
  return TopLeft(GetMetrics().GetClientArea());
}

Size Frame::GetClientSize() const {
  return SizeOf(GetMetrics().GetClientArea());
}

Size Frame::GetSizeForClient(Size client) const {
  return GetMetrics().GetSizeForClient(client);
}

Rectangle Frame::GetContentArea() const {
  const Rectangle client = GetMetrics().GetClientArea();
  int top = client.y;
  const int bottom = top + client.height;

  for (const Control *child : GetChildren()) {
    if (child->IsTopBar() && child->IsVisible() &&
        child->GetPosition().y <= client.y) {
      top = std::max(top, child->GetPosition().y + child->GetSize().height);
    }
  }
  top = std::min(top, bottom);
  return MakeRect(client.x, top, client.width, bottom - top);
}

std::optional<Rectangle> Frame::GetChildClip(const Control &child) const {
  // The frame's own parts sit on the caption and its lines.
  if (IsCaptionPart(child)) {
    return std::nullopt;
  }
  // Top bars get the whole client area, the rest what they leave.
  const Rectangle area =
      child.IsTopBar() ? GetMetrics().GetClientArea() : GetContentArea();
  return ToCanvas(area);
}

void Frame::OnResized() {
  LayoutCaption();
  NotifyLayoutChanged();
}

void Frame::NotifyLayoutChanged() {
  if (on_layout_changed_) {
    on_layout_changed_();
  }
}

// ---- Maximize / restore ----------------------------------------------------

void Frame::Maximize() {
  if (maximized_ || !GetAreaToFill()) {
    return;
  }
  EndDrag(); // it would fight the new bounds

  restore_position_ = GetPosition();
  restore_size_ = GetSize();
  maximized_ = true;

  FillParent();
  OnMaximizedChanged();
}

void Frame::Restore() {
  if (!maximized_) {
    return;
  }
  maximized_ = false;
  SetBounds(restore_position_, restore_size_);
  OnMaximizedChanged();
}

void Frame::OnMaximizedChanged() {
  // The glyph and the border change even if the size happened not to.
  LayoutCaption();
  RequestRedraw();
  NotifyLayoutChanged();
  NotifyChildrenResized();
}

void Frame::PullInside(Size area) {
  constexpr int kMinVisible = 60;
  const Point from = maximized_ ? restore_position_ : GetPosition();
  const Point to =
      MakePoint(std::min<int>(from.x, std::max(0, area.width - kMinVisible)),
                std::min<int>(from.y, std::max(0, area.height - kMinVisible)));
  if (maximized_) {
    restore_position_ = to;
    FillParent(); // the screen it was on may be gone
  } else if (to != from) {
    SetPosition(to);
  }
}

void Frame::ToggleMaximized() {
  if (maximized_) {
    Restore();
  } else {
    Maximize();
  }
}

std::optional<Rectangle> Frame::GetAreaToFill() const {
  const Control *parent = GetParent();
  if (!parent) {
    return std::nullopt;
  }
  Rectangle area = parent->GetContentArea();
  if (!parent->GetParent()) {
    // A top-level frame fills the screen its center is on. Maximized, that
    // remains the same one.
    const Rectangle bounds = GetAbsoluteBounds();
    const Point center = MakePoint(bounds.x + bounds.width / 2,
                                   bounds.y + bounds.height / 2);
    if (const auto screen = FindScreenAt(center)) {
      area = Offset(*screen, Point{0, 0} - parent->GetAbsolutePosition());
    }
  }
  if (area.width == 0 || area.height == 0) {
    return std::nullopt;
  }
  return area;
}

void Frame::FillParent() {
  // There is no border now. The caption goes just past the top edge if its
  // parts are in the host bar, so the client area fills the area.
  const int top = HidesCaption() ? GetMetrics().GetClientArea().y : 0;
  // Again if that changed the area, e.g. as the parent's scroll bars went.
  while (const auto area = GetAreaToFill()) {
    const Point position = MakePoint(area->x, area->y - top);
    const Size size = MakeSize(area->width, area->height + top);
    if (position == GetPosition() && size == GetSize()) {
      break;
    }
    SetBounds(position, size);
  }
}

void Frame::OnParentResized() {
  if (maximized_) {
    FillParent();
  }
}

// ---- Interactive move / resize ---------------------------------------------

bool Frame::BeginMove(Point cursor) {
  if (!CanMove()) {
    return false;
  }
  StartDrag(std::make_unique<MoveDrag>(*this, cursor));
  return true;
}

bool Frame::BeginResize(uint8_t edges, Point cursor) {
  if (!CanResize() || edges == kEdgeNone) {
    return false;
  }
  StartDrag(std::make_unique<ResizeDrag>(*this, cursor, edges));
  return true;
}

void Frame::StartDrag(std::unique_ptr<FrameDrag> drag) {
  outline_.reset();
  drag_ = std::move(drag);
  drag_outlined_ = !Theme::Get().drag_full_windows;
  CapturePointer();
}

void Frame::UpdateDrag(Point cursor) {
  const Rectangle bounds = drag_->GetBounds(*this, cursor);
  if (!drag_outlined_) {
    SetBounds(bounds);
    return;
  }
  if (!outline_) {
    outline_ = std::make_unique<DragOutline>(*GetRoot(), GetVisibleArea());
  }
  const Control *parent = GetParent();
  outline_->SetBounds(
      parent ? Offset(bounds, parent->GetAbsolutePosition()) : bounds);
}

void Frame::FinishDrag(Point cursor) {
  if (!drag_) {
    return;
  }
  // No outline: the frame is there already, or the pointer never moved.
  const Rectangle bounds = outline_ ? drag_->GetBounds(*this, cursor)
                                    : MakeRect(GetPosition(), GetSize());
  EndDrag();
  SetBounds(bounds);
  // Even if they are the same: what is inside may have waited for the end to
  // settle on a size, e.g. a client that can't have just any.
  NotifyLayoutChanged();
}

void Frame::EndDrag() {
  if (drag_) {
    drag_.reset();
    outline_.reset();
    ReleasePointer();
  }
}

void Frame::OnCaptureLost() {
  drag_.reset();
  outline_.reset();
}

// ---- Input -----------------------------------------------------------------

bool Frame::OnPreviewInput(const Input &input) {
  if (input.IsPress()) {
    Activate();
  }
  // Let the children have the click too, unless a modal frame keeps it.
  return blocker_ && input.IsPointer();
}

bool Frame::OnMotion(const Input &input) {
  // After a drag, the next press is no double click.
  if (GetDistance(input.cursor, caption_press_) > kDoubleClickDistance) {
    caption_click_.Reset();
  }
  if (drag_) {
    UpdateDrag(input.cursor);
  }
  return true;
}

bool Frame::OnKey(const Input &input) {
  if (box_selected_) {
    return OnSystemBoxKey(input);
  }
  // A menu bar in the frame has had its chance already.
  if (IsAltTap(input) && IsWindowActive() &&
      flags_.HasAny(FrameFlag::kMenu) &&
      !flags_.HasAny(FrameFlag::kMenuBar | FrameFlag::kChild)) {
    SelectSystemBox();
    return true;
  }
  // Not used by a frame without controls that take the focus, e.g. a client's
  // window: the client gets the key.
  return MoveFocusWithKey(input);
}

bool Frame::OnButton(const Input &input) {
  if (!input.IsLeftButton()) {
    return true;
  }
  if (input.IsRelease()) {
    FinishDrag(input.cursor);
    return true;
  }
  if (drag_) {
    return true;
  }

  const Point local = ToLocal(input.cursor);
  const FrameMetrics metrics = GetMetrics();
  if (const uint8_t edges = metrics.EdgesAt(local)) {
    BeginResize(edges, input.cursor);
  } else if (Controls::Contains(metrics.GetCaption(), local)) {
    OnCaptionPress(input);
  }
  return true;
}

void Frame::OnCaptionPress(const Input &input) {
  caption_press_ = input.cursor;
  if (caption_click_.Press(0, input.args.button.time_msec) &&
      flags_.HasAny(FrameFlag::kMaximizeBox)) {
    ToggleMaximized();
  } else {
    BeginMove(input.cursor);
  }
}

void Frame::OnWindowActiveChanged() {
  if (!IsWindowActive()) {
    LeaveSystemBox(); // an open menu closes by itself
  }
  RequestRedraw(); // the caption
}

std::optional<PointerShape> Frame::GetPointerShape(Point cursor) const {
  if (drag_) {
    return drag_->GetPointerShape(); // the pointer may be ahead of the border
  }
  if (!CanResize()) {
    return PointerShape::kArrow;
  }
  return GetResizeShape(GetMetrics().EdgesAt(ToLocal(cursor)));
}

// ---- Drawing ---------------------------------------------------------------

void Frame::Draw(Canvas &cv) {
  const FramePainter painter(flags_, IsWindowActive(), maximized_);
  painter.Draw(cv, GetAbsoluteBounds());
  // Centred in what the parts leave of the caption.
  DrawText(cv, painter.GetCaptionTextColor(),
           ToCanvas(GetCaptionTextArea()), TextAlign::kCenter);
}

} // namespace NC::Winland::Draw::Controls

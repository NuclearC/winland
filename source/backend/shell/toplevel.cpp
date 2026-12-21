#include "toplevel.h"

#include "backend/wlr/wlrtoplevel.h"

#include <cstddef>
#include <cstring>

namespace NC::Winland::Backend::Shell {

// Edges are passed through from C as they are.
static_assert(+kResizeEdgeTop == +WLR_TOPLEVEL_EDGE_TOP &&
              +kResizeEdgeBottom == +WLR_TOPLEVEL_EDGE_BOTTOM &&
              +kResizeEdgeLeft == +WLR_TOPLEVEL_EDGE_LEFT &&
              +kResizeEdgeRight == +WLR_TOPLEVEL_EDGE_RIGHT);

namespace {

// Notifies a toplevel event without a payload.
void Emit(void *user_data, ToplevelEventType type) {
  static_cast<Toplevel *>(user_data)->Notify(type, Event::Args{});
}

} // namespace

Toplevel::Toplevel(WlrToplevel *handle)
    : Event::Observable(static_cast<size_t>(ToplevelEventType::NUM_EVENTS)),
      handle_(handle) {
  const WlrToplevelListener listener{
      .user_data = this,
      .map = &Toplevel::OnMap,
      .unmap = &Toplevel::OnUnmap,
      .commit = &Toplevel::OnCommit,
      .request_move = &Toplevel::OnRequestMove,
      .request_resize = &Toplevel::OnRequestResize,
      .request_maximize = &Toplevel::OnRequestMaximize,
      .request_minimize = &Toplevel::OnRequestMinimize,
      .request_menu = &Toplevel::OnRequestMenu,
      .set_title = &Toplevel::OnSetTitle,
      .menus_changed = &Toplevel::OnMenusChanged,
      .icon_changed = &Toplevel::OnIconChanged,
      .destroy = &Toplevel::OnDestroy,
  };
  WlrToplevelSetListener(handle_, &listener);
}

Toplevel::~Toplevel() {
  if (handle_)
    WlrToplevelSetListener(handle_, nullptr);
}

bool Toplevel::IsMapped() const {
  return handle_ && WlrToplevelIsMapped(handle_);
}

std::string Toplevel::GetTitle() const {
  return handle_ ? WlrToplevelGetTitle(handle_) : "";
}

std::string Toplevel::GetAppId() const {
  return handle_ ? WlrToplevelGetAppId(handle_) : "";
}

Draw::Buffer Toplevel::GetIcon() const {
  WlrToplevelIcon icon;
  if (!handle_ || !WlrToplevelGetIcon(handle_, &icon)) {
    return {};
  }
  Draw::Buffer copy(icon.width, icon.height, Draw::Buffer::Format::kARGB32);
  for (int y = 0; y < icon.height; ++y) {
    std::memcpy(copy.GetRow(y), icon.pixels + y * icon.width,
                static_cast<std::size_t>(icon.width) * sizeof(*icon.pixels));
  }
  return copy;
}

WlrToplevel *Toplevel::GetParentHandle() const {
  return handle_ ? WlrToplevelGetParent(handle_) : nullptr;
}

bool Toplevel::IsModal() const {
  return handle_ && WlrToplevelIsModal(handle_);
}

bool Toplevel::IsFixedSize() const {
  return handle_ && WlrToplevelIsFixedSize(handle_);
}

bool Toplevel::HasMenuBar() const {
  return handle_ && WlrToplevelHasMenuBar(handle_);
}

std::vector<SystemMenuItem> Toplevel::GetMenuItems() const {
  std::vector<SystemMenuItem> result;
  const WlrMenuItem *items = nullptr;
  const std::size_t count =
      handle_ ? WlrToplevelGetMenuItems(handle_, &items) : 0;
  for (std::size_t i = 0; i < count; ++i) {
    result.push_back({.id = items[i].id,
                      .label = items[i].label ? items[i].label : "",
                      .enabled = items[i].enabled != 0});
  }
  return result;
}

void Toplevel::ChooseMenuItem(std::uint32_t id) {
  if (handle_)
    WlrToplevelChooseMenuItem(handle_, id);
}

int Toplevel::GetWidth() const {
  int width = 0, height = 0;
  if (handle_)
    WlrToplevelGetSize(handle_, &width, &height);
  return width;
}

int Toplevel::GetHeight() const {
  int width = 0, height = 0;
  if (handle_)
    WlrToplevelGetSize(handle_, &width, &height);
  return height;
}

void Toplevel::SetSize(int width, int height) {
  if (handle_)
    pending_serial_ = WlrToplevelSetSize(handle_, width, height);
}

bool Toplevel::HasCaughtUp() const {
  if (!handle_ || pending_serial_ == 0)
    return true;
  // Serials grow and may wrap around.
  const auto committed = WlrToplevelGetCommittedSerial(handle_);
  return static_cast<std::int32_t>(committed - pending_serial_) >= 0;
}

void Toplevel::SetActivated(bool activated) {
  if (handle_)
    WlrToplevelSetActivated(handle_, activated ? 1 : 0);
}

void Toplevel::SetMaximized(bool maximized) {
  if (handle_)
    WlrToplevelSetMaximized(handle_, maximized ? 1 : 0);
}

void Toplevel::Close() {
  if (handle_)
    WlrToplevelClose(handle_);
}

bool Toplevel::PointerMotion(std::uint32_t time_msec, double x, double y) {
  return handle_ && WlrToplevelPointerMotion(handle_, time_msec, x, y);
}

void Toplevel::OnMap(void *user_data) {
  Emit(user_data, ToplevelEventType::kMap);
}

void Toplevel::OnUnmap(void *user_data) {
  Emit(user_data, ToplevelEventType::kUnmap);
}

void Toplevel::OnCommit(void *user_data) {
  Emit(user_data, ToplevelEventType::kCommit);
}

void Toplevel::OnRequestMove(void *user_data) {
  Emit(user_data, ToplevelEventType::kRequestMove);
}

void Toplevel::OnRequestResize(void *user_data, std::uint32_t edges) {
  Event::Args args;
  args.resize = {.edges = edges};
  static_cast<Toplevel *>(user_data)->Notify(ToplevelEventType::kRequestResize,
                                             std::move(args));
}

void Toplevel::OnRequestMaximize(void *user_data, int maximized) {
  Event::Args args;
  args.maximize = {.maximized = maximized != 0};
  static_cast<Toplevel *>(user_data)->Notify(
      ToplevelEventType::kRequestMaximize, std::move(args));
}

void Toplevel::OnRequestMinimize(void *user_data) {
  Emit(user_data, ToplevelEventType::kRequestMinimize);
}

void Toplevel::OnRequestMenu(void *user_data) {
  Emit(user_data, ToplevelEventType::kRequestMenu);
}

void Toplevel::OnSetTitle(void *user_data) {
  Emit(user_data, ToplevelEventType::kSetTitle);
}

void Toplevel::OnMenusChanged(void *user_data) {
  Emit(user_data, ToplevelEventType::kMenusChanged);
}

void Toplevel::OnIconChanged(void *user_data) {
  Emit(user_data, ToplevelEventType::kIconChanged);
}

void Toplevel::OnDestroy(void *user_data) {
  auto *self = static_cast<Toplevel *>(user_data);
  self->handle_ = nullptr;
  self->Notify(ToplevelEventType::kDestroy, Event::Args{});
}

} // namespace NC::Winland::Backend::Shell

#include "client_window.h"

#include "backend/shell/toplevel.h"
#include "desktop/window_manager.h"
#include "draw/controls/icon_view.h"
#include "draw/scale.h"
#include "draw/scene_surface.h"

#include <xkbcommon/xkbcommon-keysyms.h>

#include <algorithm>
#include <functional>
#include <print>
#include <utility>

namespace NC::Winland::Desktop {

using Backend::Shell::ToplevelEventType;
using Draw::Controls::Frame;
using Draw::Controls::FrameFlag;
using Draw::Controls::Point;
using Draw::Controls::Size;

namespace {

Draw::Controls::FrameFlags DialogFrameFlags(bool fixed_size) {
  const auto flags = FrameFlag::kModal | FrameFlag::kMovable | FrameFlag::kMenu;
  return fixed_size ? flags : flags | FrameFlag::kResizable;
}

// Other client windows are all resizable and movable for now.
Draw::Controls::FrameFlags ClientFrameFlags() {
  return FrameFlag::kResizable | FrameFlag::kMovable | FrameFlag::kMinimizeBox |
         FrameFlag::kMaximizeBox | FrameFlag::kMenu;
}

// xdg_toplevel resize edges -> frame edges.
uint8_t ToFrameEdges(std::uint32_t edges) {
  using namespace Backend::Shell;
  uint8_t out = Frame::kEdgeNone;
  if (edges & kResizeEdgeTop)
    out |= Frame::kEdgeTop;
  if (edges & kResizeEdgeBottom)
    out |= Frame::kEdgeBottom;
  if (edges & kResizeEdgeLeft)
    out |= Frame::kEdgeLeft;
  if (edges & kResizeEdgeRight)
    out |= Frame::kEdgeRight;
  return out;
}

bool SameSize(Size a, Size b) {
  return a.width == b.width && a.height == b.height;
}

} // namespace

ClientWindow::ClientWindow(WindowManager &manager,
                           std::unique_ptr<Backend::Shell::Toplevel> toplevel,
                           std::unique_ptr<Backend::Scene::Window> scene_window,
                           std::shared_ptr<Draw::Text::Font> font)
    : manager_(manager), toplevel_(std::move(toplevel)),
      scene_window_(scene_window.get()), frame_(ClientFrameFlags()),
      view_(manager, *toplevel_),
      standard_menu_items_(frame_.GetSystemMenu().GetItems().size()) {
  // Hidden until the client has content.
  frame_.SetVisible(false);
  frame_.SetFont(std::move(font));
  frame_.SetText(toplevel_->GetTitle());
  frame_.SetParent(&manager_.GetRoot());
  frame_.SetSurface(
      std::make_unique<Draw::SceneSurface>(std::move(scene_window)));
  view_.SetParent(&frame_);

  frame_.SetOnLayoutChanged(
      std::bind_front(&ClientWindow::OnLayoutChanged, this));
  // System menu / Alt+F4: ask the client; it may ask the user first.
  frame_.SetOnClose(
      std::bind_front(&Backend::Shell::Toplevel::Close, toplevel_.get()));
  frame_.SetOnMinimize(
      std::bind_front(&WindowManager::Minimize, &manager_, std::ref(frame_)));
  frame_.SetOnActiveChanged(std::bind_front(
      &Backend::Shell::Toplevel::SetActivated, toplevel_.get()));

  auto &t = *toplevel_;
  t.Register(ToplevelEventType::kMap, [this](auto &&) {
    OnMap();
    return true;
  });
  t.Register(ToplevelEventType::kUnmap, [this](auto &&) {
    OnUnmap();
    return true;
  });
  t.Register(ToplevelEventType::kCommit, [this](auto &&) {
    OnCommit();
    return true;
  });
  t.Register(ToplevelEventType::kSetTitle, [this](auto &&) {
    frame_.SetText(toplevel_->GetTitle());
    manager_.UpdateIconLabel(frame_);
    return true;
  });
  t.Register(ToplevelEventType::kMenusChanged, [this](auto &&) {
    if (toplevel_->IsMapped()) { // else once it is
      UpdateFrame();
      UpdateSystemMenu();
    }
    return true;
  });
  t.Register(ToplevelEventType::kIconChanged, [this](auto &&) {
    OnIconChanged();
    return true;
  });
  t.Register(ToplevelEventType::kRequestMove, [this](auto &&) {
    frame_.BeginMove(manager_.GetCursor());
    return true;
  });
  t.Register(ToplevelEventType::kRequestResize, [this](auto &&args) {
    frame_.BeginResize(ToFrameEdges(args.resize.edges), manager_.GetCursor());
    return true;
  });
  t.Register(ToplevelEventType::kRequestMaximize, [this](auto &&args) {
    if (args.maximize.maximized) {
      if (frame_.CanMaximize()) {
        frame_.Maximize();
      }
    } else {
      frame_.Restore();
    }
    return true;
  });
  t.Register(ToplevelEventType::kRequestMinimize, [this](auto &&) {
    if (frame_.CanMinimize()) {
      manager_.Minimize(frame_);
    }
    return true;
  });
  t.Register(ToplevelEventType::kRequestMenu, [this](auto &&) {
    OnRequestMenu();
    return true;
  });
  t.Register(ToplevelEventType::kDestroy, [this](auto &&) {
    // Freed later by the manager: we are inside the toplevel's callback.
    closed_ = true;
    frame_.SetModalOwner(nullptr);

    manager_.RemoveIcon(frame_);
    frame_.SetVisible(false);
    // The manager does that on the next frame: make sure there is one, even
    // if the frame was hidden already.
    frame_.RequestRedraw();
    return true;
  });

  OnLayoutChanged();
}

ClientWindow::~ClientWindow() = default;

Size ClientWindow::GetClientSize() const {
  return {static_cast<uint16_t>(toplevel_->GetWidth()),
          static_cast<uint16_t>(toplevel_->GetHeight())};
}

void ClientWindow::UpdateFrame() {
  Frame *owner = toplevel_->IsModal()
                     ? manager_.FindFrame(toplevel_->GetParentHandle())
                     : nullptr;
  const bool modal = owner != nullptr;
  if (modal != modal_) {
    modal_ = modal;
    frame_.SetModalOwner(owner);
  }
  // The border may change with them, but not what the client has inside.
  following_client_ = true;
  auto flags =
      modal ? DialogFrameFlags(toplevel_->IsFixedSize()) : ClientFrameFlags();
  if (toplevel_->HasMenuBar()) {
    flags |= FrameFlag::kMenuBar;
  }
  frame_.SetFlags(flags);
  following_client_ = false;
}

void ClientWindow::UpdateSystemMenu() {
  auto &menu = frame_.GetSystemMenu();
  menu.Truncate(standard_menu_items_);
  const auto items = toplevel_->GetMenuItems();
  if (items.empty()) {
    return;
  }
  menu.Close(); // or it would grow under the pointer
  menu.AddSeparator();
  for (const auto &item : items) {
    if (item.label.empty()) {
      menu.AddSeparator();
    } else {
      menu.AddItem(item.label,
                   std::bind_front(&Backend::Shell::Toplevel::ChooseMenuItem,
                                   toplevel_.get(), item.id))
          .SetEnabled(item.enabled);
    }
  }
}

Point ClientWindow::ChoosePosition() {
  const Frame *owner = frame_.GetModalOwner();
  if (!owner) {
    return manager_.NextWindowPosition();
  }
  // Keep the caption in reach, for an owner partly off the screen.
  const Point at = owner->GetPosition() + owner->GetCentered(&frame_);
  return Draw::Controls::MakePoint(std::max<int>(0, at.x),
                                   std::max<int>(0, at.y));
}

void ClientWindow::OnMap() {
  UpdateFrame();
  UpdateSystemMenu();
  following_client_ = true;
  frame_.SetSize(frame_.GetSizeForClient(GetClientSize()));
  following_client_ = false;
  frame_.SetPosition(ChoosePosition());
  frame_.SetVisible(true);
  OnLayoutChanged();
  frame_.Activate();
}

void ClientWindow::OnUnmap() {
  manager_.RemoveIcon(frame_); // it may be minimized
  Frame *owner = frame_.GetModalOwner();
  frame_.SetModalOwner(nullptr);
  modal_ = false;
  frame_.SetVisible(false);
  if (frame_.IsActive()) {
    frame_.SetActive(false);
    if (owner && owner->IsVisible()) {
      owner->Activate();
    }
  }
}

void ClientWindow::OnCommit() {
  if (!toplevel_->IsMapped()) {
    return;
  }
  UpdateFrame();
  // While the user drags the border, the frame leads and the client
  // follows; and a commit made before the client saw our last size request
  // is stale. Following those would snap the frame back to old sizes.
  if (frame_.IsDragging() || !toplevel_->HasCaughtUp()) {
    return;
  }
  // Otherwise the client's size is the truth (it may refuse ours, e.g. below
  // its minimum size, or round it to whole character cells): fit the frame
  // around it.
  const Size client = GetClientSize();
  if (client.width == 0 || client.height == 0 ||
      SameSize(client, frame_.GetClientSize())) {
    return;
  }
  following_client_ = true;
  frame_.SetSize(frame_.GetSizeForClient(client));
  following_client_ = false;
}

void ClientWindow::OnRequestMenu() {
  if (!frame_.IsActive() || !frame_.IsVisible() ||
      !frame_.OpenSystemMenu(true)) {
    return;
  }
  // The client may have come here from a menu bar of its own (as progman
  // does): let it go on to its next menu, or leave the bar.
  frame_.GetSystemMenu().SetExitKeys({XKB_KEY_Left, XKB_KEY_Right,
                                      XKB_KEY_Escape, XKB_KEY_Alt_L,
                                      XKB_KEY_Alt_R});
}

void ClientWindow::OnIconChanged() {
  Draw::Buffer picture = toplevel_->GetIcon();
  if (picture.IsEmpty()) {
    icon_ = nullptr;
  } else {
    // Bigger ones shrink to the size icons have here, keeping their shape.
    const int width = picture.GetWidth(), height = picture.GetHeight();
    const int longest = std::max(width, height);
    constexpr int kSize = Draw::Controls::IconView::kIconSize;
    if (longest > kSize) {
      picture = Draw::ScaleBuffer(
          picture,
          {0, 0, static_cast<double>(width), static_cast<double>(height)},
          std::max(1, width * kSize / longest),
          std::max(1, height * kSize / longest));
    }
    icon_ = std::make_shared<const Draw::Buffer>(std::move(picture));
  }
  manager_.UpdateIcon(frame_);
}

void ClientWindow::OnLayoutChanged() {
  const Point offset = frame_.GetClientOffset();
  const Size area = frame_.GetClientSize();

  view_.SetBounds(offset, area);
  scene_window_->AttachToplevel(*toplevel_, offset.x, offset.y, area.width,
                                area.height);

  if (!toplevel_->IsMapped()) {
    return;
  }
  if (frame_.IsMaximized() != told_maximized_) {
    told_maximized_ = frame_.IsMaximized();
    toplevel_->SetMaximized(told_maximized_);
  }
  // The user (or maximize) changed the frame: ask the client to fill the
  // client area. Not when the frame is only following the client.
  if (!following_client_ && !SameSize(area, GetClientSize())) {
    toplevel_->SetSize(area.width, area.height);
  }
}

} // namespace NC::Winland::Desktop

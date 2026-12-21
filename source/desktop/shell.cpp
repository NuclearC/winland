#include "shell.h"

#include "backend/backend.h"
#include "desktop/app_icons.h"
#include "draw/canvas.h"
#include "draw/controls/frame.h"
#include "draw/controls/multiline_label.h"
#include "draw/controls/text/text_control.h"
#include "draw/png_image.h"
#include "draw/scene_surface.h"
#include "draw/theme.h"
#include "util/resources.h"
#include "util/spawn.h"

#include <linux/input-event-codes.h>
#include <wlr/types/wlr_keyboard.h>
#include <xkbcommon/xkbcommon-keysyms.h>

#include <functional>
#include <memory>
#include <print>
#include <string>
#include <utility>

namespace NC::Winland::Desktop {

using Draw::Controls::Control;
using Draw::Controls::Frame;
using Draw::Controls::IconView;
using Draw::Controls::InputType;
using Draw::Controls::MultilineLabel;

namespace {

// The desktop icons start below the welcome label.
constexpr int kIconsTop = 30;

std::shared_ptr<const Draw::Buffer> LoadIcon(const std::string &name) {
  return Draw::LoadPng(Util::GetResourcePath("./resources/icons/" + name));
}

// The icons of clients that don't bring one of their own. The names are their
// app_ids, which are logged when they open a window.
AppIcons LoadAppIcons() {
  AppIcons icons(LoadIcon("PROGM002.PNG"));
  icons.Set("kitty", LoadIcon("PROGM010.PNG"));
  return icons;
}

} // namespace

Shell::Shell(Backend::Backend &backend, Draw::Controls::ThemeFonts fonts)
    : backend_(backend), fonts_(std::move(fonts)) {}

// ---- Building --------------------------------------------------------------

void Shell::SetDesktopSize(int width, int height) {
  std::println("desktop size: {}x{}", width, height);
  // The root spans the output: the wallpaper follows its size by itself.
  root_.SetSize(Draw::Controls::MakeSize(width, height));

  if (!windows_) {
    Build();
    return;
  }
  FitIcons();
  for (Control *child : root_.GetChildren()) {
    if (auto *frame = dynamic_cast<Frame *>(child)) {
      frame->PullInside(root_.GetSize());
    }
  }
}

void Shell::Build() {
  // Popups (menus) get scene buffers of their own while open, so they show
  // above the windows.
  root_.SetSurfaceFactory(std::bind_front(&Shell::CreateSurface, this));
  // Menus stay on the output they open on, and windows maximize to the one they
  // are on; the root only spans the first.
  root_.SetScreenFinder([this](Draw::Controls::Point position) {
    return backend_.GetOutputAreaAt(position.x, position.y);
  });
  // Outputs only draw when asked to.
  root_.SetOnFrameNeeded(
      std::bind_front(&Backend::Backend::ScheduleFrame, &backend_));

  BuildMenu();

  // First into the root, so it is behind everything else.
  wallpaper_.SetParent(&root_);
  wallpaper_.SetSize(root_.GetSize());
  LoadWallpaper();

  BuildIcons(); // next, so they are behind every window
  windows_ = std::make_unique<WindowManager>(
      backend_, root_, input_, *icons_, LoadAppIcons(), fonts_.GetNormal());
  task_switcher_ =
      std::make_unique<TaskSwitcher>(root_, *windows_, fonts_.GetNormal());
  welcome_ = std::make_unique<WelcomeWindow>(root_, *windows_, CreateSurface(),
                                             fonts_.GetNormal(),
                                             fonts_.GetLightBold());
  BuildLabel();
}

void Shell::BuildMenu() {
  menu_.SetFont(fonts_.GetNormal());
  menu_.AddItem(
      "&Program Manager",
      std::bind_front(Util::Spawn, Util::GetProgramCommand("progman")));
  menu_.AddItem(
      "&File Manager",
      std::bind_front(Util::Spawn, Util::GetProgramCommand("fileman")));
  menu_.AddItem("Terminal", std::bind_front(Util::Spawn, "kitty"));
  menu_.AddItem("&Controls Demo",
                std::bind_front(&Shell::OpenControlsDemo, this));
  menu_.AddSeparator();
  menu_
      .AddItem("E&xit Winland",
               std::bind_front(&Backend::Backend::Stop, &backend_))
      .SetShortcutText("Alt+Esc");
}

void Shell::BuildIcons() {
  icons_ = std::make_unique<IconView>(IconView::Layout::kFree);
  icons_->SetParent(&root_);
  icons_->SetFont(fonts_.GetLight());
  // Selecting an icon leaves the active window active, with the keyboard.
  icons_->SetTakesFocus(false);
  icons_->SetTextColor(&Draw::Theme::desktop_text);
  FitIcons();
}

void Shell::FitIcons() {
  const auto desktop = root_.GetSize();
  icons_->SetBounds(
      {0, kIconsTop},
      Draw::Controls::MakeSize(desktop.width, desktop.height - kIconsTop));
}

void Shell::BuildLabel() {
  label_ = std::make_unique<MultilineLabel>();
  label_->SetParent(&root_);
  label_->SetPosition({10, 10});
  label_->SetFont(fonts_.GetNormal());
  label_->SetText("Welcome to Winland! Recreation of Windows NT 3.51 UI\nRight "
                  "Click to have some shit going on");
  label_->SetAlign(Draw::Controls::TextAlign::kCenter);
  label_->SizeToText(root_.GetSize().width);
}

void Shell::OpenControlsDemo() {
  if (!controls_demo_) {
    controls_demo_ =
        std::make_unique<ControlsDemo>(root_, *windows_, CreateSurface(),
                                       fonts_.GetNormal(), fonts_.GetLight(),
                                       fonts_.GetLightBold());
  }
  controls_demo_->Open();
}

void Shell::LoadWallpaper() {
  const auto &theme = Draw::Theme::Get();
  wallpaper_.Load(theme.wallpaper, theme.wallpaper_mode);
}

void Shell::UpdateFonts() {
  fonts_.Update(); // the controls have them now
  windows_->SetFont(fonts_.GetNormal());
  welcome_->Layout();
  if (controls_demo_) {
    controls_demo_->Layout();
  }
}

void Shell::OnThemeChanged() {
  if (!windows_) {
    return; // not built yet
  }
  LoadWallpaper();
  UpdateFonts();
  root_.RequestRedrawAll();
}

void Shell::Detach() { root_.SetOnFrameNeeded(nullptr); }

std::unique_ptr<Draw::Surface> Shell::CreateSurface() {
  return std::make_unique<Draw::SceneSurface>(backend_.CreateWindow());
}

void Shell::AddToplevel(std::unique_ptr<Backend::Shell::Toplevel> toplevel) {
  windows_->AddToplevel(std::move(toplevel));
}

// ---- Input -----------------------------------------------------------------

// For the pointer, always true: the backend moves the cursor, and passes
// buttons and the wheel on to the client with pointer focus. Whether a client
// has it is settled during dispatch (WindowManager::DispatchPointer).

bool Shell::OnPointerMotion(const Backend::Event::Payload &args) {
  windows_->DispatchPointer(input_.Track(InputType::kMotion, args));
  return true;
}

bool Shell::OnPointerButton(const Backend::Event::Payload &args) {
  const auto input = input_.Track(InputType::kButton, args);
  if (!windows_->DispatchPointer(input) && args.button.pressed &&
      args.button.button == BTN_RIGHT) {
    // Nothing there but the desktop.
    menu_.Open(root_, input.cursor);
  }
  return true;
}

bool Shell::OnPointerScroll(const Backend::Event::Payload &args) {
  windows_->DispatchPointer(input_.Track(InputType::kScroll, args));
  return true;
}

bool Shell::OnKey(const Backend::Event::Payload &args) {
  const auto &key = args.key;
  // Underline the mnemonics while Alt is held.
  if (key.keysym == XKB_KEY_Alt_L || key.keysym == XKB_KEY_Alt_R) {
    root_.SetShowMnemonics(key.pressed);
  }
  if (task_switcher_ && task_switcher_->HandleKey(args)) {
    return false;
  }
  // A control used it (e.g. an open menu): keep it from the client.
  if (root_.DispatchInput(input_.Track(InputType::kKey, args))) {
    // Not the release: the client may have seen the key go down before a
    // control took over, and would think it is still held. But the release of
    // Alt alone may mean something to it, e.g. to go to its menu bar.
    return !key.pressed && key.keysym != XKB_KEY_Alt_L &&
           key.keysym != XKB_KEY_Alt_R;
  }
  if (!key.pressed || !(key.modifiers & WLR_MODIFIER_ALT)) {
    return true;
  }

  switch (key.keysym) {
  case XKB_KEY_Escape: // ALT ESCAPPE TO FUCKIG QUIT THIS SHIT
    backend_.Stop();
    return false;
  case XKB_KEY_F4:
    if (Frame *frame = FindActiveFrame()) {
      frame->RequestClose();
      return false;
    }
    return true;
  case XKB_KEY_space: {
    Frame *frame = FindActiveFrame();
    return !(frame && frame->OpenSystemMenu(true));
  }
  default:
    return true;
  }
}

Frame *Shell::FindActiveFrame() {
  for (Control *child : root_.GetChildren()) {
    auto *frame = dynamic_cast<Frame *>(child);
    if (frame && frame->IsActive() && frame->IsVisible()) {
      return frame;
    }
  }
  return nullptr;
}

// ---- Drawing ---------------------------------------------------------------

void Shell::DrawFrame(std::optional<std::uint64_t> &painted,
                      Backend::Event::Payload &args) {
  // Frees the windows of clients that closed them since the last frame.
  windows_->Update();

  // Windows first: redraws the frames that changed, and moves and restacks
  // their scene buffers. Runs once per output per frame; a second run with
  // nothing changed only re-sends positions, which the scene ignores.
  root_.PaintSurfaces();

  auto &frame = args.frame;
  if (!frame.pixels) {
    return;
  }

  // The canvas keeps its pixels between frames: if the root hasn't changed
  // since this output last drew it, there is nothing to draw or upload.
  const std::uint64_t serial = root_.GetRedrawSerial();
  if (!frame.fresh && painted == serial) {
    frame.damaged = false;
    return;
  }
  painted = serial;

  Draw::Canvas cv(frame.pixels, frame.width, frame.height, frame.stride);

  // Whatever has no surface of its own (e.g. the desktop icons) goes on the
  // output. The old pixels have to go first: the root draws no background
  // over them.
  cv.Clear();
  root_.Paint(cv);
}

} // namespace NC::Winland::Desktop

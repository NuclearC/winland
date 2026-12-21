#include "app/window.h"

#include "app/events.h"
#include "draw/canvas.h"
#include "draw/controls/input.h"
#include "draw/theme.h"

#include <linux/input-event-codes.h>
#include <xkbcommon/xkbcommon-keysyms.h>
#include <xkbcommon/xkbcommon.h>

#include <algorithm>
#include <cstdint>
#include <optional>
#include <utility>

namespace NC::Winland::App {

namespace Controls = Draw::Controls;
namespace Event = Backend::Event;

namespace {

// ---- SDL -> what the controls expect ---------------------------------------

// Mouse button -> evdev code.
std::optional<std::uint32_t> ToEvdevButton(std::uint8_t sdl_button) {
  switch (sdl_button) {
  case SDL_BUTTON_LEFT:
    return BTN_LEFT;
  case SDL_BUTTON_MIDDLE:
    return BTN_MIDDLE;
  case SDL_BUTTON_RIGHT:
    return BTN_RIGHT;
  case SDL_BUTTON_X1:
    return BTN_SIDE;
  case SDL_BUTTON_X2:
    return BTN_EXTRA;
  default:
    return std::nullopt;
  }
}

// Key -> xkb keysym, for the keys the controls use. Keys that type text come
// as SDL_EVENT_TEXT_INPUT instead (see SendText), except Space, which menus
// use as a key, and those pressed with Alt, or letters with Ctrl, which type
// nothing.
std::optional<std::uint32_t> ToKeysym(SDL_Keycode key, SDL_Keymod mod) {
  if ((mod & SDL_KMOD_LALT) &&
      ((key >= SDLK_A && key <= SDLK_Z) || (key >= SDLK_0 && key <= SDLK_9))) {
    return key; // ASCII in both
  }
  if ((mod & SDL_KMOD_CTRL) && key >= SDLK_A && key <= SDLK_Z) {
    return key;
  }
  if (key >= SDLK_F1 && key <= SDLK_F12) {
    return XKB_KEY_F1 + (key - SDLK_F1);
  }
  switch (key) {
  case SDLK_LALT:
    return XKB_KEY_Alt_L;
  case SDLK_RALT:
    return XKB_KEY_Alt_R;
  case SDLK_BACKSPACE:
    return XKB_KEY_BackSpace;
  case SDLK_DELETE:
    return XKB_KEY_Delete;
  case SDLK_HOME:
    return XKB_KEY_Home;
  case SDLK_END:
    return XKB_KEY_End;
  case SDLK_PAGEUP:
    return XKB_KEY_Page_Up;
  case SDLK_PAGEDOWN:
    return XKB_KEY_Page_Down;
  case SDLK_TAB:
    return XKB_KEY_Tab; // with Shift too: the modifiers tell
  case SDLK_UP:
    return XKB_KEY_Up;
  case SDLK_DOWN:
    return XKB_KEY_Down;
  case SDLK_LEFT:
    return XKB_KEY_Left;
  case SDLK_RIGHT:
    return XKB_KEY_Right;
  case SDLK_RETURN:
    return XKB_KEY_Return;
  case SDLK_KP_ENTER:
    return XKB_KEY_KP_Enter;
  case SDLK_SPACE:
    return XKB_KEY_space;
  case SDLK_ESCAPE:
    return XKB_KEY_Escape;
  default:
    return std::nullopt;
  }
}

// Modifier state -> KeyModifier bits.
std::uint32_t ToModifiers(SDL_Keymod mod) {
  std::uint32_t out = 0;
  if (mod & SDL_KMOD_SHIFT) {
    out |= Controls::KeyModifier::kShift;
  }
  if (mod & SDL_KMOD_CTRL) {
    out |= Controls::KeyModifier::kCtrl;
  }
  if (mod & SDL_KMOD_ALT) {
    out |= Controls::KeyModifier::kAlt;
  }
  return out;
}

// Only moving around and deleting make sense repeated; holding Enter must
// not start a program over and over.
bool MayRepeat(SDL_Keycode key) {
  return key == SDLK_UP || key == SDLK_DOWN || key == SDLK_LEFT ||
         key == SDLK_RIGHT || key == SDLK_BACKSPACE || key == SDLK_DELETE ||
         key == SDLK_HOME || key == SDLK_END || key == SDLK_PAGEUP ||
         key == SDLK_PAGEDOWN || key == SDLK_TAB;
}

// The next character of UTF-8 `s` from `i`, which it moves past it. Invalid
// bytes come out as U+FFFD.
char32_t DecodeUtf8(const char *s, std::size_t &i) {
  const auto lead = static_cast<unsigned char>(s[i++]);
  int extra = 0;
  char32_t c = 0;
  if (lead < 0x80) {
    return lead;
  } else if ((lead & 0xe0) == 0xc0) {
    extra = 1;
    c = lead & 0x1f;
  } else if ((lead & 0xf0) == 0xe0) {
    extra = 2;
    c = lead & 0x0f;
  } else if ((lead & 0xf8) == 0xf0) {
    extra = 3;
    c = lead & 0x07;
  } else {
    return 0xfffd;
  }
  for (; extra > 0; --extra) {
    const auto next = static_cast<unsigned char>(s[i]);
    if ((next & 0xc0) != 0x80) {
      return 0xfffd; // stops at the end too: '\0' isn't a continuation
    }
    c = (c << 6) | (next & 0x3f);
    ++i;
  }
  return c;
}

std::uint32_t ToMsec(std::uint64_t nsec) {
  return static_cast<std::uint32_t>(nsec / 1000000u);
}

Controls::Point ToPoint(float x, float y) {
  return Controls::Point{static_cast<int16_t>(x), static_cast<int16_t>(y)};
}

} // namespace

Window::~Window() {
  shell_window_.reset(); // before the window it is for
  SDL_DestroySurface(backbuffer_);
  if (window_) {
    SDL_DestroyWindow(window_);
  }
}

bool Window::Create(const std::string &title, Controls::Size size) {
  window_ = SDL_CreateWindow(title.c_str(), size.width, size.height,
                             SDL_WINDOW_RESIZABLE);
  if (!window_) {
    SDL_Log("SDL_CreateWindow failed: %s", SDL_GetError());
    return false;
  }
  // For the edit boxes: typed text comes as SDL_EVENT_TEXT_INPUT.
  SDL_StartTextInput(window_);
  return true;
}

bool Window::CreateDialog(const std::string &title, Controls::Size size,
                          Window &owner) {
  // Hidden until the compositor can be told what it is.
  window_ = SDL_CreateWindow(title.c_str(), size.width, size.height,
                             SDL_WINDOW_HIDDEN);
  if (!window_) {
    SDL_Log("SDL_CreateWindow failed: %s", SDL_GetError());
    return false;
  }
  // Without these it is an ordinary window, but works.
  if (!SDL_SetWindowParent(window_, owner.window_) ||
      !SDL_SetWindowModal(window_, true)) {
    SDL_Log("can't make the dialog modal: %s", SDL_GetError());
  }
  SDL_ShowWindow(window_);
  SDL_StartTextInput(window_);
  return true;
}

void Window::Resize(Controls::Size size) {
  int w = 0, h = 0;
  SDL_GetWindowSize(window_, &w, &h);
  if (w != size.width || h != size.height) {
    SDL_SetWindowSize(window_, size.width, size.height);
  }
}

void Window::SetTitle(const std::string &title) {
  SDL_SetWindowTitle(window_, title.c_str());
}

void Window::SetIcon(const std::shared_ptr<const Draw::Buffer> &icon) {
  if (!icon || icon->IsEmpty()) {
    return;
  }
  SDL_Surface *surface = SDL_CreateSurface(icon->GetWidth(), icon->GetHeight(),
                                           SDL_PIXELFORMAT_ARGB8888);
  if (!surface) {
    SDL_Log("SDL_CreateSurface failed: %s", SDL_GetError());
    return;
  }
  // SDL wants colours that aren't premultiplied.
  for (int y = 0; y < surface->h; ++y) {
    const auto *from = reinterpret_cast<const std::uint32_t *>(icon->GetRow(y));
    auto *to = reinterpret_cast<std::uint32_t *>(
        static_cast<std::uint8_t *>(surface->pixels) + y * surface->pitch);
    for (int x = 0; x < surface->w; ++x) {
      const std::uint32_t alpha = from[x] >> 24;
      std::uint32_t pixel = alpha << 24;
      for (int shift = 0; alpha != 0 && shift < 24; shift += 8) {
        const std::uint32_t value = (from[x] >> shift) & 0xff;
        pixel |= std::min(255u, (value * 255 + alpha / 2) / alpha) << shift;
      }
      to[x] = pixel;
    }
  }
  if (!SDL_SetWindowIcon(window_, surface)) {
    SDL_Log("no icon for the window: %s", SDL_GetError());
  }
  SDL_DestroySurface(surface); // SDL keeps a copy
}

void Window::SetHasMenuBar(bool has_menu_bar) {
  has_menu_bar_ = has_menu_bar;
  UpdateMenus();
}

void Window::SetSystemMenuItems(std::vector<SystemMenuItem> items) {
  system_menu_items_ = std::move(items);
  UpdateMenus();
}

void Window::UpdateMenus() {
  if (!shell_window_) {
    shell_window_ = shell_.AddWindow(window_);
  }
  if (shell_window_) {
    shell_window_->SetMenus(has_menu_bar_, system_menu_items_);
  }
}

void Window::ShowSystemMenu() { SDL_ShowWindowSystemMenu(window_, 0, 0); }

Controls::Size Window::GetSize() const {
  int w = 0, h = 0;
  SDL_GetWindowSizeInPixels(window_, &w, &h);
  return Controls::Size{static_cast<uint16_t>(w), static_cast<uint16_t>(h)};
}

void Window::SetRoot(Controls::Control &root) {
  root_ = &root;
  root.SetSize(GetSize());
  root.SetWindowActive(SDL_GetWindowFlags(window_) & SDL_WINDOW_INPUT_FOCUS);
  force_redraw_ = true;
}

void Window::Update() {
  if (force_redraw_ || root_->NeedsRedraw()) {
    force_redraw_ = false;
    Present();
  }
}

void Window::RedrawAll() {
  root_->RequestRedrawAll();
  force_redraw_ = true; // the background too
}

void Window::HandleEvent(const SDL_Event &event, bool blocked) {
  switch (event.type) {
  case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
    if (!blocked && on_close_requested_) {
      on_close_requested_();
    }
    break;

  case kSystemMenuEvent: {
    const auto index = static_cast<std::size_t>(event.user.code);
    if (!blocked && index < system_menu_items_.size() &&
        system_menu_items_[index].on_click) {
      system_menu_items_[index].on_click();
    }
    break;
  }

  case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED:
    root_->SetSize(GetSize());
    force_redraw_ = true;
    break;

  case SDL_EVENT_WINDOW_EXPOSED:
    force_redraw_ = true;
    break;

  case SDL_EVENT_WINDOW_FOCUS_GAINED:
    root_->SetWindowActive(true);
    break;

  case SDL_EVENT_WINDOW_FOCUS_LOST:
    root_->SetWindowActive(false);
    // Alt released in another window never reaches us.
    root_->SetShowMnemonics(false);
    break;

  default:
    // The end of a press from before it was blocked still counts.
    if (!blocked || event.type == SDL_EVENT_MOUSE_BUTTON_UP) {
      HandleInput(event);
    }
    break;
  }
}

void Window::HandleInput(const SDL_Event &event) {
  Event::Payload payload{};
  switch (event.type) {
  case SDL_EVENT_KEY_DOWN:
  case SDL_EVENT_KEY_UP: {
    // Underline the mnemonics while Alt is held.
    if (event.key.key == SDLK_LALT || event.key.key == SDLK_RALT) {
      root_->SetShowMnemonics(event.key.down);
    }
    const auto keysym = ToKeysym(event.key.key, event.key.mod);
    if (!keysym || (event.key.repeat && !MayRepeat(event.key.key))) {
      break;
    }
    payload.key = {.time_msec = ToMsec(event.key.timestamp),
                   .keycode = 0,
                   .keysym = *keysym,
                   .modifiers = ToModifiers(event.key.mod),
                   .pressed = event.key.down};
    float x = 0, y = 0;
    SDL_GetMouseState(&x, &y);
    root_->DispatchInput(
        Controls::Input{Controls::InputType::kKey, payload, ToPoint(x, y)});
    break;
  }

  case SDL_EVENT_TEXT_INPUT:
    SendText(event.text.text);
    break;

  case SDL_EVENT_MOUSE_MOTION:
    payload.motion = {ToMsec(event.motion.timestamp), event.motion.x,
                      event.motion.y, 0, 0};
    DispatchPointer(Controls::Input{Controls::InputType::kMotion, payload,
                                    ToPoint(event.motion.x, event.motion.y)});
    break;

  case SDL_EVENT_MOUSE_BUTTON_DOWN:
  case SDL_EVENT_MOUSE_BUTTON_UP: {
    const auto button = ToEvdevButton(event.button.button);
    if (!button) {
      break;
    }
    payload.button = {ToMsec(event.button.timestamp), *button,
                      event.button.down};
    DispatchPointer(Controls::Input{Controls::InputType::kButton, payload,
                                    ToPoint(event.button.x, event.button.y)});
    break;
  }

  case SDL_EVENT_MOUSE_WHEEL:
    // SDL's y is positive for up.
    payload.scroll = {ToMsec(event.wheel.timestamp), event.wheel.x,
                      -event.wheel.y};
    DispatchPointer(
        Controls::Input{Controls::InputType::kScroll, payload,
                        ToPoint(event.wheel.mouse_x, event.wheel.mouse_y)});
    break;

  default:
    break;
  }
}

void Window::SendText(const char *text) {
  if (SDL_GetModState() & SDL_KMOD_LALT) {
    return; // already sent as a key
  }
  float x = 0, y = 0;
  SDL_GetMouseState(&x, &y);
  for (std::size_t i = 0; text[i] != '\0';) {
    const char32_t c = DecodeUtf8(text, i);
    if (c == U' ') {
      continue; // already sent as a key
    }
    // A press and a release of a key that types it.
    Event::Payload payload{};
    payload.key = {.time_msec = ToMsec(SDL_GetTicksNS()),
                   .keycode = 0,
                   .keysym = xkb_utf32_to_keysym(c),
                   .modifiers = 0,
                   .pressed = true};
    root_->DispatchInput(
        Controls::Input{Controls::InputType::kKey, payload, ToPoint(x, y)});
    payload.key.pressed = false;
    root_->DispatchInput(
        Controls::Input{Controls::InputType::kKey, payload, ToPoint(x, y)});
  }
}

void Window::DispatchPointer(const Controls::Input &input) {
  root_->DispatchInput(input);
  pointer_.Show(root_->GetPointerShapeAt(input.cursor));
}

void Window::Present() {
  const Controls::Size size = GetSize();
  if (size.width == 0 || size.height == 0) {
    return;
  }
  if (!backbuffer_ || backbuffer_->w != size.width ||
      backbuffer_->h != size.height) {
    SDL_DestroySurface(backbuffer_);
    backbuffer_ =
        SDL_CreateSurface(size.width, size.height, SDL_PIXELFORMAT_ARGB8888);
    if (!backbuffer_) {
      SDL_Log("SDL_CreateSurface failed: %s", SDL_GetError());
      return;
    }
    SDL_SetSurfaceBlendMode(backbuffer_, SDL_BLENDMODE_NONE);
  }

  {
    Draw::Canvas cv(static_cast<uint8_t *>(backbuffer_->pixels), backbuffer_->w,
                    backbuffer_->h, backbuffer_->pitch);
    cv.Clear(Draw::Theme::Get().window);
    root_->Paint(cv);
  }

  SDL_Surface *target = SDL_GetWindowSurface(window_);
  if (!target) {
    SDL_Log("SDL_GetWindowSurface failed: %s", SDL_GetError());
    return;
  }
  SDL_BlitSurface(backbuffer_, nullptr, target, nullptr);
  SDL_UpdateWindowSurface(window_);
}

} // namespace NC::Winland::App

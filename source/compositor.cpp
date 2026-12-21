#include "compositor.h"

#include "backend/input/cursor.h"
#include "backend/input/keyboard.h"
#include "backend/shell/toplevel.h"
#include "draw/theme.h"

#include <cstdint>
#include <optional>
#include <print>
#include <utility>

namespace NC::Winland {

using Backend::BackendEventType;
using Backend::Input::CursorEventType;
using Backend::Input::DeviceEventType;
using Backend::Input::DeviceType;
using Backend::Input::KeyboardEventType;
using Backend::Output::OutputEventType;

Compositor::Compositor(Draw::Controls::ThemeFonts fonts,
                       std::string theme_path)
    : theme_path_(std::move(theme_path)), theme_watch_(theme_path_),
      shell_(backend_, std::move(fonts)),
      backend_(Draw::Theme::Get().desktop) {
  backend_.Register(BackendEventType::kNewInputDevice, [this](auto &&args) {
    AddInputDevice(std::move(args.input_device));
    return true;
  });
  backend_.Register(BackendEventType::kNewOutputDevice, [this](auto &&args) {
    AddOutput(std::move(args.output_device));
    return true;
  });
  backend_.Register(BackendEventType::kNewToplevel, [this](auto &&args) {
    std::println("new client window: {}", args.toplevel->GetAppId());
    shell_.AddToplevel(std::move(args.toplevel));
    return true;
  });
  backend_.Register(BackendEventType::kLogOff, [this](auto &&) {
    backend_.Stop();
    return true;
  });
  backend_.SetTheme(Draw::Theme::Get());
  backend_.WatchFd(theme_watch_.GetFd(), [this] { OnThemeFileReady(); });
}

Backend::RunResult Compositor::Run() {
  const Backend::RunResult result = backend_.Run();
  shell_.Detach();
  return result;
}

void Compositor::OnThemeFileReady() {
  if (!theme_watch_.ReadChanges() || !Draw::Theme::Load(theme_path_)) {
    return;
  }
  std::println("theme changed");
  const Draw::Theme &theme = Draw::Theme::Get();
  backend_.SetDesktopColor(theme.desktop);
  backend_.SetTheme(theme);
  shell_.OnThemeChanged();
}

void Compositor::AddInputDevice(
    std::shared_ptr<Backend::Input::Device> device) {
  // Drop devices that were unplugged. (Not from their own kDestroy
  // callback: that would destroy the object while it is notifying.)
  std::erase_if(input_devices_,
                [](const auto &d) { return !d->IsConnected(); });

  std::println("new input device: {}", device->GetName());

  if (device->GetType() == DeviceType::kCursor) {
    device->Register(CursorEventType::kMotion, [this](auto &&args) {
      return shell_.OnPointerMotion(args);
    });
    device->Register(CursorEventType::kButton, [this](auto &&args) {
      return shell_.OnPointerButton(args);
    });
    device->Register(CursorEventType::kScroll, [this](auto &&args) {
      return shell_.OnPointerScroll(args);
    });
  } else if (device->GetType() == DeviceType::kKeyboard) {
    device->Register(KeyboardEventType::kKey,
                     [this](auto &&args) { return shell_.OnKey(args); });
  }

  device->Register(DeviceEventType::kDestroy,
                   [name = device->GetName()](auto &&) {
                     std::println("input device removed: {}", name);
                     return true;
                   });

  input_devices_.push_back(std::move(device));
}

void Compositor::AddOutput(std::shared_ptr<Backend::Output::Output> output) {
  std::erase_if(outputs_, [](const auto &o) { return !o->IsConnected(); });

  std::println("new output: {} {}x{}@{:.2f}Hz", output->GetName(),
               output->GetWidth(), output->GetHeight(),
               output->GetRefresh() / 1000.0);

  output->Register(OutputEventType::kFrame,
                   [this, painted = std::optional<std::uint64_t>{}](
                       auto &&args) mutable {
                     shell_.DrawFrame(painted, args);
                     return true;
                   });
  output->Register(OutputEventType::kDestroy,
                   [this, name = output->GetName()](auto &&) {
                     std::println("output removed: {}", name);
                     OnOutputRemoved();
                     return true;
                   });

  outputs_.push_back(std::move(output));
  // Further outputs don't change the desktop.
  if (outputs_.size() == 1) {
    shell_.SetDesktopSize(outputs_[0]->GetWidth(), outputs_[0]->GetHeight());
  }
}

// Runs in the output's own callback, so it stays in outputs_ until the next
// one is added: erasing it here would destroy it while it is notifying.
void Compositor::OnOutputRemoved() {
  for (const auto &output : outputs_) {
    if (output->IsConnected()) {
      shell_.SetDesktopSize(output->GetWidth(), output->GetHeight());
      return;
    }
  }
  // None left: keep everything as it is until there is one again.
}

} // namespace NC::Winland

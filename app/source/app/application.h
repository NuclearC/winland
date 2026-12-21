#ifndef WINLAND_APP_APPLICATION_H_
#define WINLAND_APP_APPLICATION_H_

#include "app/icons.h"
#include "app/message_dialog.h"
#include "app/pointer.h"
#include "app/shell_client.h"
#include "app/theme_client.h"
#include "app/window.h"
#include "draw/controls/control.h"
#include "draw/controls/dialog.h"
#include "draw/controls/text/theme_fonts.h"
#include "draw/text/font.h"

#include <SDL3/SDL.h>

#include <functional>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace NC::Winland::App {

// A program with a window full of controls (draw/controls): SDL, the theme and
// its fonts, the main window, and the dialogs open in front of it, each modal
// to the one before. A whole program:
//
//   #include "app/application.h"
//   #include "app/main_view.h"
//   #include "draw/controls/label.h"
//
//   #include <xkbcommon/xkbcommon-keysyms.h>
//
//   namespace App = NC::Winland::App;
//   namespace Controls = NC::Winland::Draw::Controls;
//
//   int main() {
//     App::Application app;
//     if (!app.Init("Hello", "hello")) {
//       return 1;
//     }
//     app.SetIcon("PROGM002.PNG");
//     App::Window *window = app.OpenMainWindow("Hello", {320, 200});
//     if (!window) {
//       return 1;
//     }
//     App::MainView view(*window, app.GetFont());
//     Controls::Menu &file = view.AddMenu("&File");
//     view.AddItem(file, "&Greet...",
//                  {Controls::KeyModifier::kCtrl, XKB_KEY_g},
//                  [&] { app.ShowMessage("Greeting", {"Hello!"}); });
//     file.AddSeparator();
//     file.AddItem("E&xit", [&] { app.Quit(); });
//
//     Controls::Label label("Hello, world");
//     label.SetFont(app.GetControlFont());
//     view.SetContent(label);
//     app.Run(view);
//   }
//
// In CMake, link to wlapp. The fonts and icons come from the resources folder,
// wherever the program is started from (see util/resources.h).
//
// Make it first, so that it goes last: it quits SDL.
class Application {
public:
  Application() = default;
  Application(const Application &) = delete;
  Application &operator=(const Application &) = delete;
  ~Application();

  // Starts SDL, and gets the theme from winland, if it is there, and the fonts.
  // Call once, before anything else. `id` is the Wayland app_id. False if it
  // failed, which it logs.
  bool Init(const std::string &name, const std::string &id);

  // The theme's fonts. Controls that have them get the new ones when the theme
  // changes. The normal one is for what is around the content: window titles,
  // menu bars and menus.
  const std::shared_ptr<Draw::Text::Font> &GetFont() const {
    return fonts_.GetNormal();
  }
  // For the items of list and icon views.
  const std::shared_ptr<Draw::Text::Font> &GetLightFont() const {
    return fonts_.GetLight();
  }
  // The light one made bold, for the other controls inside: labels, buttons,
  // edit boxes, and so dialogs.
  const std::shared_ptr<Draw::Text::Font> &GetControlFont() const {
    return fonts_.GetLightBold();
  }
  ShellClient &GetShell() { return shell_; }

  // The icon of our windows, for when they are minimized: a file of
  // resources/icons, e.g. "PROGM001.PNG". Without one, winland chooses.
  // Call it before opening them.
  void SetIcon(const std::string &name) { icon_ = GetIcon(name); }

  // ---- Windows -------------------------------------------------------------

  // Opens the main window. Null if that failed.
  Window *OpenMainWindow(const std::string &title, Draw::Controls::Size size);
  // Opens a window for the dialog. Until it closes, the others get no input.
  // Does nothing if the dialog is open, or there is no main window. The dialog
  // must not be destroyed while it is open.
  void OpenDialog(Draw::Controls::Dialog &dialog);
  // The same, and destroys the dialog once it has closed.
  void OpenDialog(std::unique_ptr<Draw::Controls::Dialog> dialog);
  // Opens a dialog saying something. Returns at once.
  void ShowMessage(const std::string &title,
                   const std::vector<std::string> &lines);
  // Opens a dialog asking whether to go on. Returns at once; calls `on_ok` if
  // the user chooses OK.
  void Confirm(const std::string &title, const std::vector<std::string> &lines,
               std::function<void()> on_ok);

  // ---- Running -------------------------------------------------------------

  // Shows `root` in the main window, until that is closed or Quit is called.
  void Run(Draw::Controls::Control &root);
  // Called when the theme has changed, before everything is drawn again: to lay
  // out again what depends on the fonts, unless the controls do that.
  void SetOnThemeChanged(std::function<void()> on_theme_changed) {
    on_theme_changed_ = std::move(on_theme_changed);
  }
  // Calls it once the event being handled is done with: for what can't be done
  // from inside a control's callback, e.g. destroying that control. Only for
  // the main thread.
  void CallLater(std::function<void()> callback) {
    later_.push_back(std::move(callback));
  }
  // Makes Run return. For use in the controls' callbacks.
  void Quit() { running_ = false; }

private:
  struct Sdl {
    bool initialized = false;
    ~Sdl() {
      if (initialized) {
        SDL_Quit();
      }
    }
  };

  struct OpenWindow {
    std::unique_ptr<Window> window;
    Window *owner = nullptr;                  // null for the main window
    Draw::Controls::Dialog *dialog = nullptr; // the same
    // Set if the dialog is ours to destroy.
    std::unique_ptr<Draw::Controls::Dialog> owned_dialog;
  };

  // False if it didn't open.
  bool OpenDialogWindow(Draw::Controls::Dialog &dialog);
  void HandleEvent(const SDL_Event &event);
  void OnThemeChanged();
  // Destroys the dialogs' windows that were closed.
  void RemoveClosed();
  void RunLater();

  Sdl sdl_; // first, so it quits after the rest is gone
  ThemeClient theme_;
  ShellClient shell_;
  Draw::Controls::ThemeFonts fonts_;
  Pointer pointer_;
  std::shared_ptr<const Draw::Buffer> icon_; // null without one
  std::vector<OpenWindow> windows_; // the main window first, owners before
                                    // the dialogs in front of them
  std::function<void()> on_theme_changed_;
  std::vector<std::function<void()>> later_; // see CallLater
  bool running_ = false;
};

} // namespace NC::Winland::App

#endif

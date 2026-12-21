#ifndef WINLAND_DRAW_CONTROLS_MENU_BAR_H_
#define WINLAND_DRAW_CONTROLS_MENU_BAR_H_

#include "draw/controls/menu.h"
#include "draw/controls/menu/menu_title.h"
#include "draw/controls/text/font_control.h"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace NC::Winland::Draw::Controls {

class Frame;

// A row of menu titles along the top of a window, each dropping down a Menu.
//
//   MenuBar bar;
//   bar.SetFont(font);
//   Menu &file = bar.AddMenu("File");
//   file.AddItem("Open", std::bind_front(&Editor::Open, &editor));
//   file.AddItem("Exit", std::bind_front(&Editor::Exit, &editor));
//   bar.SetParent(&window);
//   bar.SetBounds({0, 0}, {width, bar.GetPreferredHeight()});
//
// Pressing the left button on a title opens its menu below it, highlighting
// the title. While one is open:
//  - moving the pointer onto another title opens that one instead;
//  - pressing its own title again closes it;
//  - Left / Right open the neighbouring menu.
// With the keyboard, while the window the bar is in is active:
//  - pressing and releasing Alt highlights the first title. Left / Right then
//    move along the titles, and Down, Up or Enter opens the menu. Escape, Alt
//    or a mouse button leaves the bar;
//  - a title's mnemonic opens its menu: with Alt at any time, or on its own
//    while a title is highlighted;
//  - Escape in an open menu goes back to its title;
//  - Left from the first title leads to the system menus, as if they were
//    titles before it: those of the active child frames in the window, from
//    the innermost one out, then that of the frame the bar is in.
// Otherwise the menu behaves as usual (see Menu): choosing an item or
// pressing elsewhere closes it.
//
// The bar owns its menus and gives them its font. It uses their close
// callback and input filter, so don't set those.
class MenuBar : public FontControl {
public:
  MenuBar();
  ~MenuBar() override;

  // Appends a title and returns its (empty) menu, to add the items to.
  Menu &AddMenu(std::string title);

  // Greys a title out; a disabled title's menu can't be opened. Closes it if
  // it is open. Does nothing if `index` is out of range.
  void SetMenuEnabled(size_t index, bool enabled);
  size_t GetMenuCount() const { return titles_.size(); }
  Menu &GetMenu(size_t index);

  // Opens the menu at `index`, closing any other. False if there is none
  // or its title is disabled.
  bool OpenMenu(size_t index);
  // Closes whichever menu is open.
  void CloseMenu();
  bool IsMenuOpen() const { return open_ != nullptr; }

  // The height that fits the titles with the current font, including the
  // line under them.
  uint16_t GetPreferredHeight() const;

  // Room kept free at the left and right ends, for controls of someone
  // else's put there, e.g. a maximized child frame's system menu box and
  // caption buttons (see Frame::SetMenuBarHost). The titles start after the
  // left one.
  void SetReservedEnds(int left, int right);
  int GetReservedLeft() const { return reserved_left_; }
  int GetReservedRight() const { return reserved_right_; }
  // The height of the bar above its line.
  int GetTitleHeight() const;

  bool IsTopBar() const override { return true; }

  // ---- System menus --------------------------------------------------------

  // For a bar that isn't in a Frame but at the top of a window someone else
  // gives its frame, e.g. the compositor: `on_open` should have them open the
  // window's system menu.
  void SetOnOpenWindowMenu(std::function<void()> on_open) {
    on_open_window_menu_ = std::move(on_open);
  }

  // For Frame: it is going away, or leaving the bar, while its box is selected
  // here (see Frame::SetSelectingBar).
  void ForgetFrame(const Frame &frame);
  // For Frame: a key pressed in its open system menu. Returns whether the bar
  // used it, to go on to the next menu or back to the frame's box.
  bool OnSystemMenuKey(Frame &frame, std::uint32_t keysym);

protected:
  void Draw(Canvas &cv) override;
  // The bar is opaque: pointer input on it that nothing handled stops here.
  bool OnMotion(const Input & /*input*/) override { return true; }
  // Opens menus on a press on a title.
  bool OnButton(const Input &input) override;
  void OnResized() override { Layout(); }
  void OnFontChanged() override;
  bool OnKey(const Input &input) override;
  void OnKeyCaptureLost() override { LeaveStop(); }
  void OnWindowActiveChanged() override;

private:
  // Places the titles left to right, each as wide as its text.
  void Layout();
  bool Open(MenuTitle *title);
  // `title`'s menu closed, for whatever reason.
  void OnMenuClosed(MenuTitle *title);

  // ---- Keyboard ------------------------------------------------------------

  // Where Left and Right lead: a title, the box of a frame's system menu, or
  // the system menu of a window that isn't a Frame (neither set).
  struct Stop {
    MenuTitle *title = nullptr;
    Frame *frame = nullptr;

    bool IsWindowMenu() const { return !title && !frame; }
    bool operator==(const Stop &) const = default;
  };
  // Left to right. Only those that can be used now.
  std::vector<Stop> GetStops() const;
  Stop GetNextStop(Stop const &from, int direction) const;

  // Highlights the stop without opening it, and takes all keys until
  // LeaveStop.
  void SelectStop(Stop const &stop);
  void LeaveStop();
  void SetStopHighlighted(Stop const &stop, bool highlighted);
  // Keys while a stop is selected that way.
  bool OnStopKey(const Input &input);
  // Opens the stop's menu with its first item highlighted.
  void OpenWithKey(Stop const &stop);

  // See input reaching the open menu first; see Menu::SetInputFilter.
  bool FilterMenuInput(const Input &input);
  bool FilterMenuMotion(const Input &input);
  bool FilterMenuButton(const Input &input);
  bool FilterMenuKey(const Input &input);

  std::vector<std::unique_ptr<MenuTitle>> titles_;
  // The title whose menu is open.
  MenuTitle *open_ = nullptr;
  // Selected with the keyboard, with no menu of ours open.
  std::optional<Stop> selected_;
  // open_ was opened with the keyboard: mnemonics are shown meanwhile.
  bool opened_with_key_ = false;
  int reserved_left_ = 0, reserved_right_ = 0;
  std::function<void()> on_open_window_menu_;
};

} // namespace NC::Winland::Draw::Controls

#endif

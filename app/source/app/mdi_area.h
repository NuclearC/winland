#ifndef WINLAND_APP_MDI_AREA_H_
#define WINLAND_APP_MDI_AREA_H_

#include "draw/buffer.h"
#include "draw/controls/control.h"
#include "draw/controls/frame.h"
#include "draw/controls/icon_view.h"
#include "draw/controls/menu.h"
#include "draw/controls/menu_bar.h"
#include "draw/controls/scroll_area.h"
#include "draw/controls/text/font_control.h"
#include "draw/text/font.h"

#include <functional>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace NC::Winland::App {

// The part of a program's window with windows of its own in it, as Program
// Manager's groups (MDI, the multiple document interface). It scrolls if they
// don't fit. Minimized ones are icons along the bottom; a maximized one puts
// its buttons in the program's menu bar.
//
//   MdiArea area(menu_bar, GetIcon("PROGM004.PNG"));
//   area.SetFont(app.GetFont());
//   area.SetIconFont(app.GetLightFont());
//   Frame frame(Controls::SW_NORMAL | Controls::FrameFlag::kChild);
//   area.Add(frame);
//
// Keys: Ctrl+F4 closes the active window, and Ctrl+Tab or Ctrl+F6 goes to the
// next.
//
// The area uses the frames' callbacks for minimizing, closing and becoming
// active, so don't set those. The others are free.
class MdiArea : public Draw::Controls::FontControl {
public:
  using Frame = Draw::Controls::Frame;

  // `icon` stands for minimized windows. Not needed if none of the frames has
  // FrameFlag::kMinimizeBox: those can't be minimized. The bar must outlive the
  // area and the frames.
  MdiArea(Draw::Controls::MenuBar &menu_bar,
          std::shared_ptr<const Draw::Buffer> icon = nullptr);

  // Of the icons' labels. SetFont is for their menu.
  void SetIconFont(std::shared_ptr<Draw::Text::Font> font);

  // ---- Windows -------------------------------------------------------------

  // Puts a frame in, in front and active, a bit further down than the one
  // before. Not owned.
  void Add(Frame &frame);
  // Takes it out again, minimized or not, and activates the next one. Call it
  // before destroying the frame.
  void Remove(Frame &frame);

  // Hides the frame and puts an icon for it at the bottom.
  void Minimize(Frame &frame);
  // Brings the frame to the front, out of its icon if it is minimized.
  void Show(Frame &frame);
  // Activates the one furthest back, so calling it again and again goes through
  // all. Leaves out minimized ones.
  void ShowNext();
  // Shows the window whose icon is selected, if there is one.
  void OpenSelectedIcon() { icons_.OpenSelected(); }
  // Call when the frame's text changed, for its icon.
  void UpdateLabel(Frame &frame);

  // The one with the highlighted caption; null if all are minimized.
  Frame *GetActive() const;
  // The one that has its buttons in the menu bar, if any.
  Frame *GetMaximized() const;
  // Those that aren't minimized, bottom to top.
  std::vector<Frame *> GetOpen() const;

  // Calls back when a window becomes active or stops being that.
  void
  SetOnActiveChanged(std::function<void(Frame &, bool active)> on_changed) {
    on_active_changed_ = std::move(on_changed);
  }
  // Called when the user closes a window. It may be in the middle of handling
  // input: destroy it later (Application::CallLater). Without a callback,
  // windows can't go away: closing one minimizes it.
  void SetOnClose(std::function<void(Frame &)> on_close);

  // ---- Arranging -----------------------------------------------------------

  // Those that aren't minimized: each a bit further down than the one behind.
  void Cascade();
  // Side by side, over the whole area.
  void Tile();

protected:
  void OnResized() override;
  void OnFontChanged() override;
  bool OnKey(const Draw::Controls::Input &input) override;

private:
  void Close(Frame &frame);
  // Either a window is active or the icon of a minimized one is selected, not
  // both.
  void Deactivate();
  // After one went away: activates the topmost, or selects an icon.
  void ActivateSome();
  void OpenIconMenu(Frame &frame, Draw::Controls::Point cursor);
  void RestoreFromIcon();
  void MaximizeFromIcon();
  void CloseFromIcon();

  void LayoutIcons();
  // Gives a new window its first bounds.
  void PlaceNew(Frame &frame);
  // The part above the icons.
  Draw::Controls::Size GetOpenArea() const;

  Draw::Controls::MenuBar &menu_bar_;
  std::shared_ptr<const Draw::Buffer> icon_;
  std::function<void(Frame &, bool)> on_active_changed_;
  std::function<void(Frame &)> on_close_;

  // Behind the workspace, so the icons show (and can be clicked) where no
  // window is, and don't scroll.
  Draw::Controls::IconView icons_;
  Draw::Controls::ScrollArea workspace_; // holds the frames
  std::vector<Frame *> frames_;
  std::vector<Frame *> unplaced_; // added before the area had a size
  int placed_count_ = 0;

  // Shared by the icons; opened for icon_menu_frame_.
  Draw::Controls::Menu icon_menu_;
  Draw::Controls::MenuItem *icon_menu_maximize_ = nullptr;
  Frame *icon_menu_frame_ = nullptr;
};

} // namespace NC::Winland::App

#endif

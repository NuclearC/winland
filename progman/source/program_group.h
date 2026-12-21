#ifndef PROGMAN_PROGRAM_GROUP_H_
#define PROGMAN_PROGRAM_GROUP_H_

#include "draw/controls/frame.h"
#include "draw/controls/icon_view.h"
#include "draw/controls/menu.h"
#include "draw/controls/scroll_view.h"
#include "draw/text/font.h"
#include "programs.h"

#include <functional>
#include <memory>
#include <utility>
#include <vector>

namespace Progman {

// A window inside Program Manager with the icons of some programs. A double
// click on one starts it.
class ProgramGroup {
public:
  // `fonts` as ProgramManager's.
  ProgramGroup(
      ProgramList list,
      std::vector<std::shared_ptr<NC::Winland::Draw::Text::Font>> fonts);
  ProgramGroup(const ProgramGroup &) = delete;
  ProgramGroup &operator=(const ProgramGroup &) = delete;

  NC::Winland::Draw::Controls::Frame &GetFrame() { return frame_; }
  const std::string &GetTitle() const { return frame_.GetText(); }

  // Starts the selected program, if there is one.
  void LaunchSelected();

  // Called after the window was laid out again: moved, resized, maximized or
  // restored.
  void SetOnLayoutChanged(std::function<void()> on_layout_changed) {
    on_layout_changed_ = std::move(on_layout_changed);
  }

private:
  // Makes the scroll view fill the client area.
  void LayoutView();
  void BuildMenu();
  // Opens the menu for the program right-clicked, which is selected by now.
  void OpenMenu(NC::Winland::Draw::Controls::Point cursor);

  std::vector<Program> programs_; // same order as in the view
  NC::Winland::Draw::Controls::Frame frame_;
  NC::Winland::Draw::Controls::ScrollView scroll_; // fills the client area
  NC::Winland::Draw::Controls::IconView view_;     // in scroll_
  NC::Winland::Draw::Controls::Menu menu_;         // for the selected program
  std::function<void()> on_layout_changed_;
};

} // namespace Progman

#endif

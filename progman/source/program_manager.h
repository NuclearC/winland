#ifndef PROGMAN_PROGRAM_MANAGER_H_
#define PROGMAN_PROGRAM_MANAGER_H_

#include "app/about_dialog.h"
#include "app/mdi_area.h"
#include "draw/controls/control.h"
#include "draw/controls/dialog.h"
#include "draw/controls/frame.h"
#include "draw/controls/menu_bar.h"
#include "draw/text/font.h"
#include "program_group.h"
#include "programs.h"
#include "run_dialog.h"

#include <functional>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace Progman {

// Everything inside the main window, as the root of the controls: the menu
// bar, and below it the program groups.
//
// Doesn't know about SDL: give it a size, input and a canvas to paint on.
class ProgramManager : public NC::Winland::Draw::Controls::Control {
public:
  // `fonts`: the normal one (titles, menus), the light one (icons), and the
  // control one (dialogs).
  ProgramManager(
      std::vector<ProgramList> lists,
      std::vector<std::shared_ptr<NC::Winland::Draw::Text::Font>> fonts);

  // Called with the title of the maximized group whenever that changes, or
  // an empty string when none is: the window title should name it, as
  // "Program Manager - [Main]".
  void SetOnMaximizedGroupChanged(
      std::function<void(const std::string &title)> on_changed) {
    on_maximized_group_changed_ = std::move(on_changed);
  }

  // Called by File > Exit.
  void SetOnExit(std::function<void()> on_exit) {
    on_exit_ = std::move(on_exit);
  }

  // Called to show a dialog in a window of its own, modal to ours.
  void SetOnOpenDialog(
      std::function<void(NC::Winland::Draw::Controls::Dialog &)> on_open) {
    on_open_dialog_ = std::move(on_open);
  }

  // Called to open the system menu of the window, when the user goes there
  // from the menu bar with the keyboard.
  void SetOnOpenWindowMenu(std::function<void()> on_open) {
    menu_bar_.SetOnOpenWindowMenu(std::move(on_open));
  }

  // Places the menu bar and the groups. Call when the font changed.
  void Layout();

protected:
  void OnResized() override;
  // The shortcuts: keys that no open menu took end up here.
  bool OnInput(const NC::Winland::Draw::Controls::Input &input) override;

private:
  void BuildMenus();

  // ---- Commands ------------------------------------------------------------

  // Starts the program selected in the active group, or opens the minimized
  // group whose icon is selected.
  void OpenSelected();
  void OpenDialog(NC::Winland::Draw::Controls::Dialog &dialog);
  void Exit();

  // ---- Groups --------------------------------------------------------------

  // The group with the highlighted caption; null if all are minimized.
  ProgramGroup *GetActiveGroup();
  void OnActiveChanged(NC::Winland::Draw::Controls::Frame &frame, bool active);
  // Calls on_maximized_group_changed_ if the maximized group changed.
  void UpdateMaximizedGroup();

  std::vector<std::shared_ptr<NC::Winland::Draw::Text::Font>> fonts_;
  std::function<void()> on_exit_;
  std::function<void(NC::Winland::Draw::Controls::Dialog &)> on_open_dialog_;
  std::function<void(const std::string &)> on_maximized_group_changed_;
  std::string maximized_group_; // its title; empty if none

  NC::Winland::Draw::Controls::MenuBar menu_bar_;
  NC::Winland::App::MdiArea area_; // holds the groups
  std::vector<std::unique_ptr<ProgramGroup>> groups_;
  // Those of the groups in the Window menu, in the same order.
  std::vector<NC::Winland::Draw::Controls::MenuItem *> group_items_;
  // Not in this tree: they have windows of their own.
  RunDialog run_dialog_;
  NC::Winland::App::AboutDialog about_dialog_;
};

} // namespace Progman

#endif

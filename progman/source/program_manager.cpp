#include "program_manager.h"

#include "app/icons.h"

#include <cstddef>
#include <functional>
#include <string>
#include <utility>

#include <xkbcommon/xkbcommon-keysyms.h>

namespace Progman {

namespace App = NC::Winland::App;
namespace Controls = NC::Winland::Draw::Controls;
using NC::Winland::App::GetIcon;

using Controls::Frame;
using Controls::Input;
using Controls::InputType;
using Controls::Menu;

namespace {

constexpr const char *kGroupIcon = "PROGM004.PNG";

// Adds an item shown greyed out: there, but not possible yet.
void AddLater(Menu &menu, const char *text, const char *shortcut = "") {
  auto &item = menu.AddItem(text);
  item.SetShortcutText(shortcut);
  item.SetEnabled(false);
}

} // namespace

ProgramManager::ProgramManager(
    std::vector<ProgramList> lists,
    std::vector<std::shared_ptr<NC::Winland::Draw::Text::Font>> fonts)
    : fonts_(std::move(fonts)), area_(menu_bar_, GetIcon(kGroupIcon)),
      run_dialog_(fonts_.front()),
      about_dialog_("Program Manager", "The shell of Winland",
                    GetIcon("PROGM001.PNG"), fonts_.front()) {
  menu_bar_.SetFont(fonts_.front());
  menu_bar_.SetParent(this);
  area_.SetFont(fonts_.front());
  area_.SetIconFont(fonts_[1]);
  area_.SetParent(this);

  for (ProgramList &list : lists) {
    auto &group = *groups_.emplace_back(
        std::make_unique<ProgramGroup>(std::move(list), fonts_));
    group.SetOnLayoutChanged(
        std::bind_front(&ProgramManager::UpdateMaximizedGroup, this));
    area_.Add(group.GetFrame());
  }
  BuildMenus();
  area_.SetOnActiveChanged(
      std::bind_front(&ProgramManager::OnActiveChanged, this));

  // Start with just the first group open.
  for (std::size_t i = 1; i < groups_.size(); ++i) {
    area_.Minimize(groups_[i]->GetFrame());
  }
  if (!groups_.empty()) {
    area_.Show(groups_.front()->GetFrame());
    group_items_.front()->SetChecked(true); // it may have been active already
  }
}

void ProgramManager::BuildMenus() {
  Menu &file = menu_bar_.AddMenu("&File");
  AddLater(file, "&New...");
  file.AddItem("&Open", std::bind_front(&ProgramManager::OpenSelected, this))
      .SetShortcutText("Enter");
  AddLater(file, "&Delete", "Del");
  AddLater(file, "&Properties...", "Alt+Enter");
  file.AddSeparator();
  file.AddItem("&Run...", std::bind_front(&ProgramManager::OpenDialog, this,
                                          std::ref(run_dialog_)));
  file.AddSeparator();
  file.AddItem("E&xit", std::bind_front(&ProgramManager::Exit, this));

  Menu &options = menu_bar_.AddMenu("&Options");
  AddLater(options, "&Auto Arrange");
  AddLater(options, "&Minimize on Use");

  Menu &window = menu_bar_.AddMenu("&Window");
  window.AddItem("&Cascade", std::bind_front(&App::MdiArea::Cascade, &area_))
      .SetShortcutText("Shift+F5");
  window.AddItem("&Tile", std::bind_front(&App::MdiArea::Tile, &area_))
      .SetShortcutText("Shift+F4");
  AddLater(window, "&Arrange Icons"); // they always are
  window.AddSeparator();
  for (std::size_t i = 0; i < groups_.size(); ++i) {
    ProgramGroup &group = *groups_[i];
    group_items_.push_back(
        &window.AddItem("&" + std::to_string(i + 1) + " " + group.GetTitle(),
                        std::bind_front(&App::MdiArea::Show, &area_,
                                        std::ref(group.GetFrame()))));
  }

  Menu &help = menu_bar_.AddMenu("&Help");
  AddLater(help, "&Contents");
  help.AddSeparator();
  help.AddItem("&About Program Manager...",
               std::bind_front(&ProgramManager::OpenDialog, this,
                               std::ref(about_dialog_)));
}

// ---- Commands --------------------------------------------------------------

void ProgramManager::OpenSelected() {
  if (ProgramGroup *group = GetActiveGroup()) {
    group->LaunchSelected();
  } else {
    area_.OpenSelectedIcon(); // a minimized group
  }
}

void ProgramManager::OpenDialog(Controls::Dialog &dialog) {
  if (on_open_dialog_) {
    on_open_dialog_(dialog);
  }
}

void ProgramManager::Exit() {
  if (on_exit_) {
    on_exit_();
  }
}

// ---- Input -----------------------------------------------------------------

bool ProgramManager::OnInput(const Input &input) {
  if (input.type != InputType::kKey || !input.args.key.pressed) {
    return false;
  }
  const auto &key = input.args.key;
  switch (key.keysym) {
  case XKB_KEY_Return:
  case XKB_KEY_KP_Enter:
    OpenSelected();
    return true;
  case XKB_KEY_F5:
    if (key.modifiers & Controls::KeyModifier::kShift) {
      area_.Cascade();
      return true;
    }
    return false;
  case XKB_KEY_F4:
    if (key.modifiers & Controls::KeyModifier::kShift) {
      area_.Tile();
      return true;
    }
    return false;
  default:
    return false;
  }
}

// ---- Groups ----------------------------------------------------------------

void ProgramManager::OnActiveChanged(Frame &frame, bool active) {
  for (std::size_t i = 0; i < groups_.size(); ++i) {
    if (&groups_[i]->GetFrame() == &frame) {
      group_items_[i]->SetChecked(active);
    }
  }
  UpdateMaximizedGroup(); // it may be minimized, or back
}

void ProgramManager::UpdateMaximizedGroup() {
  const Frame *maximized = area_.GetMaximized();
  std::string title = maximized ? maximized->GetText() : "";
  if (title == maximized_group_) {
    return;
  }
  maximized_group_ = std::move(title);
  if (on_maximized_group_changed_) {
    on_maximized_group_changed_(maximized_group_);
  }
}

ProgramGroup *ProgramManager::GetActiveGroup() {
  const Frame *active = area_.GetActive();
  for (const auto &group : groups_) {
    if (&group->GetFrame() == active) {
      return group.get();
    }
  }
  return nullptr;
}

// ---- Layout ----------------------------------------------------------------

void ProgramManager::OnResized() { Layout(); }

void ProgramManager::Layout() {
  const auto size = GetSize();
  const int top = menu_bar_.GetPreferredHeight();
  menu_bar_.SetBounds(Controls::MakeRect(0, 0, size.width, top));
  area_.SetBounds(Controls::MakeRect(0, top, size.width, size.height - top));
}

} // namespace Progman

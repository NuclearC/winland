#include "program_group.h"

#include "app/icons.h"

#include <functional>
#include <utility>

namespace Progman {

namespace Controls = NC::Winland::Draw::Controls;
using NC::Winland::App::GetIcon;

ProgramGroup::ProgramGroup(
    ProgramList list,
    std::vector<std::shared_ptr<NC::Winland::Draw::Text::Font>> fonts)
    : programs_(std::move(list.programs)),
      frame_(Controls::SW_NORMAL | Controls::FrameFlag::kChild),
      view_(Controls::IconView::Layout::kRows) {
  frame_.SetText(std::move(list.title));
  frame_.SetFont(fonts.front());

  menu_.SetFont(fonts.front());
  BuildMenu();
  view_.SetFont(std::move(fonts.back()));
  scroll_.SetParent(&frame_);
  scroll_.SetContent(view_);
  for (const Program &program : programs_) {
    // The programs never change, so the reference stays good.
    const auto index =
        view_.AddItem(program.name, GetIcon(program.icon),
                      std::bind_front(Launch, std::cref(program)));
    view_.SetOnMenu(index, std::bind_front(&ProgramGroup::OpenMenu, this));
  }
  if (!programs_.empty()) {
    view_.SetSelected(0);
  }
  view_.Focus(); // so the arrow keys work once the group is active

  frame_.SetOnLayoutChanged(std::bind_front(&ProgramGroup::LayoutView, this));
}

void ProgramGroup::LayoutView() {
  scroll_.SetBounds(frame_.GetClientOffset(), frame_.GetClientSize());
  if (on_layout_changed_) {
    on_layout_changed_();
  }
}

void ProgramGroup::BuildMenu() {
  menu_.AddItem("&Open", std::bind_front(&ProgramGroup::LaunchSelected, this))
      .SetShortcutText("Enter");
  menu_.AddSeparator();
  // Not possible yet, as in the File menu.
  auto &remove = menu_.AddItem("&Delete");
  remove.SetShortcutText("Del");
  remove.SetEnabled(false);
  auto &properties = menu_.AddItem("&Properties...");
  properties.SetShortcutText("Alt+Enter");
  properties.SetEnabled(false);
}

void ProgramGroup::OpenMenu(Controls::Point cursor) {
  menu_.Open(view_, cursor);
}

void ProgramGroup::LaunchSelected() {
  if (const auto selected = view_.GetSelected()) {
    Launch(programs_[*selected]);
  }
}

} // namespace Progman

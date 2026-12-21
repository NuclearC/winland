#include "run_dialog.h"

#include "programs.h"

#include <algorithm>
#include <functional>
#include <string>
#include <utility>

namespace Progman {

namespace Controls = NC::Winland::Draw::Controls;

namespace {

constexpr int kEditWidth = 240;
constexpr int kLabelGap = 3; // between the label and the edit box

} // namespace

RunDialog::RunDialog(std::shared_ptr<NC::Winland::Draw::Text::Font> font)
    : Dialog("Run", std::move(font)), label_("Command Line:") {
  Layout();

  command_.SetOnChange(std::bind_front(&RunDialog::UpdateOk, this));
  command_.SetOnSubmit(std::bind_front(&RunDialog::Run, this));
  ok_.SetText("OK");
  ok_.SetOnClick(std::bind_front(&RunDialog::Run, this));
  cancel_.SetText("Cancel");
  cancel_.SetOnClick(std::bind_front(&RunDialog::Close, this));
  SetDefaultButton(ok_);
  UpdateOk();
}

void RunDialog::Layout() {
  const int line = GetLineHeight();
  command_.SetFont(GetFont()); // its height depends on it
  const int edit_height = command_.GetPreferredSize({}).height;
  const int edit_y = kMargin + line + kLabelGap;
  const int buttons_x = kMargin + kEditWidth + kMargin;
  const int cancel_y = kMargin + kButtonHeight + kGap;

  SetClientSize(Controls::MakeSize(
      buttons_x + kButtonWidth + kMargin,
      std::max(edit_y + edit_height, cancel_y + kButtonHeight) + kMargin));
  Add(label_, Controls::MakeRect(kMargin, kMargin, kEditWidth, line));
  Add(command_, Controls::MakeRect(kMargin, edit_y, kEditWidth, edit_height));
  Add(ok_,
      Controls::MakeRect(buttons_x, kMargin, kButtonWidth, kButtonHeight));
  Add(cancel_,
      Controls::MakeRect(buttons_x, cancel_y, kButtonWidth, kButtonHeight));
}

void RunDialog::OnOpened() {
  command_.SelectAll();
  command_.Focus();
}

void RunDialog::UpdateOk() { ok_.SetEnabled(HasCommand()); }

bool RunDialog::HasCommand() const {
  return command_.GetText().find_first_not_of(" \t") != std::string::npos;
}

void RunDialog::Run() {
  if (!HasCommand()) {
    return;
  }
  const std::string &command = command_.GetText();
  Launch(Program{.name = command, .command = command, .icon = {}});
  Close();
}

} // namespace Progman

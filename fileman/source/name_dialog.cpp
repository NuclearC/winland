#include "name_dialog.h"

#include "file_operations.h"

#include <algorithm>
#include <filesystem>
#include <utility>

namespace Fileman {

namespace Controls = NC::Winland::Draw::Controls;

namespace {

constexpr int kEditWidth = 240;
constexpr int kLabelGap = 3;        // between the label and the edit box
constexpr int kMaxNameLength = 255; // bytes, on nearly every file system

} // namespace

NameDialog::NameDialog(std::string title, std::string name, bool keep_extension,
                       std::shared_ptr<NC::Winland::Draw::Text::Font> font,
                       std::function<void(const std::string &)> on_ok)
    : Dialog(std::move(title), std::move(font)), label_("Name:"),
      keep_extension_(keep_extension), on_ok_(std::move(on_ok)) {
  Layout();

  name_.SetMaxLength(kMaxNameLength);
  name_.SetText(std::move(name));
  name_.SetOnChange(std::bind_front(&NameDialog::UpdateOk, this));
  name_.SetOnSubmit(std::bind_front(&NameDialog::Confirm, this));
  ok_.SetText("OK");
  ok_.SetOnClick(std::bind_front(&NameDialog::Confirm, this));
  cancel_.SetText("Cancel");
  cancel_.SetOnClick(std::bind_front(&NameDialog::Close, this));
  SetDefaultButton(ok_);
  UpdateOk();
}

void NameDialog::Layout() {
  const int line = GetLineHeight();
  name_.SetFont(GetFont()); // its height depends on it
  const int edit_height = name_.GetPreferredSize({}).height;
  const int edit_y = kMargin + line + kLabelGap;
  const int buttons_x = kMargin + kEditWidth + kMargin;
  const int cancel_y = kMargin + kButtonHeight + kGap;

  SetClientSize(Controls::MakeSize(
      buttons_x + kButtonWidth + kMargin,
      std::max(edit_y + edit_height, cancel_y + kButtonHeight) + kMargin));
  Add(label_, Controls::MakeRect(kMargin, kMargin, kEditWidth, line));
  Add(name_, Controls::MakeRect(kMargin, edit_y, kEditWidth, edit_height));
  Add(ok_, Controls::MakeRect(buttons_x, kMargin, kButtonWidth, kButtonHeight));
  Add(cancel_,
      Controls::MakeRect(buttons_x, cancel_y, kButtonWidth, kButtonHeight));
}

void NameDialog::OnOpened() {
  const std::string &name = name_.GetText();
  const std::size_t end =
      keep_extension_ ? std::filesystem::path(name).stem().string().size()
                      : name.size();
  name_.Select(0, end);
  name_.Focus();
}

void NameDialog::UpdateOk() { ok_.SetEnabled(IsFileName(name_.GetText())); }

void NameDialog::Confirm() {
  if (IsFileName(name_.GetText())) {
    Close();
    on_ok_(name_.GetText());
  }
}

} // namespace Fileman

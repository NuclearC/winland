#include "message_dialog.h"

#include <algorithm>
#include <utility>

namespace NC::Winland::App {

namespace Controls = Draw::Controls;

namespace {

constexpr int kSpace = 16; // around the text

} // namespace

MessageDialog::MessageDialog(std::string title,
                             const std::vector<std::string> &lines,
                             std::shared_ptr<Draw::Text::Font> font,
                             Buttons buttons, std::function<void()> on_ok)
    : Dialog(std::move(title), std::move(font)), buttons_(buttons),
      on_ok_(std::move(on_ok)) {
  for (const std::string &line : lines) {
    lines_.push_back(std::make_unique<Controls::Label>(line));
  }
  Layout();

  ok_.SetText("OK");
  ok_.SetOnClick(std::bind_front(&MessageDialog::Confirm, this));
  cancel_.SetText("Cancel");
  cancel_.SetOnClick(std::bind_front(&MessageDialog::Close, this));
  SetDefaultButton(ok_);
}

void MessageDialog::Layout() {
  // As wide as the text, or the buttons.
  const bool has_cancel = buttons_ == Buttons::kOkCancel;
  const int buttons_width =
      has_cancel ? 2 * kButtonWidth + kMargin : kButtonWidth;
  int text_width = buttons_width;
  for (const auto &label : lines_) {
    label->SetFont(GetFont());
    label->SizeToText();
    text_width = std::max<int>(text_width, label->GetSize().width);
  }

  const int row = GetLineHeight() + 2;
  int y = kSpace;
  for (const auto &label : lines_) {
    Add(*label, Controls::MakeRect(kSpace, y, text_width, row));
    y += row;
  }
  y += kSpace;

  const int width = text_width + 2 * kSpace;
  const int ok_x = (width - buttons_width) / 2;
  Add(ok_, Controls::MakeRect(ok_x, y, kButtonWidth, kButtonHeight));
  if (has_cancel) {
    Add(cancel_, Controls::MakeRect(ok_x + kButtonWidth + kMargin, y,
                                    kButtonWidth, kButtonHeight));
  }
  SetClientSize(Controls::MakeSize(width, y + kButtonHeight + kMargin));
}

void MessageDialog::Confirm() {
  Close();
  if (on_ok_) {
    on_ok_();
  }
}

} // namespace NC::Winland::App

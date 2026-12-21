#include "dialog.h"

#include <xkbcommon/xkbcommon-keysyms.h>

#include <utility>

namespace NC::Winland::Draw::Controls {

Dialog::Dialog(std::string title, std::shared_ptr<Text::Font> font) {
  SetText(std::move(title));
  SetFont(std::move(font));
}

void Dialog::Close() {
  if (on_close_) {
    on_close_();
  }
}

void Dialog::OnOpened() {
  if (default_button_) {
    default_button_->Focus();
  }
}

// ---- Content ---------------------------------------------------------------

void Dialog::SetClientSize(Size size) {
  client_size_ = size;
  SetSize(size);
}

void Dialog::Add(Control &control, Rectangle const &bounds) {
  control.SetParent(this);
  control.SetBounds(bounds);
}

void Dialog::Add(FontControl &control, Rectangle const &bounds) {
  control.SetFont(GetFont());
  Add(static_cast<Control &>(control), bounds);
}

void Dialog::SetDefaultButton(Button &button) {
  if (default_button_) {
    default_button_->SetDefault(false);
  }
  default_button_ = &button;
  button.SetDefault(true);
}

// ---- Input -----------------------------------------------------------------

bool Dialog::OnKey(const Input &input) {
  if (MoveFocusWithKey(input)) {
    return true;
  }
  if (!input.IsKeyPress() || input.HasShortcutModifier()) {
    return false;
  }
  const auto keysym = input.args.key.keysym;
  if (IsEnterKey(keysym) && default_button_) {
    default_button_->PerformClick();
    return true;
  }
  if (keysym == XKB_KEY_Escape) {
    Close();
    return true;
  }
  return false;
}

} // namespace NC::Winland::Draw::Controls

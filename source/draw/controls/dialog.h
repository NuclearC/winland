#ifndef WINLAND_DRAW_CONTROLS_DIALOG_H_
#define WINLAND_DRAW_CONTROLS_DIALOG_H_

#include "draw/controls/button.h"
#include "draw/controls/text/font_control.h"
#include "draw/controls/text/text_control.h"
#include "draw/text/font.h"

#include <functional>
#include <memory>
#include <string>
#include <utility>

namespace NC::Winland::Draw::Controls {

// What is in a dialog's window: a root for its controls, with the keys dialogs
// have. The window itself, its frame, and keeping input from the window behind
// are up to whoever shows it. Derive from it for each kind of dialog:
//
//   class NameDialog : public Dialog {
//   public:
//     explicit NameDialog(std::shared_ptr<Text::Font> font)
//         : Dialog("Name", std::move(font)) {
//       SetClientSize({200, 80});
//       Add(name_, MakeRect(8, 8, 184, 20));
//       Add(ok_, MakeRect(64, 48, kButtonWidth, kButtonHeight));
//       ok_.SetText("OK");
//       ok_.SetOnClick([this] { Close(); });
//       SetDefaultButton(ok_);
//     }
//   protected:
//     void OnOpened() override { name_.Focus(); }
//   private:
//     EditBox name_;
//     Button ok_;
//   };
//
// Keys the controls in it have no use for: Enter clicks the default button,
// Escape closes it, and Tab and the arrows move the focus.
//
// Its text (GetText) is the title for the window.
class Dialog : public TextControl {
public:
  // The size its window should have inside the frame.
  Size GetClientSize() const { return client_size_; }

  // ---- For whoever shows it ------------------------------------------------

  // Call each time its window has opened.
  void NotifyOpened() { OnOpened(); }
  // Called by Close, to close the window. It may be in the middle of handling
  // input then.
  void SetOnClose(std::function<void()> on_close) {
    on_close_ = std::move(on_close);
  }

  // Closes the window, if it is open.
  void Close();

protected:
  Dialog(std::string title, std::shared_ptr<Text::Font> font);

  // Sizes (pixels) for dialogs to look alike.
  static constexpr int kMargin = 8; // around the controls
  static constexpr int kGap = 6;    // between them
  static constexpr int kButtonWidth = 72;
  static constexpr int kButtonHeight = 24;

  void SetClientSize(Size size);
  // Puts a control in the dialog, or somewhere else in it. Those that use a
  // font get the dialog's. The order is that of the Tab key.
  //
  // If places depend on the font, do this again in OnFontChanged.
  void Add(Control &control, Rectangle const &bounds);
  void Add(FontControl &control, Rectangle const &bounds);

  // The button Enter clicks, unless the focus is on another one.
  void SetDefaultButton(Button &button);

  // Called each time it opened, to bring the content up to date and focus a
  // control. Focuses the default button by default.
  virtual void OnOpened();

  bool OnKey(const Input &input) override;

private:
  Size client_size_{0, 0};
  Button *default_button_ = nullptr;
  std::function<void()> on_close_;
};

} // namespace NC::Winland::Draw::Controls

#endif

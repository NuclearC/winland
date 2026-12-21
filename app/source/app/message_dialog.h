#ifndef WINLAND_APP_MESSAGE_DIALOG_H_
#define WINLAND_APP_MESSAGE_DIALOG_H_

#include "draw/controls/button.h"
#include "draw/controls/dialog.h"
#include "draw/controls/label.h"
#include "draw/text/font.h"

#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace NC::Winland::App {

// Some lines of text with an OK button, and maybe Cancel. See
// Application::ShowMessage and Confirm, which are easier to use.
class MessageDialog : public Draw::Controls::Dialog {
public:
  enum class Buttons { kOk, kOkCancel };

  // `on_ok`, if any, is called when the user chooses OK, once the dialog has
  // been told to close.
  MessageDialog(std::string title, const std::vector<std::string> &lines,
                std::shared_ptr<Draw::Text::Font> font, Buttons buttons,
                std::function<void()> on_ok = {});

protected:
  void OnFontChanged() override { Layout(); }

private:
  void Layout();
  void Confirm();

  std::vector<std::unique_ptr<Draw::Controls::Label>> lines_;
  Buttons buttons_;
  Draw::Controls::Button ok_, cancel_;
  std::function<void()> on_ok_;
};

} // namespace NC::Winland::App

#endif

#ifndef FILEMAN_NAME_DIALOG_H_
#define FILEMAN_NAME_DIALOG_H_

#include "draw/controls/button.h"
#include "draw/controls/dialog.h"
#include "draw/controls/edit_box.h"
#include "draw/controls/label.h"
#include "draw/text/font.h"

#include <functional>
#include <memory>
#include <string>

namespace Fileman {

// Asks for the name of a file or folder.
class NameDialog : public NC::Winland::Draw::Controls::Dialog {
public:
  // Starts with `name` there, selected up to its extension if
  // `keep_extension`. `on_ok` gets the new name, which is a valid one, once
  // the dialog has been told to close.
  NameDialog(std::string title, std::string name, bool keep_extension,
             std::shared_ptr<NC::Winland::Draw::Text::Font> font,
             std::function<void(const std::string &name)> on_ok);

protected:
  void OnOpened() override;
  void OnFontChanged() override { Layout(); }

private:
  void Layout();
  // Greys out OK while the name is none.
  void UpdateOk();
  void Confirm();

  NC::Winland::Draw::Controls::Label label_;
  NC::Winland::Draw::Controls::EditBox name_;
  NC::Winland::Draw::Controls::Button ok_, cancel_;
  bool keep_extension_;
  std::function<void(const std::string &)> on_ok_;
};

} // namespace Fileman

#endif

#ifndef PROGMAN_RUN_DIALOG_H_
#define PROGMAN_RUN_DIALOG_H_

#include "draw/controls/button.h"
#include "draw/controls/dialog.h"
#include "draw/controls/edit_box.h"
#include "draw/controls/label.h"
#include "draw/text/font.h"

#include <memory>

namespace Progman {

// File > Run...: for typing a command line to start. OK or Enter starts it and
// closes the dialog. The last command line is still there the next time,
// selected.
class RunDialog : public NC::Winland::Draw::Controls::Dialog {
public:
  explicit RunDialog(std::shared_ptr<NC::Winland::Draw::Text::Font> font);

protected:
  void OnOpened() override;
  void OnFontChanged() override { Layout(); }

private:
  void Layout();
  // Greys out OK while there is nothing to start.
  void UpdateOk();
  bool HasCommand() const;
  void Run();

  NC::Winland::Draw::Controls::Label label_;
  NC::Winland::Draw::Controls::EditBox command_;
  NC::Winland::Draw::Controls::Button ok_;
  NC::Winland::Draw::Controls::Button cancel_;
};

} // namespace Progman

#endif

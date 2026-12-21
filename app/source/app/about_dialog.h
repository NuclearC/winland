#ifndef WINLAND_APP_ABOUT_DIALOG_H_
#define WINLAND_APP_ABOUT_DIALOG_H_

#include "draw/buffer.h"
#include "draw/controls/button.h"
#include "draw/controls/dialog.h"
#include "draw/controls/image.h"
#include "draw/controls/label.h"
#include "draw/text/font.h"

#include <memory>
#include <string>

namespace NC::Winland::App {

// Help > About...: what the program is, and what it runs on.
//
//   app.OpenDialog(std::make_unique<AboutDialog>(
//       "File Manager", "Files and folders of Winland",
//       GetIcon("WINFI001.PNG"), app.GetControlFont()));
class AboutDialog : public Draw::Controls::Dialog {
public:
  // `program` is its name, and `description` a line about it.
  AboutDialog(const std::string &program, std::string description,
              std::shared_ptr<const Draw::Buffer> icon,
              std::shared_ptr<Draw::Text::Font> font);

protected:
  // Looks up the system's details again.
  void OnOpened() override;
  void OnFontChanged() override { Layout(); }

private:
  void Layout();

  Draw::Controls::Image icon_;
  Draw::Controls::Label name_, description_;
  Draw::Controls::Label line_; // empty: a black line
  Draw::Controls::Label system_, memory_;
  Draw::Controls::Button ok_;
};

} // namespace NC::Winland::App

#endif

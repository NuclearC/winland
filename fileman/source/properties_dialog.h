#ifndef FILEMAN_PROPERTIES_DIALOG_H_
#define FILEMAN_PROPERTIES_DIALOG_H_

#include "draw/controls/button.h"
#include "draw/controls/dialog.h"
#include "draw/controls/label.h"
#include "draw/text/font.h"

#include <filesystem>
#include <memory>
#include <string>
#include <vector>

namespace Fileman {

// File > Properties: what a file or folder is, where, how big, when it was
// changed, and whose it is. Looked up once, when it is made.
class PropertiesDialog : public NC::Winland::Draw::Controls::Dialog {
public:
  PropertiesDialog(const std::filesystem::path &path,
                   std::shared_ptr<NC::Winland::Draw::Text::Font> font);

protected:
  void OnFontChanged() override { Layout(); }

private:
  using Label = NC::Winland::Draw::Controls::Label;

  // A name and its value, or a line between groups of them.
  struct Row {
    std::unique_ptr<Label> name, value; // both null for a line
    std::unique_ptr<Label> line;
  };

  void AddRow(std::string name, std::string value);
  void AddLine();
  void Layout();

  std::vector<Row> rows_;
  NC::Winland::Draw::Controls::Button ok_;
};

} // namespace Fileman

#endif

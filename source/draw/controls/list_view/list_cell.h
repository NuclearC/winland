#ifndef WINLAND_DRAW_CONTROLS_LIST_VIEW_LIST_CELL_H_
#define WINLAND_DRAW_CONTROLS_LIST_VIEW_LIST_CELL_H_

#include "draw/buffer.h"
#include "draw/canvas.h"
#include "draw/controls/geometry.h"
#include "draw/controls/text/text_cache.h"
#include "draw/text/font.h"

#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace NC::Winland::Draw::Controls {

// Which side of its column a cell keeps to.
enum class CellAlign { kLeft, kRight };

// What a cell is given to draw itself with.
struct CellPaint {
  Canvas &cv;
  // Where it goes, canvas coordinates: its column across, inside the padding,
  // and the row's height. The canvas is clipped to it.
  Rectangle bounds;
  const std::shared_ptr<Text::Font> &font; // the list's; not null
  Color const &text_color; // for the row as it is: selected, disabled
  CellAlign align;
  bool selected;
  bool enabled;
};

// What shows in one column of one row of a ListView. Derive from it to draw
// something else there, then put it in a ListRow:
//
//   class SwatchCell : public ListCell {
//   public:
//     int GetWidth(const FontPtr &) const override { return 12; }
//     void Draw(CellPaint const &p) const override {
//       p.cv.FillRect(color_, CenterIn(p.bounds, 12, 12));
//     }
//     ...
//   };
//
// The list measures a cell when it gets it and when the font changes. To change
// one that is in a list already, replace it with ListView::SetCell, or call
// ListView::NoteRowChanged after changing it.
class ListCell {
public:
  using FontPtr = std::shared_ptr<Text::Font>;

  virtual ~ListCell() = default;

  // What typing in the list goes by, for the first column. Empty by default.
  virtual const std::string &GetText() const;
  // How much room it wants, without the padding. `font` may be null.
  virtual int GetWidth(const FontPtr &font) const = 0;
  // How tall it is. Rows are as tall as the tallest cell in the list. The
  // font's line by default.
  virtual int GetHeight(const FontPtr &font) const;
  virtual void Draw(CellPaint const &paint) const = 0;
};

using ListCellPtr = std::shared_ptr<ListCell>;
// The cells of a row, one per column, from the left. Columns without one show
// nothing.
using ListRow = std::vector<ListCellPtr>;

// A line of text.
class TextCell : public ListCell {
public:
  explicit TextCell(std::string text) : text_(std::move(text)) {}

  const std::string &GetText() const override { return text_; }
  int GetWidth(const FontPtr &font) const override;
  void Draw(CellPaint const &paint) const override;

protected:
  int GetTextWidth(const FontPtr &font) const;
  // The text, starting at `x`, centred in the height of `paint.bounds`.
  void DrawText(CellPaint const &paint, int x) const;

private:
  std::string text_;
  mutable TextCache rendered_;
};

// A picture, e.g. a 16 by 16 icon, with text after it.
class IconTextCell : public TextCell {
public:
  IconTextCell(std::shared_ptr<const Buffer> icon, std::string text)
      : TextCell(std::move(text)), icon_(std::move(icon)) {}

  int GetWidth(const FontPtr &font) const override;
  int GetHeight(const FontPtr &font) const override;
  void Draw(CellPaint const &paint) const override;

private:
  static constexpr int kGap = 3; // between the icon and the text

  int GetIconWidth() const { return icon_ ? icon_->GetWidth() : 0; }

  std::shared_ptr<const Buffer> icon_;
};

// The usual cells: a row of texts.
inline ListCellPtr MakeTextCell(std::string text) {
  return std::make_shared<TextCell>(std::move(text));
}
ListRow MakeTextRow(std::vector<std::string> texts);

} // namespace NC::Winland::Draw::Controls

#endif

#ifndef WINLAND_DRAW_CONTROLS_ICON_VIEW_ICON_ITEM_H_
#define WINLAND_DRAW_CONTROLS_ICON_VIEW_ICON_ITEM_H_

#include "draw/buffer.h"
#include "draw/canvas.h"
#include "draw/controls/geometry.h"
#include "draw/controls/icon_view/icon_grid.h"
#include "draw/controls/icon_view/icon_metrics.h"
#include "draw/controls/text/wrapped_text_cache.h"
#include "draw/text/font.h"

#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace NC::Winland::Draw::Controls {

// An item of an IconView: an icon with a label under it, and what happens
// when it is used. Knows how it looks in a cell, but not where its cell is;
// the view does.
class IconItem {
public:
  using FontPtr = std::shared_ptr<Text::Font>;

  IconItem(std::string label, std::shared_ptr<const Buffer> icon,
           std::function<void()> on_open)
      : label_(std::move(label)), icon_(std::move(icon)),
        on_open_(std::move(on_open)) {}

  const std::string &GetLabel() const { return label_; }
  void SetLabel(std::string label);
  void SetIcon(std::shared_ptr<const Buffer> icon) { icon_ = std::move(icon); }

  // Copy these before calling them: they may remove the item.
  const std::function<void()> &GetOnOpen() const { return on_open_; }
  const std::function<void(Point)> &GetOnMenu() const { return on_menu_; }
  void SetOnMenu(std::function<void(Point)> on_menu) {
    on_menu_ = std::move(on_menu);
  }

  const void *GetKey() const { return key_; }
  void SetKey(const void *key) { key_ = key; }

  bool IsMovable() const { return movable_; }
  void SetMovable(bool movable) { movable_ = movable; }

  // Where its cell is when the layout is free, relative to the view. None
  // until the item is put somewhere.
  const std::optional<Point> &GetPosition() const { return position_; }
  void SetPosition(Point position) { position_ = position; }

  // ---- In a cell (canvas coordinates) --------------------------------------

  // With `full_label`, the whole label shows, however long it is: it can reach
  // out of the cell at the bottom, and is clipped where the view ends.
  // Otherwise it is cut short to fit the cell.

  // True if `p` is on the icon or label.
  bool HitTest(const FontPtr &font, CellPosition cell,
               bool full_label, Point p) const;
  // `text_color` is for the label while not selected.
  void Draw(Canvas &cv, const FontPtr &font, CellPosition cell,
            bool full_label, bool selected, bool focused,
            Color const &text_color) const;

private:
  // The box around the label. Empty without one.
  Rectangle GetLabelBox(const FontPtr &font, CellPosition cell,
                        bool full_label) const;
  // The label wrapped and rendered, top to bottom: all of it, or what fits
  // the cell.
  const std::vector<Text::RenderedText> &GetLines(const FontPtr &font,
                                                  bool full) const;

  void DrawIcon(Canvas &cv, CellPosition cell) const;
  void DrawLabel(Canvas &cv, const FontPtr &font, CellPosition cell,
                 bool full_label, bool selected, bool focused,
                 Color const &text_color) const;

  std::string label_;
  std::shared_ptr<const Buffer> icon_;
  std::function<void()> on_open_;
  std::function<void(Point)> on_menu_;
  const void *key_ = nullptr;
  bool movable_ = true;
  std::optional<Point> position_;

  // Made when first needed, so items that never show cost nothing.
  mutable WrappedTextCache short_lines_{IconMetrics::kMaxTextWidth,
                                        IconMetrics::kMaxLabelLines};
  mutable WrappedTextCache full_lines_{IconMetrics::kMaxTextWidth, 0};
};

} // namespace NC::Winland::Draw::Controls

#endif

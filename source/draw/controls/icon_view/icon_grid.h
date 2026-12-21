#ifndef WINLAND_DRAW_CONTROLS_ICON_VIEW_ICON_GRID_H_
#define WINLAND_DRAW_CONTROLS_ICON_VIEW_ICON_GRID_H_

#include "draw/controls/geometry.h"

#include <cstddef>

namespace NC::Winland::Draw::Controls {

// Top-left corner of a cell. Not a Point: with many items it may be out of
// its range.
struct CellPosition {
  int x, y;
};

// The places for cells in an icon view. Everything is relative to the view's
// top-left corner.
class IconGrid {
public:
  enum class Order {
    kRows,    // left to right, then the next row
    kRowsUp,  // left to right along the bottom, then the row above
    kColumns, // top to bottom, then the next column
  };

  IconGrid(Size view, int cell_height, Order order)
      : view_(view), cell_height_(cell_height), order_(order) {}

  // The place of the `slot`th cell. May be outside the view.
  CellPosition GetSlotPosition(std::size_t slot) const;

  // Which of the first `count` slots (at least one) is nearest to a cell at
  // `position`: beyond the last row or column, the one in line with it there.
  std::size_t GetNearestSlot(Point position, std::size_t count) const;

  // The size of the first `count` cells together, from the top-left corner.
  Size GetUsedSize(std::size_t count) const;

  // True if a cell at `cell` sticks out of the view's right edge while there
  // was room for one left of it.
  bool IsPastRightEdge(CellPosition cell) const;
  // `position` moved so that a cell there is inside the view.
  Point ClampToView(int x, int y) const;
  // True if cells at `a` and `b` would cover each other.
  bool Overlap(Point a, Point b) const;

private:
  // The cells go along rows, rather than columns.
  bool IsInRows() const { return order_ != Order::kColumns; }
  // Cells per row (kRows, kRowsUp) or column (kColumns); at least 1.
  int GetCellsPerLine() const;

  Size view_;
  int cell_height_;
  Order order_;
};

} // namespace NC::Winland::Draw::Controls

#endif

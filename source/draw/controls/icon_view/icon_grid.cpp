#include "icon_grid.h"

#include "draw/controls/icon_view/icon_metrics.h"

#include <algorithm>
#include <cstdint>
#include <cstdlib>

namespace NC::Winland::Draw::Controls {

using IconMetrics::kCellWidth;

int IconGrid::GetCellsPerLine() const {
  return std::max(1, IsInRows() ? view_.width / kCellWidth
                                : view_.height / cell_height_);
}

CellPosition IconGrid::GetSlotPosition(std::size_t slot) const {
  const int i = static_cast<int>(slot);
  const int per_line = GetCellsPerLine();
  const int along = i % per_line, line = i / per_line;
  const int column = IsInRows() ? along : line;
  const int row = IsInRows() ? line : along;
  const int y = order_ == Order::kRowsUp
                    ? view_.height - (row + 1) * cell_height_
                    : row * cell_height_;
  return {column * kCellWidth, y};
}

std::size_t IconGrid::GetNearestSlot(Point position, std::size_t count) const {
  // Where the middle of the cell is.
  const int column = std::max(0, position.x + kCellWidth / 2) / kCellWidth;
  const int middle_y = position.y + cell_height_ / 2;
  const int from_start =
      order_ == Order::kRowsUp ? view_.height - 1 - middle_y : middle_y;
  const int row = std::max(0, from_start) / std::max(1, cell_height_);
  const int per_line = GetCellsPerLine();
  const int along = std::min(IsInRows() ? column : row, per_line - 1);
  const int last = static_cast<int>(count) - 1;
  const int line = std::min(IsInRows() ? row : column, last / per_line);
  return static_cast<std::size_t>(std::min(line * per_line + along, last));
}

Size IconGrid::GetUsedSize(std::size_t count) const {
  const int cells = static_cast<int>(count);
  const int per_line = GetCellsPerLine();
  const int along = std::min(cells, per_line);
  const int lines = (cells + per_line - 1) / per_line;
  const int columns = IsInRows() ? along : lines;
  const int rows = IsInRows() ? lines : along;
  // Further than this, drawing coordinates don't reach.
  return MakeSize(std::min(columns * kCellWidth, INT16_MAX),
                  std::min(rows * cell_height_, INT16_MAX));
}

bool IconGrid::IsPastRightEdge(CellPosition cell) const {
  return cell.x > 0 && cell.x + kCellWidth > view_.width;
}

Point IconGrid::ClampToView(int x, int y) const {
  return MakePoint(std::max(0, std::min(x, view_.width - kCellWidth)),
                   std::max(0, std::min(y, view_.height - cell_height_)));
}

bool IconGrid::Overlap(Point a, Point b) const {
  return std::abs(a.x - b.x) < kCellWidth && std::abs(a.y - b.y) < cell_height_;
}

} // namespace NC::Winland::Draw::Controls

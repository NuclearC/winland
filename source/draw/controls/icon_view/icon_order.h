#ifndef WINLAND_DRAW_CONTROLS_ICON_VIEW_ICON_ORDER_H_
#define WINLAND_DRAW_CONTROLS_ICON_VIEW_ICON_ORDER_H_

#include <cstddef>
#include <vector>

namespace NC::Winland::Draw::Controls {

// The order an icon view's items are shown in, which the user can change.
// Keeps the slot (place in that order) of each item, so that the items' own
// indices stay the same.
class IconOrder {
public:
  // An item was added after the others. It is shown last.
  void Append() { slots_.push_back(slots_.size()); }
  // The item was removed, and those after it moved down by one index. The
  // ones shown after it move up.
  void Remove(std::size_t index);
  void Clear() { slots_.clear(); }

  std::size_t GetSlot(std::size_t index) const { return slots_.at(index); }
  // Puts the item in a slot (the last one, if that is past it). Those between
  // there and its old slot move over by one.
  void Move(std::size_t index, std::size_t slot);

private:
  std::vector<std::size_t> slots_; // by item index
};

} // namespace NC::Winland::Draw::Controls

#endif

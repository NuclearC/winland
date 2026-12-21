#include "icon_order.h"

#include <algorithm>

namespace NC::Winland::Draw::Controls {

void IconOrder::Remove(std::size_t index) {
  const std::size_t removed = slots_.at(index);
  slots_.erase(slots_.begin() + static_cast<std::ptrdiff_t>(index));
  for (std::size_t &slot : slots_) {
    if (slot > removed) {
      --slot;
    }
  }
}

void IconOrder::Move(std::size_t index, std::size_t slot) {
  const std::size_t from = slots_.at(index);
  const std::size_t to = std::min(slot, slots_.size() - 1);
  for (std::size_t &other : slots_) {
    if (other > from && other <= to) {
      --other;
    } else if (other < from && other >= to) {
      ++other;
    }
  }
  slots_[index] = to;
}

} // namespace NC::Winland::Draw::Controls

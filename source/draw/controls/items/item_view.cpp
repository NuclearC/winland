#include "item_view.h"

#include <utility>

namespace NC::Winland::Draw::Controls {

bool ItemView::StoreSelected(std::optional<std::size_t> index) {
  if (index && *index >= GetItemCount()) {
    index.reset();
  }
  return std::exchange(selected_, index) != index;
}

void ItemView::NoteItemInserted(std::size_t index) {
  if (selected_ && index <= *selected_) {
    ++*selected_;
  }
  ResetDoubleClick(); // indices may mean other items now
}

void ItemView::NoteItemRemoved(std::size_t index) {
  if (selected_ == index) {
    selected_.reset();
  } else if (selected_ && index < *selected_) {
    --*selected_;
  }
  ResetDoubleClick();
}

void ItemView::NoteItemsReset() {
  selected_.reset();
  ResetDoubleClick();
}

bool ItemView::IsItemKey(const Input &input) const {
  return input.type == InputType::kKey && GetItemCount() > 0 && HasFocus() &&
         !input.HasShortcutModifier();
}

} // namespace NC::Winland::Draw::Controls

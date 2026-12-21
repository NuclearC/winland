#ifndef WINLAND_DRAW_CONTROLS_ITEMS_ITEM_VIEW_H_
#define WINLAND_DRAW_CONTROLS_ITEMS_ITEM_VIEW_H_

#include "draw/controls/double_click.h"
#include "draw/controls/text/font_control.h"

#include <cstddef>
#include <optional>

namespace NC::Winland::Draw::Controls {

// Base of controls that show items, known by their index, of which one can be
// selected: ListView, IconView. Keeps the selection and tells which input is
// for the items. The derived classes keep the items, place and draw them, and
// decide what the input does.
class ItemView : public FontControl {
public:
  virtual std::size_t GetItemCount() const = 0;
  // The item at `p` (canvas coordinates), if any.
  virtual std::optional<std::size_t> ItemAt(Point p) const = 0;

  // Only shows while the window the view is in is active (IsWindowActive).
  std::optional<std::size_t> GetSelected() const { return selected_; }
  // None, or an index there is no item for, deselects.
  virtual void SetSelected(std::optional<std::size_t> index) = 0;

  // Whether the view can have the keyboard focus. It can by default, while it
  // has items.
  void SetTakesFocus(bool takes) { takes_focus_ = takes; }
  bool TakesFocus() const override {
    return takes_focus_ && GetItemCount() > 0;
  }

protected:
  ItemView() = default;

  void OnFocusChanged(bool /*has_focus*/) override { RequestRedraw(); }

  // ---- Selection -----------------------------------------------------------

  // For SetSelected: only keeps the index. Returns whether it changed.
  bool StoreSelected(std::optional<std::size_t> index);
  // Whether the item should look selected.
  bool ShowsSelected(std::size_t index) const {
    return selected_ == index && IsWindowActive();
  }

  // Call these after changing the items. The selection stays on the item it
  // was on, and is dropped with it.
  void NoteItemInserted(std::size_t index);
  void NoteItemRemoved(std::size_t index);
  // All of them were removed, or replaced.
  void NoteItemsReset();

  // ---- Input ---------------------------------------------------------------

  // A press of the left or right button: those select.
  static bool IsSelectPress(const Input &input) {
    return input.IsPress() && (input.IsLeftButton() || input.IsRightButton());
  }
  // Call on each left press on an item. True if it makes a double click.
  bool IsDoubleClick(std::size_t index, const Input &input) {
    return double_click_.Press(index, input.args.button.time_msec);
  }
  // Something else happened: the next press is no double click.
  void ResetDoubleClick() { double_click_.Reset(); }

  // Whether the key may be for the items: the view has the focus and some
  // items, and it is no shortcut.
  bool IsItemKey(const Input &input) const;

private:
  std::optional<std::size_t> selected_;
  bool takes_focus_ = true;
  DoubleClick double_click_;
};

} // namespace NC::Winland::Draw::Controls

#endif

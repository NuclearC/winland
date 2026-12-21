#ifndef WINLAND_DRAW_CONTROLS_EDIT_BOX_H_
#define WINLAND_DRAW_CONTROLS_EDIT_BOX_H_

#include "draw/controls/double_click.h"
#include "draw/controls/text/font_control.h"
#include "draw/controls/text/text_cache.h"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

namespace NC::Winland::Draw::Controls {

// A box to type a line of text into: black outline, white inside, a caret
// where the text goes, and a selection.
//
//   EditBox name;
//   name.SetFont(font);
//   name.SetBounds({10, 10}, {200, name.GetPreferredSize({}).height});
//   name.SetOnSubmit([&] { Open(name.GetText()); });
//
// Clicking it takes the keyboard focus (Control::Focus); only then does it
// show the caret and take keys. Clicking places the caret, dragging selects,
// a double click selects a word. Keys: the arrows, Home
// and End (with Shift to select, with Ctrl a word at a time), Backspace and
// Delete, Ctrl+A to select everything, Enter to submit. The text scrolls
// sideways to keep the caret in view.
class EditBox : public FontControl {
public:
  EditBox() = default;

  // UTF-8. Setting it puts the caret at the end, selects nothing and doesn't
  // call the change callback.
  const std::string &GetText() const { return text_; }
  void SetText(std::string text);

  // The longest text, in bytes, that typing can make. 0, the default, for
  // no limit. SetText isn't limited.
  void SetMaxLength(std::size_t max_length) { max_length_ = max_length; }

  // The selected part, as byte offsets into the text: from the start of the
  // selection up to the caret, which may come first. Both the same when
  // nothing is selected. Offsets are moved to the start of their character.
  std::size_t GetCaret() const { return caret_; }
  std::size_t GetAnchor() const { return anchor_; }
  void Select(std::size_t anchor, std::size_t caret);
  void SelectAll() { Select(0, text_.size()); }

  // Called after the user changed the text.
  void SetOnChange(std::function<void()> on_change) {
    on_change_ = std::move(on_change);
  }
  // Called when Enter is pressed in it.
  void SetOnSubmit(std::function<void()> on_submit) {
    on_submit_ = std::move(on_submit);
  }

  // As wide as it is, and one line of the font high.
  Size GetPreferredSize(Size available) const override;

  bool TakesFocus() const override { return true; }

protected:
  void Draw(Canvas &cv) override;
  bool OnMotion(const Input &input) override;
  bool OnButton(const Input &input) override;
  bool OnKey(const Input &input) override;
  std::optional<PointerShape> GetPointerShape(Point cursor) const override;
  void OnCaptureLost() override;
  void OnFocusChanged(bool has_focus) override;
  void OnFontChanged() override;
  void OnResized() override { ScrollToCaret(); }

private:
  // Where the text goes, inside the outline and the padding (canvas
  // coordinates).
  Rectangle GetTextArea() const;
  // How far from the text's start the character at `offset` begins.
  int GetOffsetX(std::size_t offset) const;
  // The character boundary nearest to `x` (canvas coordinates).
  std::size_t GetOffsetAt(int x) const;

  // Moves the caret, also the anchor unless `extend`.
  void MoveCaret(std::size_t caret, bool extend);
  // Puts `text` in place of the selection.
  void ReplaceSelection(std::string_view text);
  // Deletes the selection, or else from the caret to `to`.
  void DeleteTo(std::size_t to);
  // The text changed: render it again and tell the owner.
  void OnEdited();

  bool HasSelection() const { return caret_ != anchor_; }
  // Scrolls so the caret shows.
  void ScrollToCaret();

  // Handles a press of a key the box uses.
  void HandleKeyPress(Key key, char32_t typed, std::uint32_t modifiers);

  std::string text_;
  std::size_t caret_ = 0, anchor_ = 0;
  std::size_t max_length_ = 0;
  // How far the text is scrolled to the left, in pixels.
  int scroll_x_ = 0;
  // While the left button is held after a press in the box.
  bool selecting_ = false;
  DoubleClick double_click_;

  mutable TextCache rendered_;
  std::function<void()> on_change_;
  std::function<void()> on_submit_;
};

} // namespace NC::Winland::Draw::Controls

#endif

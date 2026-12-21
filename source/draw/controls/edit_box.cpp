#include "edit_box.h"

#include "draw/controls/painting.h"
#include "draw/controls/text/utf8.h"
#include "draw/controls/text/words.h"
#include "draw/theme.h"

#include <algorithm>

namespace NC::Winland::Draw::Controls {
namespace {

// Between the outline and the text, on every side.
constexpr int kPadding = 2;

bool IsSelectAllChar(char32_t typed) { return typed == 'a' || typed == 'A'; }

// Whether the box uses the key, pressed or released.
bool IsEditKey(Key key, char32_t typed, std::uint32_t modifiers) {
  if (modifiers & (KeyModifier::kAlt | KeyModifier::kLogo)) {
    return false; // shortcuts, e.g. Alt+F4
  }
  switch (key) {
  case Key::kLeft:
  case Key::kRight:
  case Key::kHome:
  case Key::kEnd:
  case Key::kBackSpace:
  case Key::kDelete:
  case Key::kEnter:
    return true;
  default:
    // Typed, or Ctrl+A.
    return typed != 0 &&
           (!(modifiers & KeyModifier::kCtrl) || IsSelectAllChar(typed));
  }
}

} // namespace

// ---- Text ------------------------------------------------------------------

void EditBox::SetText(std::string text) {
  text_ = std::move(text);
  caret_ = anchor_ = text_.size();
  rendered_.Invalidate();
  ScrollToCaret();
  RequestRedraw();
}

void EditBox::Select(std::size_t anchor, std::size_t caret) {
  anchor_ = ToCharStart(text_, anchor);
  caret_ = ToCharStart(text_, caret);
  ScrollToCaret();
  RequestRedraw();
}

void EditBox::MoveCaret(std::size_t caret, bool extend) {
  Select(extend ? anchor_ : caret, caret);
}

void EditBox::ReplaceSelection(std::string_view text) {
  const std::size_t from = std::min(caret_, anchor_);
  const std::size_t to = std::max(caret_, anchor_);
  std::string insert(text);
  if (max_length_ > 0) {
    const std::size_t kept = text_.size() - (to - from);
    const std::size_t room = max_length_ > kept ? max_length_ - kept : 0;
    if (insert.size() > room) {
      insert.resize(ToCharStart(insert, room));
    }
  }
  if (insert.empty() && from == to) {
    return;
  }
  text_.replace(from, to - from, insert);
  caret_ = anchor_ = from + insert.size();
  OnEdited();
}

void EditBox::DeleteTo(std::size_t to) {
  if (HasSelection()) {
    ReplaceSelection({});
    return;
  }
  if (to == caret_) {
    return;
  }
  const std::size_t from = std::min(caret_, to);
  text_.erase(from, std::max(caret_, to) - from);
  caret_ = anchor_ = from;
  OnEdited();
}

void EditBox::OnEdited() {
  rendered_.Invalidate();
  ScrollToCaret();
  RequestRedraw();
  if (on_change_) {
    on_change_(); // last: it may change the box
  }
}

// ---- Layout ----------------------------------------------------------------

Size EditBox::GetPreferredSize(Size /*available*/) const {
  return MakeSize(GetSize().width, GetLineHeight() + 2 * (1 + kPadding));
}

Rectangle EditBox::GetTextArea() const {
  return Inset(GetAbsoluteBounds(), 1 + kPadding);
}

int EditBox::GetOffsetX(std::size_t offset) const {
  const auto &font = GetFont();
  return font ? font->MeasureWidth(std::string_view(text_).substr(0, offset))
              : 0;
}

std::size_t EditBox::GetOffsetAt(int x) const {
  const int along = x - GetTextArea().x + scroll_x_;
  std::size_t before = 0;
  int before_x = 0;
  for (std::size_t at = 0; at < text_.size();) {
    const std::size_t next = NextChar(text_, at);
    const int next_x = GetOffsetX(next);
    if (next_x > along) {
      // Whichever side of the character is nearer.
      return along - before_x < next_x - along ? before : next;
    }
    before = at = next;
    before_x = next_x;
  }
  return text_.size();
}

void EditBox::ScrollToCaret() {
  const int width = GetTextArea().width;
  if (width <= 0) {
    return;
  }
  const int caret_x = GetOffsetX(caret_);
  int scroll = scroll_x_;
  if (caret_x < scroll) {
    scroll = caret_x;
  } else if (caret_x > scroll + width - 1) {
    scroll = caret_x - width + 1;
  }
  // No empty room after the text while some of it is cut off on the left;
  // one pixel more for the caret at the end.
  const int total = GetOffsetX(text_.size()) + 1;
  scroll = std::clamp(scroll, 0, std::max(0, total - width));
  if (scroll != scroll_x_) {
    scroll_x_ = scroll;
    RequestRedraw();
  }
}

void EditBox::OnFontChanged() {
  rendered_.Invalidate();
  ScrollToCaret();
  NotifyPreferredSizeChanged();
}

void EditBox::OnFocusChanged(bool has_focus) {
  if (!has_focus) {
    selecting_ = false;
  }
  RequestRedraw(); // the caret and the selection come or go
}

// ---- Input -----------------------------------------------------------------

std::optional<PointerShape> EditBox::GetPointerShape(Point /*cursor*/) const {
  return PointerShape::kText;
}

bool EditBox::OnButton(const Input &input) {
  if (!input.IsLeftButton()) {
    return true; // nothing for it, and nothing for what is behind either
  }
  if (input.IsRelease()) {
    if (selecting_) {
      selecting_ = false;
      ReleasePointer();
    }
    return true;
  }

  Focus();
  const std::size_t at = GetOffsetAt(input.cursor.x);
  if (double_click_.Press(0, input.args.button.time_msec) && !text_.empty()) {
    const WordRange word = FindWordAt(text_, at);
    Select(word.start, word.end);
  } else {
    MoveCaret(at, false);
  }
  selecting_ = true;
  CapturePointer();
  return true;
}

bool EditBox::OnMotion(const Input &input) {
  if (!selecting_) {
    return false;
  }
  // Past either end the caret goes to that end, and the text scrolls along.
  MoveCaret(GetOffsetAt(input.cursor.x), true);
  return true;
}

void EditBox::OnCaptureLost() { selecting_ = false; }

bool EditBox::OnKey(const Input &input) {
  const Key key = input.GetKey();
  const char32_t typed = input.GetTypedChar();
  const std::uint32_t modifiers = input.args.key.modifiers;
  if (!HasFocus() || !IsEditKey(key, typed, modifiers)) {
    return false;
  }
  // Releases too, so no one gets the release of a key they never saw go
  // down.
  if (input.args.key.pressed) {
    HandleKeyPress(key, typed, modifiers);
  }
  return true;
}

void EditBox::HandleKeyPress(Key key, char32_t typed,
                             std::uint32_t modifiers) {
  const bool shift = modifiers & KeyModifier::kShift;
  const bool ctrl = modifiers & KeyModifier::kCtrl;
  switch (key) {
  case Key::kLeft:
    if (HasSelection() && !shift) {
      MoveCaret(std::min(caret_, anchor_), false);
    } else {
      MoveCaret(ctrl ? PrevWord(text_, caret_) : PrevChar(text_, caret_),
                shift);
    }
    return;
  case Key::kRight:
    if (HasSelection() && !shift) {
      MoveCaret(std::max(caret_, anchor_), false);
    } else {
      MoveCaret(ctrl ? NextWord(text_, caret_) : NextChar(text_, caret_),
                shift);
    }
    return;
  case Key::kHome:
    MoveCaret(0, shift);
    return;
  case Key::kEnd:
    MoveCaret(text_.size(), shift);
    return;
  case Key::kBackSpace:
    DeleteTo(ctrl ? PrevWord(text_, caret_) : PrevChar(text_, caret_));
    return;
  case Key::kDelete:
    DeleteTo(ctrl ? NextWord(text_, caret_) : NextChar(text_, caret_));
    return;
  case Key::kEnter:
    if (on_submit_) {
      on_submit_(); // last: it may tear down the UI
    }
    return;
  default:
    break;
  }
  if (ctrl) {
    if (IsSelectAllChar(typed)) {
      SelectAll();
    }
  } else if (typed) {
    ReplaceSelection(EncodeUtf8(typed));
  }
}

// ---- Drawing ---------------------------------------------------------------

void EditBox::Draw(Canvas &cv) {
  const Theme &theme = Theme::Get();
  DrawField(cv, GetAbsoluteBounds(), IsEnabled());

  const auto &font = GetFont();
  const Rectangle area = GetTextArea();
  if (!font || area.width == 0 || area.height == 0) {
    return;
  }
  Canvas::ClipScope scope(cv, area);

  // Where the text starts, and its top.
  const int pen_x = area.x - scroll_x_;
  const int height = font->GetAscent() + font->GetDescent();
  const int top = area.y + (static_cast<int>(area.height) - height) / 2;

  const Text::RenderedText *text = rendered_.Get(font, text_);
  const auto mask_x = static_cast<int16_t>(pen_x - (text ? text->origin_x : 0));
  if (text) {
    cv.DrawMask(theme.GetTextColor(IsEnabled()), text->mask,
                mask_x, static_cast<int16_t>(top));
  }

  if (!HasFocus()) {
    return;
  }
  if (HasSelection()) {
    const int from = pen_x + GetOffsetX(std::min(caret_, anchor_));
    const int to = pen_x + GetOffsetX(std::max(caret_, anchor_));
    const Rectangle selection = MakeRect(from, top, to - from, height);
    cv.FillRect(theme.selection, selection);
    if (text) {
      cv.DrawMask(theme.selection_text, text->mask, mask_x,
                  static_cast<int16_t>(top), selection);
    }
  } else {
    cv.VLine(theme.text, static_cast<int16_t>(pen_x + GetOffsetX(caret_)),
             static_cast<int16_t>(top), static_cast<uint16_t>(height));
  }
}

} // namespace NC::Winland::Draw::Controls

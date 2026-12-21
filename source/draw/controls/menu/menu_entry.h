#ifndef WINLAND_DRAW_CONTROLS_MENU_MENU_ENTRY_H_
#define WINLAND_DRAW_CONTROLS_MENU_MENU_ENTRY_H_

#include "draw/controls/text/ascii.h"
#include "draw/controls/text/text_control.h"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

namespace NC::Winland::Draw::Controls {

// Something to pick from a row or column of others: an item in a menu, or a
// title on a menu bar. Shows its text, with a mnemonic, and a bar behind it
// while highlighted.
//
// Entries don't handle input themselves: whoever holds them does, and
// highlights them. Disabled entries are greyed out.
class MenuEntry : public TextControl {
public:
  // Drawn with the highlight bar. Set by the holder.
  bool IsHighlighted() const { return highlighted_; }
  void SetHighlighted(bool highlighted);

  // Can be highlighted and chosen: enabled and visible, by default.
  virtual bool IsSelectable() const { return IsEnabled() && IsVisible(); }

protected:
  explicit MenuEntry(std::string text);

  // Fills the entry with the highlight bar, if it is highlighted.
  void DrawHighlight(Canvas &cv) const;
  // What to draw the text in, in the current state.
  Color const &GetTextColor() const;

private:
  bool highlighted_ = false;
};

// Moves the highlight from the entry `current` to `next`, and makes that the
// current one. Either may be null.
template <typename Entry>
void SwitchHighlight(Entry *&current, std::type_identity_t<Entry> *next) {
  if (next == current) {
    return;
  }
  if (Entry *previous = std::exchange(current, next)) {
    previous->SetHighlighted(false);
  }
  if (next) {
    next->SetHighlighted(true);
  }
}

// The next selectable entry after `current` in `direction` (+1 forwards, -1
// backwards), wrapping around; `current` itself if it is the only one. From
// the start (or end, going backwards) if `current` is null. Null if none is
// selectable.
template <typename Entry>
Entry *FindNextSelectable(const std::vector<std::unique_ptr<Entry>> &entries,
                          const Entry *current, int direction) {
  const int count = static_cast<int>(entries.size());
  int index = direction > 0 ? -1 : count;
  for (int i = 0; i < count; ++i) {
    if (entries[static_cast<std::size_t>(i)].get() == current) {
      index = i;
      break;
    }
  }
  for (int step = 0; step < count; ++step) {
    index = ((index + direction) % count + count) % count;
    Entry *entry = entries[static_cast<std::size_t>(index)].get();
    if (entry->IsSelectable()) {
      return entry;
    }
  }
  return nullptr;
}

// The next selectable entry after `current` (from the start if null) whose
// mnemonic the key types, wrapping around; `current` itself if it is the only
// one. Null if there is none.
template <typename Entry>
Entry *FindMnemonic(const std::vector<std::unique_ptr<Entry>> &entries,
                    const Entry *current, std::uint32_t keysym) {
  // The keysyms of ASCII characters are the characters.
  if (keysym <= ' ' || keysym > '~') {
    return nullptr;
  }
  const char key = ToLowerAscii(static_cast<char>(keysym));
  Entry *entry = nullptr;
  for (std::size_t i = 0; i < entries.size(); ++i) {
    entry = FindNextSelectable(entries, entry ? entry : current, 1);
    if (entry && entry->GetMnemonic() == key) {
      return entry;
    }
  }
  return nullptr;
}

// The visible entry under `p` (canvas coordinates), if any.
template <typename Entry>
Entry *FindEntryAt(const std::vector<std::unique_ptr<Entry>> &entries,
                   Point p) {
  for (const auto &entry : entries) {
    if (entry->IsVisible() && entry->HitTest(p)) {
      return entry.get();
    }
  }
  return nullptr;
}

} // namespace NC::Winland::Draw::Controls

#endif

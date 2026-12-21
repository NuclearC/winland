#ifndef WINLAND_DRAW_CONTROLS_LIST_VIEW_TYPE_AHEAD_H_
#define WINLAND_DRAW_CONTROLS_LIST_VIEW_TYPE_AHEAD_H_

#include <cstdint>
#include <string>

namespace NC::Winland::Draw::Controls {

// Finding an item by typing the start of its text: collects what is typed, and
// tells what to look for after each key.
class TypeAhead {
public:
  struct Search {
    // What the item should start with. Empty after a space typed first: that
    // means the current item, as nothing starts with a space.
    std::string prefix;
    // Start after the current item, rather than on it.
    bool from_next;
  };

  // A key typed `c`. After a pause, it starts a new text.
  Search Type(char32_t c, std::uint32_t time_msec);
  // Forgets what was typed.
  void Reset() { typed_.clear(); }

private:
  std::string typed_;
  std::uint32_t last_time_ = 0;
};

} // namespace NC::Winland::Draw::Controls

#endif

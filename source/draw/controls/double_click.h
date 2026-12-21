#ifndef WINLAND_DRAW_CONTROLS_DOUBLE_CLICK_H_
#define WINLAND_DRAW_CONTROLS_DOUBLE_CLICK_H_

#include <cstddef>
#include <cstdint>
#include <optional>

namespace NC::Winland::Draw::Controls {

// Tells double clicks from single presses, on numbered items or (always
// passing the same number) on one thing.
class DoubleClick {
public:
  // Call on each press on an item. True if it makes a double click with the
  // one before; the press after that starts over.
  bool Press(std::size_t index, std::uint32_t time_msec);
  // Forgets the last press, so the next one is no double click.
  void Reset() { last_.reset(); }

private:
  struct LastPress {
    std::size_t index;
    std::uint32_t time_msec;
  };
  std::optional<LastPress> last_;
};

} // namespace NC::Winland::Draw::Controls

#endif

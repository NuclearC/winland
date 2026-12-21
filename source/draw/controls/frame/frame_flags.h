#ifndef WINLAND_DRAW_CONTROLS_FRAME_FRAME_FLAGS_H_
#define WINLAND_DRAW_CONTROLS_FRAME_FRAME_FLAGS_H_

#include "util/flag.h"

#include <cstdint>

namespace NC::Winland::Draw::Controls {

enum class FrameFlag : uint32_t {
  kNone = 0,
  kResizable = 1 << 0,
  // The system menu box, at the left end of the caption: a menu with
  // Restore, Move, Size, Minimize, Maximize and Close.
  kMenu = 1 << 1,
  // A dialog: the thick border, tinted with the caption colour, without
  // being resizable. Only the look: what keeps input from the window behind is
  // Frame::SetModalOwner.
  kModal = 1 << 2,
  // Can be dragged around by its caption.
  kMovable = 1 << 3,
  // Caption buttons, at the right end of the caption. With both, minimize is
  // left of maximize.
  kMinimizeBox = 1 << 4, // down arrow; calls the minimize callback
  kMaximizeBox = 1 << 5, // up arrow; maximizes (double arrow: restores)
  kChild = 1 << 6,       // frame will be a child
  kParent = 1 << 7,      // frame will be a parent
  // The content has a menu bar the frame doesn't know of, e.g. one a client
  // draws: Alt is for that, and doesn't go to the system menu's box. Not needed
  // for a MenuBar in the frame.
  kMenuBar = 1 << 8,
};

using FrameFlags = Flag<FrameFlag>;

static constexpr auto SW_NORMAL = FrameFlag::kResizable | FrameFlag::kMenu |
                                  FrameFlag::kMaximizeBox |
                                  FrameFlag::kMinimizeBox | FrameFlag::kMovable;

// Edges a resize drags, as bits. Two at once for a corner. Combine them as
// uint8_t: util/flag.h's operator| would make a Flag.
enum FrameEdge : uint8_t {
  kEdgeNone = 0,
  kEdgeLeft = 1 << 0,
  kEdgeTop = 1 << 1,
  kEdgeRight = 1 << 2,
  kEdgeBottom = 1 << 3,
};

} // namespace NC::Winland::Draw::Controls

#endif

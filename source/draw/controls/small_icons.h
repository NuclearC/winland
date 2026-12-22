#ifndef WINLAND_DRAW_CONTROLS_SMALL_ICONS_H_
#define WINLAND_DRAW_CONTROLS_SMALL_ICONS_H_

#include "draw/buffer.h"

#include <memory>

// 16 by 16 pictures for lists, e.g. in an IconTextCell, from
// resources/icons/small. Loaded once, then shared; null if missing.
namespace NC::Winland::Draw::Controls::SmallIcons {

std::shared_ptr<const Buffer> Folder();
std::shared_ptr<const Buffer> Document();
std::shared_ptr<const Buffer> Program();

} // namespace NC::Winland::Draw::Controls::SmallIcons

#endif

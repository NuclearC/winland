#include "image.h"

#include "draw/controls/painting.h"

#include <utility>

namespace NC::Winland::Draw::Controls {

Image::Image(std::shared_ptr<const Buffer> picture)
    : picture_(std::move(picture)) {
  SizeToPicture();
}

void Image::SetPicture(std::shared_ptr<const Buffer> picture) {
  SetAndRedraw(picture_, std::move(picture));
}

void Image::SizeToPicture() {
  if (!picture_) {
    return;
  }
  SetSize(MakeSize(picture_->GetWidth(), picture_->GetHeight()));
}

void Image::Draw(Canvas &cv) {
  // Paint has clipped the canvas to the control already.
  if (picture_) {
    DrawCentered(cv, *picture_, GetAbsoluteBounds());
  }
}

} // namespace NC::Winland::Draw::Controls

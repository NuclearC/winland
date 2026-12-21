#ifndef WINLAND_DRAW_CONTROLS_IMAGE_H_
#define WINLAND_DRAW_CONTROLS_IMAGE_H_

#include "draw/buffer.h"
#include "draw/controls/control.h"

#include <memory>

namespace NC::Winland::Draw::Controls {

// Shows a picture at its own size, centred in the control and clipped to it.
// Whatever is behind shows through its transparent parts and around it.
// Takes no input: clicks go to what is behind.
//
//   Image logo(LoadPng("./logo.png"));
//   logo.SetParent(&frame);
class Image : public Control {
public:
  Image() = default;
  // Starts at the picture's size.
  explicit Image(std::shared_ptr<const Buffer> picture);

  // The picture, e.g. from LoadPng; kARGB32. Null shows nothing. Doesn't
  // resize the control.
  const std::shared_ptr<const Buffer> &GetPicture() const { return picture_; }
  void SetPicture(std::shared_ptr<const Buffer> picture);

  // Resizes the control to fit its picture. Does nothing without one.
  void SizeToPicture();

protected:
  void Draw(Canvas &cv) override;

private:
  std::shared_ptr<const Buffer> picture_;
};

} // namespace NC::Winland::Draw::Controls

#endif

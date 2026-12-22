#ifndef WINLAND_DESKTOP_WALLPAPER_H_
#define WINLAND_DESKTOP_WALLPAPER_H_

#include "draw/buffer.h"
#include "draw/controls/control.h"
#include "draw/theme.h"

#include <memory>
#include <string>

namespace NC::Winland::Desktop {

// The picture behind everything on the desktop. Fills its parent, whatever
// size that gets; put it in the root before anything else. The desktop
// colour shows wherever the picture doesn't. Takes no input.
class Wallpaper : public Draw::Controls::Control {
public:
  // Shows a picture: PNG, JPEG, or another kind LoadImageFile reads. With an
  // empty path, or if it can't be read, shows nothing.
  // Reads the file again even if the path is the same.
  void Load(const std::string &path, Draw::WallpaperMode mode);

protected:
  void Draw(Draw::Canvas &cv) override;
  void OnResized() override;
  void OnParentResized() override;

private:
  // Puts the picture in composed_, the way mode_ says.
  void Compose();
  void DrawCentered(Draw::Canvas &cv) const;
  void DrawTiled(Draw::Canvas &cv) const;
  void DrawStretched(Draw::Canvas &cv) const;
  void DrawFilled(Draw::Canvas &cv) const;
  void DrawFilledUncut(Draw::Canvas &cv) const;

  std::shared_ptr<const Draw::Buffer> picture_;
  Draw::WallpaperMode mode_ = Draw::WallpaperMode::kCenter;
  // What to show, as big as the control, so that drawing is a plain copy.
  // Made when first needed; empty until then.
  Draw::Buffer composed_;
};

} // namespace NC::Winland::Desktop

#endif

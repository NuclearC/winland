#include "wallpaper.h"

#include "draw/png_image.h"
#include "draw/scale.h"

#include <algorithm>
#include <cstdint>
#include <print>

namespace NC::Winland::Desktop {

using Draw::Buffer;
using Draw::Canvas;
using Draw::WallpaperMode;

void Wallpaper::Load(const std::string &path, WallpaperMode mode) {
  picture_ = path.empty() ? nullptr : Draw::LoadPng(path);
  if (!picture_ && !path.empty()) {
    std::println(stderr, "can't load wallpaper {} (it has to be a PNG)", path);
  }
  mode_ = mode;
  composed_ = Buffer();
  RequestRedraw();
}

void Wallpaper::OnResized() { composed_ = Buffer(); }

void Wallpaper::OnParentResized() { SetSize(GetParent()->GetSize()); }

void Wallpaper::Draw(Canvas &cv) {
  if (!picture_ || GetSize().width == 0 || GetSize().height == 0) {
    return;
  }
  if (composed_.IsEmpty()) {
    Compose();
  }
  const auto bounds = GetAbsoluteBounds();
  cv.DrawBuffer(composed_, bounds.x, bounds.y);
}

void Wallpaper::Compose() {
  composed_ =
      Buffer(GetSize().width, GetSize().height, Buffer::Format::kARGB32);
  Canvas cv(composed_.GetData(), composed_.GetWidth(), composed_.GetHeight(),
            composed_.GetStride());
  switch (mode_) {
  case WallpaperMode::kCenter:
    DrawCentered(cv);
    break;
  case WallpaperMode::kTile:
    DrawTiled(cv);
    break;
  case WallpaperMode::kStretch:
    DrawStretched(cv);
    break;
  case WallpaperMode::kFill:
    DrawFilled(cv);
    break;
  }
}

void Wallpaper::DrawCentered(Canvas &cv) const {
  cv.DrawBuffer(
      *picture_,
      static_cast<int16_t>((GetSize().width - picture_->GetWidth()) / 2),
      static_cast<int16_t>((GetSize().height - picture_->GetHeight()) / 2));
}

void Wallpaper::DrawTiled(Canvas &cv) const {
  for (int y = 0; y < GetSize().height; y += picture_->GetHeight()) {
    for (int x = 0; x < GetSize().width; x += picture_->GetWidth()) {
      cv.DrawBuffer(*picture_, static_cast<int16_t>(x),
                    static_cast<int16_t>(y));
    }
  }
}

void Wallpaper::DrawStretched(Canvas &cv) const {
  const Draw::SourceArea all{0, 0, static_cast<double>(picture_->GetWidth()),
                             static_cast<double>(picture_->GetHeight())};
  cv.DrawBuffer(
      Draw::ScaleBuffer(*picture_, all, GetSize().width, GetSize().height), 0,
      0);
}

void Wallpaper::DrawFilled(Canvas &cv) const {
  const double width = GetSize().width, height = GetSize().height;
  const double picture_width = picture_->GetWidth();
  const double picture_height = picture_->GetHeight();
  // The largest part from the middle of the picture with the screen's shape.
  const double scale = std::min(picture_width / width, picture_height / height);
  const double part_width = width * scale, part_height = height * scale;
  const Draw::SourceArea part{(picture_width - part_width) / 2,
                              (picture_height - part_height) / 2, part_width,
                              part_height};
  cv.DrawBuffer(
      Draw::ScaleBuffer(*picture_, part, GetSize().width, GetSize().height), 0,
      0);
}

} // namespace NC::Winland::Desktop

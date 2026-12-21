#ifndef WINLAND_DRAW_SCENE_SURFACE_H_
#define WINLAND_DRAW_SCENE_SURFACE_H_

#include "backend/scene/window.h"
#include "draw/surface.h"

#include <memory>

namespace NC::Winland::Draw {

// A Surface shown as a window in the compositor's scene. Positions are
// layout coordinates, so the root control must use those too.
class SceneSurface final : public Surface {
public:
  explicit SceneSurface(std::unique_ptr<Backend::Scene::Window> window)
      : window_(std::move(window)) {}

  Pixels Map(int width, int height) override {
    if (!window_) {
      return {nullptr, 0};
    }
    const auto pixels = window_->Map(width, height);
    return {pixels.data, pixels.stride};
  }

  void Commit() override {
    if (window_) {
      window_->Commit();
    }
  }

  void SetPosition(int x, int y) override {
    if (window_) {
      window_->SetPosition(x, y);
    }
  }

  void RaiseToTop() override {
    if (window_) {
      window_->RaiseToTop();
    }
  }

  void SetVisible(bool visible) override {
    if (window_) {
      window_->SetVisible(visible);
    }
  }

private:
  std::unique_ptr<Backend::Scene::Window> window_;
};

} // namespace NC::Winland::Draw

#endif

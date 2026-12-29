#pragma once

#include "renderer.hpp"

namespace milkman3d {

// A playable story or scene. The viewer and CLI runner only talk to this interface.
class Player {
public:
  virtual ~Player() = default;

  virtual float duration() const = 0;
  virtual SceneFrame frame(float time) = 0;

  // Optional vector/title overlay; called after rendering, before display or encoding.
  virtual void applyOverlay(Image &image, float time) {
    (void)image;
    (void)time;
  }

  // Optional orbit-camera hooks used by the interactive viewer.
  virtual void setOrbit(const CameraOrbit &orbit) { (void)orbit; }
  virtual void resetOrbit() {}
};

} // namespace milkman3d

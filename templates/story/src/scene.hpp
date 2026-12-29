#pragma once

#include <mini3d/player.hpp>

#include <memory>
#include <vector>

class MyStory : public mini3d::Player {
public:
  static constexpr float kDuration = 5.0f;

  MyStory();

  float duration() const override { return kDuration; }
  mini3d::SceneFrame frame(float time) override;
  void applyOverlay(mini3d::Image &image, float time) override;
  void setOrbit(const mini3d::CameraOrbit &newOrbit) override { orbit = newOrbit; }
  void resetOrbit() override { orbit = mini3d::CameraOrbit{}; }

private:
  std::vector<std::unique_ptr<mini3d::Mesh>> meshes;
  const mini3d::Mesh *sphere = nullptr;
  const mini3d::Mesh *cylinder = nullptr;
  const mini3d::Mesh *cone = nullptr;
  const mini3d::Mesh *ground = nullptr;
  std::vector<mini3d::DrawItem> world;
  mini3d::CameraOrbit orbit;
};

void applyTemplateOverlay(mini3d::Image &image, float time);

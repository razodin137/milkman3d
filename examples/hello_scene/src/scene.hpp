#pragma once

#include <mini3d/player.hpp>

#include <memory>
#include <vector>

class HelloScene : public mini3d::Player {
public:
  static constexpr float kDuration = 6.0f;

  HelloScene();

  float duration() const override { return kDuration; }
  mini3d::SceneFrame frame(float time) override;
  void applyOverlay(mini3d::Image &image, float time) override;
  void setOrbit(const mini3d::CameraOrbit &newOrbit) override { orbit = newOrbit; }
  void resetOrbit() override { orbit = mini3d::CameraOrbit{}; }

private:
  std::vector<std::unique_ptr<mini3d::Mesh>> meshes;
  const mini3d::Mesh *sphere = nullptr;
  const mini3d::Mesh *sphereLow = nullptr;
  const mini3d::Mesh *sphereTiny = nullptr;
  const mini3d::Mesh *cylinder = nullptr;
  const mini3d::Mesh *cone = nullptr;
  const mini3d::Mesh *box = nullptr;
  const mini3d::Mesh *ground = nullptr;
  const mini3d::Mesh *ring = nullptr;

  std::vector<mini3d::DrawItem> world;
  mini3d::CameraOrbit orbit;
};

void applyHelloOverlay(mini3d::Image &image, float time);

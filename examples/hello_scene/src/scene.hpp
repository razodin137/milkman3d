#pragma once

#include <milkman3d/player.hpp>

#include <memory>
#include <vector>

class HelloScene : public milkman3d::Player {
public:
  static constexpr float kDuration = 6.0f;

  HelloScene();

  float duration() const override { return kDuration; }
  milkman3d::SceneFrame frame(float time) override;
  void applyOverlay(milkman3d::Image &image, float time) override;
  void setOrbit(const milkman3d::CameraOrbit &newOrbit) override { orbit = newOrbit; }
  void resetOrbit() override { orbit = milkman3d::CameraOrbit{}; }

private:
  std::vector<std::unique_ptr<milkman3d::Mesh>> meshes;
  const milkman3d::Mesh *sphere = nullptr;
  const milkman3d::Mesh *sphereLow = nullptr;
  const milkman3d::Mesh *sphereTiny = nullptr;
  const milkman3d::Mesh *cylinder = nullptr;
  const milkman3d::Mesh *cone = nullptr;
  const milkman3d::Mesh *box = nullptr;
  const milkman3d::Mesh *ground = nullptr;
  const milkman3d::Mesh *ring = nullptr;

  std::vector<milkman3d::DrawItem> world;
  milkman3d::CameraOrbit orbit;
};

void applyHelloOverlay(milkman3d::Image &image, float time);

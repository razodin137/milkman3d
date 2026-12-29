#include "scene.hpp"

#include <milkman3d/renderer.hpp>

using namespace milkman3d;

namespace {

// A custom surface shader: wrap-around checker bands on a unit sphere.
Vec3 checkerAlbedo(const Material &m, const Vec3 &wp, const Vec3 &lp) {
  (void)wp;
  Vec3 p = normalize(lp);
  float u = std::sin(std::atan2(p.x, p.z) * 5.0f + m.seed);
  float v = std::sin(p.y * 7.0f);
  return lerp(m.color, m.color2, smoothstep(-0.15f, 0.15f, u * v));
}

inline DrawItem mk(const Mesh *mesh, const Mat4 &model, const Material &mat) {
  DrawItem d;
  d.mesh = mesh;
  d.model = model;
  d.mat = mat;
  return d;
}

inline Mat4 TRS(const Vec3 &t, const Vec3 &s, float rx = 0.0f, float ry = 0.0f, float rz = 0.0f) {
  return translation(t) * rotationZ(rz) * rotationY(ry) * rotationX(rx) * scaling(s);
}

} // namespace

MyStory::MyStory() {
  auto add = [&](Mesh m) -> const Mesh * {
    meshes.push_back(std::make_unique<Mesh>(std::move(m)));
    return meshes.back().get();
  };
  sphere = add(meshgen::sphere(22, 32));
  cylinder = add(meshgen::cylinder(28, 0.0f, 1.0f, 1.0f, 1.0f, true));
  cone = add(meshgen::cylinder(18, 0.0f, 1.0f, 1.0f, 0.01f, true));
  ground = add(meshgen::groundPlane(40.0f, 40.0f, 40, 40));

  Material meadow;
  meadow.pattern = Pattern::Ground;
  meadow.color = srgb(0x6E9B5E);
  meadow.color2 = srgb(0xA5BE72);
  meadow.seed = 0.4f;
  meadow.spec = 0.04f;
  meadow.castShadow = false;
  world.push_back(mk(ground, translation(Vec3{0.0f, 0.0f, -2.0f}), meadow));

  Material stone;
  stone.pattern = Pattern::Plaster;
  stone.color = srgb(0xD9D4C4);
  stone.color2 = srgb(0xA8A18C);
  stone.spec = 0.2f;
  world.push_back(mk(cylinder, TRS(Vec3{0.0f, 0.0f, 0.0f}, Vec3{1.0f, 0.42f, 1.0f}), stone));
  world.push_back(mk(cylinder, TRS(Vec3{0.0f, 0.42f, 0.0f}, Vec3{1.1f, 0.06f, 1.1f}), solid(0xD9A94F, 0.55f, 44.0f)));

  // A few trees for depth.
  for (int i = 0; i < 4; ++i) {
    float x = -4.2f + 2.8f * static_cast<float>(i);
    float z = -4.5f - 0.4f * std::sin(static_cast<float>(i) * 1.9f);
    float h = 3.6f + 0.6f * std::sin(static_cast<float>(i) * 2.3f);
    Material trunk;
    trunk.pattern = Pattern::Wood;
    trunk.color = srgb(0x6A4A36);
    trunk.color2 = srgb(0x463025);
    world.push_back(mk(cylinder, TRS(Vec3{x, 0.0f, z}, Vec3{0.12f, h * 0.42f, 0.12f}), trunk));
    for (int layer = 0; layer < 3; ++layer) {
      Material leaves;
      leaves.pattern = Pattern::Foliage;
      leaves.color = srgb(layer % 2 == 0 ? 0x3F6B55 : 0x4F7E5F);
      leaves.color2 = srgb(0x8CB077);
      leaves.seed = 3.0f + static_cast<float>(i) + layer * 1.3f;
      leaves.noiseScale = 2.2f;
      leaves.spec = 0.04f;
      float fy = h * (0.18f + 0.20f * static_cast<float>(layer));
      float fy2 = h * (0.58f + 0.20f * static_cast<float>(layer));
      float rad = h * (0.26f - 0.045f * static_cast<float>(layer));
      world.push_back(mk(cone, TRS(Vec3{x, fy, z}, Vec3{rad, fy2, rad}, 0.0f, i * 0.7f, 0.0f), leaves));
    }
  }
}

SceneFrame MyStory::frame(float time) {
  SceneFrame sc;
  sc.items = world;

  // Slow orbit camera around the pedestal.
  Vec3 target{0.0f, 1.15f, 0.0f};
  float angle = 0.35f + 0.16f * time;
  sc.camera.target = target;
  sc.camera.pos = target + Vec3{std::sin(angle) * 5.8f, 1.15f, std::cos(angle) * 5.8f};
  sc.camera.fovYDeg = 34.0f;
  applyCameraOrbit(sc.camera, orbit);

  // Replace this with your own scene choreography.
  float bob = 1.45f + 0.10f * std::sin(time * 1.4f);
  Material orb;
  orb.pattern = Pattern::Custom;
  orb.albedo = checkerAlbedo;
  orb.color = srgb(0xE76F51);
  orb.color2 = srgb(0xFFE8C8);
  orb.seed = 0.5f;
  orb.spec = 0.4f;
  orb.shininess = 44.0f;
  sc.items.push_back(mk(sphere, translation(Vec3{0.0f, bob, 0.0f}) * rotationY(time * 0.8f) * scaling(Vec3{0.55f, 0.55f, 0.55f}), orb));

  // A warm local light and a couple of fireflies.
  sc.pointLights.push_back({Vec3{0.0f, bob, 0.8f}, Vec3{1.0f, 0.68f, 0.42f}, 1.1f, 4.0f});
  for (int i = 0; i < 2; ++i) {
    Glow g;
    g.world = Vec3{-1.2f + 2.4f * static_cast<float>(i), 1.2f + 0.3f * std::sin(time * 1.2f + static_cast<float>(i)), 0.8f};
    g.color = Vec3{1.0f, 0.76f, 0.46f};
    g.worldRadius = 0.16f;
    g.intensity = 0.45f + 0.25f * std::sin(time * 2.0f + static_cast<float>(i));
    sc.glows.push_back(g);
  }
  return sc;
}

void MyStory::applyOverlay(Image &image, float time) { applyTemplateOverlay(image, time); }

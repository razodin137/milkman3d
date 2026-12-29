#include "scene.hpp"

#include <milkman3d/renderer.hpp>

using namespace milkman3d;

namespace {

Vec3 ribbonAlbedo(const Material &m, const Vec3 &wp, const Vec3 &lp) {
  (void)wp;
  Vec3 p = normalize(lp);
  float lon = std::atan2(p.x, p.z) / TAU + 0.5f;
  float lat = std::asin(clampf(p.y, -1.0f, 1.0f)) / PI + 0.5f;
  float wave = std::sin(lon * TAU * 4.0f + lat * 14.0f + m.seed);
  float band = smoothstep(-0.22f, 0.22f, wave);
  Vec3 c = lerp(m.color, m.color2, band);
  return c * (0.82f + 0.34f * valueNoise2(lon * 38.0f, lat * 26.0f));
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

Material foliage(uint32_t a, uint32_t b, float seed) {
  Material m;
  m.pattern = Pattern::Foliage;
  m.color = srgb(a);
  m.color2 = srgb(b);
  m.seed = seed;
  m.noiseScale = 2.4f;
  m.spec = 0.05f;
  return m;
}

} // namespace

HelloScene::HelloScene() {
  auto add = [&](Mesh m) -> const Mesh * {
    meshes.push_back(std::make_unique<Mesh>(std::move(m)));
    return meshes.back().get();
  };
  sphere = add(meshgen::sphere(22, 32));
  sphereLow = add(meshgen::sphere(10, 14));
  sphereTiny = add(meshgen::sphere(6, 9));
  cylinder = add(meshgen::cylinder(32, 0.0f, 1.0f, 1.0f, 1.0f, true));
  cone = add(meshgen::cylinder(18, 0.0f, 1.0f, 1.0f, 0.01f, true));
  box = add(meshgen::box());
  ground = add(meshgen::groundPlane(44.0f, 44.0f, 40, 40));
  ring = add(meshgen::torus(0.86f, 0.035f, 64, 14));

  // Meadow.
  {
    Material meadow;
    meadow.pattern = Pattern::Ground;
    meadow.color = srgb(0x527B58);
    meadow.color2 = srgb(0x86A56A);
    meadow.seed = 1.9f;
    meadow.spec = 0.04f;
    meadow.castShadow = false;
    world.push_back(mk(ground, translation(Vec3{0.0f, 0.0f, -3.0f}), meadow));
  }

  // Stone pedestal and gold cap.
  {
    Material stone;
    stone.pattern = Pattern::Plaster;
    stone.color = srgb(0xB8B4CC);
    stone.color2 = srgb(0x7D7898);
    stone.spec = 0.2f;
    stone.shininess = 32.0f;
    world.push_back(mk(cylinder, TRS(Vec3{0.0f, 0.0f, 0.0f}, Vec3{0.95f, 0.46f, 0.95f}), stone));
    world.push_back(mk(cylinder, TRS(Vec3{0.0f, 0.46f, 0.0f}, Vec3{1.08f, 0.07f, 1.08f}), stone));
    world.push_back(mk(cylinder, TRS(Vec3{0.0f, 0.53f, 0.0f}, Vec3{1.14f, 0.055f, 1.14f}), solid(0xE8B85A, 0.55f, 46.0f)));
    world.push_back(mk(cylinder, TRS(Vec3{0.0f, 0.0f, 0.0f}, Vec3{1.18f, 0.05f, 1.18f}), solid(0x3A3A58, 0.18f, 22.0f)));
  }

  // Background pines.
  for (int i = 0; i < 7; ++i) {
    float x = -7.8f + 2.55f * static_cast<float>(i);
    float z = -5.0f - 0.5f * std::sin(static_cast<float>(i) * 1.7f);
    float h = 3.8f + 0.8f * std::sin(static_cast<float>(i) * 2.1f);
    Material trunk;
    trunk.pattern = Pattern::Wood;
    trunk.color = srgb(0x5E4638);
    trunk.color2 = srgb(0x3A2B24);
    world.push_back(mk(cylinder, TRS(Vec3{x, 0.0f, z}, Vec3{0.13f, h * 0.45f, 0.13f}), trunk));
    for (int layer = 0; layer < 3; ++layer) {
      float fy = h * (0.18f + 0.2f * static_cast<float>(layer));
      float fy2 = h * (0.56f + 0.22f * static_cast<float>(layer));
      float rad = h * (0.27f - 0.045f * static_cast<float>(layer));
      Material needles = foliage(layer % 2 == 0 ? 0x2E5760 : 0x3B6A66, 0x6B967E, 2.0f + i + layer * 1.7f);
      world.push_back(mk(cone, TRS(Vec3{x, fy, z}, Vec3{rad, fy2, rad}, 0.0f, i * 0.6f, 0.0f), needles));
    }
  }

  // Bushes.
  for (int i = 0; i < 5; ++i) {
    float x = -3.4f + 1.7f * static_cast<float>(i);
    float z = -1.6f - 0.45f * std::cos(static_cast<float>(i) * 1.4f);
    float s = 0.55f + 0.16f * std::sin(static_cast<float>(i) * 2.3f);
    Material bushes = foliage(i % 2 == 0 ? 0x3E6D5B : 0x4A7B60, 0x7BA377, 4.0f + static_cast<float>(i));
    world.push_back(mk(sphere, TRS(Vec3{x, s * 0.55f, z}, Vec3{s, s * 0.72f, s * 0.8f}), bushes));
    world.push_back(mk(sphereLow, TRS(Vec3{x + 0.45f * s, s * 0.4f, z + 0.2f}, Vec3{s * 0.6f, s * 0.5f, s * 0.55f}), bushes));
  }

  // Three little stones in front of the pedestal.
  for (int i = 0; i < 3; ++i) {
    float x = -0.85f + 0.85f * static_cast<float>(i);
    Material pebble;
    pebble.pattern = Pattern::Plaster;
    pebble.color = srgb(i % 2 == 0 ? 0x9A92B4 : 0x8780A4);
    pebble.color2 = srgb(0x6C6588);
    pebble.spec = 0.12f;
    pebble.castShadow = false;
    world.push_back(mk(sphere, TRS(Vec3{x, 0.03f, 1.75f + 0.18f * std::sin(i * 1.9f)}, Vec3{0.34f, 0.05f, 0.24f}, 0.0f, i * 0.8f, 0.0f), pebble));
  }
}

SceneFrame HelloScene::frame(float time) {
  SceneFrame sc;
  sc.items = world;

  // Twilight garden look, entirely through Environment/PostConfig.
  Environment &env = sc.environment;
  env.sunDir = normalize(Vec3{-0.50f, 0.52f, 0.66f});
  env.sunColor = {1.0f, 0.68f, 0.46f};
  env.sunIntensity = 2.50f;
  env.skyAmbient = {0.32f, 0.38f, 0.66f};
  env.groundAmbient = {0.19f, 0.16f, 0.25f};
  env.ambientStrength = 0.72f;
  env.fillColor = {0.48f, 0.54f, 0.90f};
  env.fillStrength = 0.28f;
  env.fogColor = {0.60f, 0.42f, 0.58f};
  env.fogStart = 7.0f;
  env.fogDensity = 0.030f;
  env.fogMax = 0.70f;
  env.skyZenith = {0.045f, 0.055f, 0.26f};
  env.skyMid = {0.52f, 0.28f, 0.52f};
  env.skyHorizon = {1.05f, 0.55f, 0.38f};
  env.skyHorizonToMid = 0.12f;
  env.skyMidStart = 0.07f;
  env.skyMidEnd = 0.42f;
  env.sunDiscDir = normalize(Vec3{-0.50f, 0.16f, 0.85f});
  env.sunDiscColor = {1.0f, 0.58f, 0.34f};
  env.sunDiscIntensity = 18.0f;
  env.sunHaloIntensity = 1.15f;
  env.cloudShadowColor = {0.30f, 0.22f, 0.46f};
  env.cloudLitColor = {1.20f, 0.72f, 0.72f};
  env.cloudSunColor = {0.85f, 0.36f, 0.20f};
  env.cloudCoverage = 0.56f;
  env.cloudOpacity = 0.80f;
  env.shadowCenter = {0.0f, 1.3f, 0.0f};
  env.shadowExtentX = 7.0f;
  env.shadowExtentY = 6.0f;
  env.shadowDistance = 18.0f;
  env.shadowNear = 0.5f;
  env.shadowFar = 36.0f;
  sc.post.exposure = 1.01f;
  sc.post.bloomStrength = 0.72f;
  sc.post.saturation = 1.07f;

  // Slow orbit camera.
  Vec3 target{0.0f, 1.22f, 0.0f};
  float angle = 0.28f + 0.11f * time + 0.08f * std::sin(time * 0.35f);
  float dist = 6.3f;
  sc.camera.target = target;
  sc.camera.pos = target + Vec3{std::sin(angle) * dist, 1.35f + 0.12f * std::sin(time * 0.5f), std::cos(angle) * dist};
  sc.camera.fovYDeg = 32.0f;
  applyCameraOrbit(sc.camera, orbit);

  // Floating ribbon-wrapped orb.
  float bob = 1.58f + 0.10f * std::sin(time * 1.05f);
  Mat4 orbT = translation(Vec3{0.0f, bob, 0.0f}) * rotationY(time * 0.55f) * rotationZ(0.22f * std::sin(time * 0.8f)) *
              scaling(Vec3{0.58f, 0.58f, 0.58f});
  Material orbMat;
  orbMat.pattern = Pattern::Custom;
  orbMat.albedo = ribbonAlbedo;
  orbMat.color = srgb(0xFF7566);
  orbMat.color2 = srgb(0xFFE9C8);
  orbMat.seed = 0.7f;
  orbMat.spec = 0.45f;
  orbMat.shininess = 48.0f;
  sc.items.push_back(mk(sphere, orbT, orbMat));

  // Tilted gold rings.
  Material gold = solid(0xF2C56B, 0.65f, 52.0f);
  sc.items.push_back(mk(ring, translation(Vec3{0.0f, bob, 0.0f}) * rotationY(time * 0.4f) * rotationZ(0.55f) * rotationX(0.35f), gold));
  sc.items.push_back(mk(ring, translation(Vec3{0.0f, bob, 0.0f}) * rotationY(-time * 0.33f + 1.2f) * rotationZ(-0.72f) * rotationX(0.9f) *
                                  scaling(0.88f), solid(0x9CE0E6, 0.6f, 54.0f)));

  // Three orbiting satellites.
  const uint32_t satelliteHex[3] = {0x63D2D8, 0xF58AA8, 0xFFD36E};
  for (int i = 0; i < 3; ++i) {
    float a = time * (0.75f + 0.12f * static_cast<float>(i)) + TAU * static_cast<float>(i) / 3.0f;
    float r = 1.02f + 0.10f * static_cast<float>(i);
    Vec3 p{std::cos(a) * r, bob + 0.32f * std::sin(a * 1.7f + static_cast<float>(i)), std::sin(a) * r * 0.72f};
    Material sat = solid(satelliteHex[i], 0.45f, 42.0f);
    sat.emission = 0.22f;
    sc.items.push_back(mk(sphereLow, translation(p) * scaling(Vec3{0.14f, 0.14f, 0.14f}), sat));
    Glow g;
    g.world = p;
    g.color = srgb(satelliteHex[i]);
    g.worldRadius = 0.20f;
    g.intensity = 0.45f;
    sc.glows.push_back(g);
  }

  // Warm lantern-like light at the orb plus a few floating motes.
  sc.pointLights.push_back({Vec3{0.0f, bob, 0.7f}, Vec3{1.0f, 0.64f, 0.38f}, 1.55f, 4.6f});
  for (int i = 0; i < 26; ++i) {
    float fi = static_cast<float>(i);
    float bx = -3.4f + 6.8f * std::fmod(fi * 0.6180339f + 0.17f, 1.0f);
    float by = 0.5f + 2.7f * std::fmod(fi * 0.381966f + 0.31f, 1.0f);
    float bz = -1.8f + 3.4f * std::fmod(fi * 0.5321f + 0.43f, 1.0f);
    Vec3 p{bx + 0.22f * std::sin(time * 0.6f + fi * 1.7f), by + 0.16f * std::sin(time * 0.8f + fi * 2.3f), bz};
    float tw = 0.5f + 0.5f * std::sin(time * 1.6f + fi * 3.1f);
    Glow g;
    g.world = p;
    g.color = i % 3 == 0 ? Vec3{0.85f, 0.65f, 1.0f} : Vec3{1.0f, 0.72f, 0.42f};
    g.worldRadius = 0.03f + 0.02f * std::fmod(fi * 0.271f, 1.0f);
    g.intensity = 0.45f + 0.85f * tw * tw;
    sc.glows.push_back(g);
  }
  return sc;
}

void HelloScene::applyOverlay(Image &image, float time) { applyHelloOverlay(image, time); }

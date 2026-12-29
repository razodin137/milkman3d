#pragma once

#include "math.hpp"
#include "mesh.hpp"

#include <cstdint>
#include <vector>

namespace milkman3d {

struct DrawItem {
  const Mesh *mesh = nullptr;
  Mat4 model = Mat4::identity();
  Material mat;
};

struct PointLight {
  Vec3 pos;
  Vec3 color;
  float intensity = 0.0f;
  float radius = 4.0f;
};

struct Glow {
  Vec3 world;
  Vec3 color;
  float worldRadius = 0.04f;
  float intensity = 1.0f;
};

struct Camera {
  Vec3 pos{0.0f, 2.8f, 12.5f};
  Vec3 target{0.4f, 2.1f, 1.2f};
  Vec3 up{0.0f, 1.0f, 0.0f};
  float fovYDeg = 30.0f;
};

struct CameraOrbit {
  float yaw = 0.0f;
  float pitch = 0.0f;
  float zoom = 1.0f;
};

// Orbit the camera around its own target. Used by viewers and cutaway tools.
inline void applyCameraOrbit(Camera &cam, const CameraOrbit &orbit) {
  if (orbit.yaw == 0.0f && orbit.pitch == 0.0f && orbit.zoom == 1.0f) return;
  Vec3 rel = cam.pos - cam.target;
  float dist = length(rel);
  float baseYaw = std::atan2(rel.x, rel.z);
  float basePitch = std::asin(clampf(rel.y / std::max(dist, 1e-4f), -1.0f, 1.0f));
  float yaw = baseYaw + orbit.yaw;
  float pitch = clampf(basePitch + orbit.pitch, -0.25f, 1.05f);
  float newDist = dist * clampf(orbit.zoom, 0.38f, 1.75f);
  cam.pos = cam.target + Vec3{std::sin(yaw) * std::cos(pitch), std::sin(pitch), std::cos(yaw) * std::cos(pitch)} * newDist;
}

// Everything that controls the look of the light and atmosphere. Defaults are a warm
// golden-hour setup; override any field per frame or per scene.
struct Environment {
  // Direct sun and ambient fill.
  Vec3 sunDir = normalize(Vec3{-0.48f, 0.50f, 0.72f});
  Vec3 sunColor{1.0f, 0.67f, 0.40f};
  float sunIntensity = 2.62f;
  Vec3 skyAmbient{0.37f, 0.45f, 0.72f};
  Vec3 groundAmbient{0.24f, 0.18f, 0.16f};
  float ambientStrength = 0.64f;
  Vec3 fillDir = normalize(Vec3{0.55f, 0.25f, 0.80f});
  Vec3 fillColor{0.56f, 0.64f, 0.86f};
  float fillStrength = 0.24f;

  // Distance haze.
  Vec3 fogColor{0.88f, 0.58f, 0.40f};
  float fogStart = 8.0f;
  float fogDensity = 0.021f;
  float fogMax = 0.68f;

  // Soft wrapped diffuse and cool rim for fur / organic spotted materials.
  float furWrap = 0.20f;
  Vec3 furRimColor{0.32f, 0.40f, 0.58f};
  float furRimStrength = 0.35f;

  // Gradient sky and sun glow.
  Vec3 skyZenith{0.075f, 0.16f, 0.54f};
  Vec3 skyMid{0.93f, 0.42f, 0.36f};
  Vec3 skyHorizon{1.12f, 0.66f, 0.30f};
  float skyHorizonToMid = 0.11f;
  float skyMidStart = 0.06f;
  float skyMidEnd = 0.44f;
  Vec3 sunDiscDir = normalize(Vec3{-0.50f, 0.245f, 0.83f});
  Vec3 sunDiscColor{1.0f, 0.56f, 0.25f};
  float sunDiscSharpness = 1800.0f;
  float sunDiscIntensity = 20.0f;
  float sunHaloSharpness = 95.0f;
  float sunHaloIntensity = 1.35f;
  float sunHaloWideSharpness = 12.0f;
  float sunHaloWideIntensity = 0.34f;

  // Soft procedural clouds.
  bool clouds = true;
  Vec3 cloudShadowColor{0.60f, 0.30f, 0.44f};
  Vec3 cloudLitColor{1.30f, 0.78f, 0.58f};
  Vec3 cloudSunColor{0.85f, 0.38f, 0.16f};
  float cloudCoverage = 0.545f;
  float cloudSoftness = 0.225f;
  float cloudOpacity = 0.82f;
  float cloudDrift = 0.010f;
  float cloudDriftY = 0.004f;
  float cloudSunGlowSharpness = 9.0f;
  float cloudSunGlow = 0.65f;
  float cloudLowFadeStart = 0.02f;
  float cloudLowFadeEnd = 0.12f;
  float cloudHighFadeStart = 0.42f;
  float cloudHighFadeEnd = 0.76f;

  // Orthographic shadow camera around shadowCenter.
  Vec3 shadowCenter{0.0f, 1.8f, 0.5f};
  float shadowExtentX = 11.0f;
  float shadowExtentY = 9.0f;
  float shadowDistance = 24.0f;
  float shadowNear = 0.5f;
  float shadowFar = 48.0f;
};

struct PostConfig {
  float exposure = 0.95f;
  float bloomThreshold = 0.86f;
  float bloomStrength = 0.62f;
  float saturation = 1.055f;
  float contrast = 0.062f;
  Vec3 highlightWarm{0.040f, 0.006f, -0.038f};
  Vec3 shadowCool{0.008f, 0.014f, 0.034f};
  float shadowCoolRange = 0.36f;
  float highlightStart = 0.42f;
  float highlightEnd = 0.95f;
  float vignette = 0.20f;
  float grain = 1.6f;
};

struct SceneFrame {
  Camera camera;
  Environment environment;
  PostConfig post;
  std::vector<DrawItem> items;
  std::vector<Glow> glows;
  std::vector<PointLight> pointLights;
};

struct Image {
  int w = 0;
  int h = 0;
  std::vector<uint8_t> rgb;
};

class Renderer {
public:
  Renderer(int outW, int outH, int supersample = 2);

  Image render(const SceneFrame &scene, float time);

  // Quality switches used by the interactive viewer.
  void setShadowsEnabled(bool enabled) { shadowsEnabled_ = enabled; }
  void setBloomEnabled(bool enabled) { bloomEnabled_ = enabled; }
  void setShadowSize(int size);

private:
  struct RTri {
    float x[3]{}, y[3]{}, z[3]{}, invW[3]{};
    float minX = 0, maxX = 0, minY = 0, maxY = 0;
    Vec3 world[3], normal[3], local[3];
    const DrawItem *item = nullptr;
  };

  struct ShadowTri {
    float x[3]{}, y[3]{}, z[3]{};
    float minX = 0, maxX = 0, minY = 0, maxY = 0;
  };

  int outW_, outH_;
  int ss_;
  int renW_, renH_;
  int shadowSize_ = 2048;
  int threadCount_ = 1;
  bool shadowsEnabled_ = true;
  bool bloomEnabled_ = true;

  std::vector<float> shadowDepth_;
  std::vector<Vec3> hdr_;
  std::vector<float> depth_;
  std::vector<uint8_t> outRgb_;
  std::vector<Vec3> hdrFinal_;
  std::vector<Vec3> skyBuf_;
  int skyW_ = 0, skyH_ = 0;
  std::vector<Vec3> bloomA_, bloomB_;
  int bloomW_ = 0, bloomH_ = 0;

  // Per-frame state.
  Camera cam_;
  Mat4 view_, proj_, viewProj_;
  Mat4 lightViewProj_;
  Vec3 camForward_, camRight_, camUp_;
  float tanHalfFov_ = 0.0f;
  float time_ = 0.0f;
  const Environment *env_ = nullptr;
  const PostConfig *post_ = nullptr;
  const std::vector<PointLight> *pointLights_ = nullptr;
  std::vector<RTri> trisOpaque_;
  std::vector<RTri> trisTrans_;
  std::vector<ShadowTri> shadowTris_;

  template <typename Fn>
  void parallelFor(int count, Fn &&fn) const;
  template <typename Fn>
  void parallelBands(int count, Fn &&fn) const;

  void setupCamera(const Camera &cam);
  void buildShadowMap(const SceneFrame &scene);
  void buildRasterLists(const SceneFrame &scene);
  void rasterizeShadow(const ShadowTri &tr, int rowBegin, int rowEnd);
  void renderOpaqueRows(int rowBegin, int rowEnd);
  void renderTransparentRows(int rowBegin, int rowEnd);
  void buildSky();
  void projectTriangle(const DrawItem &item, uint32_t i0, uint32_t i1, uint32_t i2,
                       const Mat4 &normalMat, bool transparent, std::vector<RTri> &out);
  float shadowFactor(const Vec3 &worldPos, const Vec3 &normal, float ndl) const;
  Vec3 shade(const DrawItem &item, const Vec3 &worldPos, const Vec3 &normal, const Vec3 &localPos,
             const Vec3 &viewDir) const;
  Vec3 skyColor(const Vec3 &dir, float time) const;
  void downsampleHdr();
  void applyGlows(const SceneFrame &scene);
  void bloomPass();
  void tonemapToRgb();
  static Vec3 materialAlbedo(const Material &m, const Vec3 &wp, const Vec3 &lp);
  static float spotsMask(const Vec3 &dir, float freq, float radius, float seed);
};

} // namespace milkman3d

#include <milkman3d/audio.hpp>
#include <milkman3d/math.hpp>
#include <milkman3d/mesh.hpp>
#include <milkman3d/overlay.hpp>
#include <milkman3d/renderer.hpp>

#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>

using namespace milkman3d;

namespace {

int gFailures = 0;

void check(bool ok, const char *what) {
  if (!ok) {
    ++gFailures;
    std::fprintf(stderr, "FAIL: %s\n", what);
  }
}

bool near(float a, float b, float eps = 1e-4f) { return std::fabs(a - b) <= eps; }

void testMath() {
  Mat4 m = translation(Vec3{1.5f, -2.0f, 3.25f}) * rotationY(0.7f) * rotationZ(-0.3f) * scaling(Vec3{2.0f, 0.5f, 1.25f});
  Mat4 inv = inverse(m);
  Mat4 id = m * inv;
  float err = 0.0f;
  for (int i = 0; i < 4; ++i)
    for (int j = 0; j < 4; ++j) err = std::max(err, std::fabs(id.m[i][j] - (i == j ? 1.0f : 0.0f)));
  check(err < 1e-4f, "matrix inverse round-trips");

  Vec3 raw{1.0f, 2.0f, -1.0f};
  Vec3 dir = normalize(raw);
  check(near(length(dir), 1.0f), "normalize returns unit length");
  check(near(dot(dir, raw), length(raw)), "dot product with unit vector gives length");

  // A scaled capsule must land exactly on its two endpoints.
  Vec3 a{-1.0f, 0.5f, 2.0f}, b{2.0f, 3.0f, 0.25f};
  Mat4 am = alignCapsule(a, b, 0.2f);
  Vec3 p0 = transformPoint(am, Vec3{0.0f, -2.0f, 0.0f});
  Vec3 p1 = transformPoint(am, Vec3{0.0f, 2.0f, 0.0f});
  check(length(p0 - a) < 1e-4f && length(p1 - b) < 1e-4f, "alignCapsule maps unit capsule endpoints to a and b");

  Camera cam;
  cam.pos = Vec3{0.0f, 2.0f, 10.0f};
  cam.target = Vec3{0.0f, 1.0f, 0.0f};
  float before = length(cam.pos - cam.target);
  CameraOrbit orbit;
  orbit.yaw = 0.4f;
  orbit.zoom = 0.8f;
  applyCameraOrbit(cam, orbit);
  check(near(length(cam.pos - cam.target), before * 0.8f, 1e-3f), "applyCameraOrbit preserves distance at zoom");
  check(cam.pos.x > 0.5f, "applyCameraOrbit rotates around target");
}

void testMeshes() {
  Mesh sphere = meshgen::sphere(8, 12);
  check(!sphere.vertices.empty() && !sphere.indices.empty(), "sphere has geometry");
  bool normalsOk = true;
  for (const Vertex &v : sphere.vertices) normalsOk = normalsOk && near(length(v.normal), 1.0f, 1e-3f);
  check(normalsOk, "sphere normals are unit length");
  for (const Mesh *m : {&sphere}) {
    for (uint32_t i : m->indices) check(i < m->vertices.size(), "mesh indices are in range");
  }

  Mesh capsule = meshgen::capsule(12, 3);
  float minY = 1e9f, maxY = -1e9f;
  for (const Vertex &v : capsule.vertices) {
    minY = std::min(minY, v.pos.y);
    maxY = std::max(maxY, v.pos.y);
  }
  check(near(minY, -2.0f, 1e-3f) && near(maxY, 2.0f, 1e-3f), "unit capsule spans y in [-2, 2]");

  Mesh box = meshgen::box(2.0f, 3.0f, 4.0f);
  check(box.vertices.size() == 24 && box.indices.size() == 36, "box has 24 vertices and 12 triangles");
  check(!meshgen::lathe({{0.0f, 0.0f}, {0.5f, 0.2f}, {0.5f, 0.8f}, {0.0f, 1.0f}}, 16).indices.empty(),
        "lathe produces geometry");
  check(!meshgen::archPanel(1.0f, 2.0f, 0.1f).indices.empty(), "arch panel produces geometry");
  check(!meshgen::archFrame(1.4f, 2.3f, 1.0f, 2.0f, 0.1f).indices.empty(), "arch frame produces geometry");
  check(!meshgen::roofPanel(4.0f, 2.0f, 0.1f).indices.empty(), "roof panel produces geometry");
  check(!meshgen::tube({{0, 0, 0}, {0.5f, 0.2f, 0}, {1.0f, 0, 0}}, 0.05f, 6).indices.empty(),
        "tube produces geometry");
  check(!meshgen::groundPlane(10.0f, 10.0f, 4, 4).indices.empty(), "ground plane produces geometry");
}

std::atomic<int> gCustomCalls{0};

Vec3 customStripes(const Material &m, const Vec3 &wp, const Vec3 &lp) {
  (void)wp;
  (void)lp;
  ++gCustomCalls;
  return m.color;
}

void testRenderer() {
  Renderer renderer(192, 108, 1);
  renderer.setShadowSize(512);

  Mesh sphere = meshgen::sphere(16, 24);
  Mesh ground = meshgen::groundPlane(30.0f, 30.0f, 24, 24);
  Mesh box = meshgen::box(1.0f, 1.0f, 1.0f);

  auto buildScene = [&](bool withShadows) {
    SceneFrame sc;
    sc.camera.pos = Vec3{0.0f, 2.2f, 7.0f};
    sc.camera.target = Vec3{0.0f, 1.0f, 0.0f};
    sc.camera.fovYDeg = 38.0f;
    sc.environment = Environment{};
    sc.environment.sunDir = normalize(Vec3{-0.55f, 0.55f, 0.65f});
    sc.environment.clouds = false;

    Material groundMat;
    groundMat.pattern = Pattern::Ground;
    groundMat.color = srgb(0x6E994E);
    groundMat.color2 = srgb(0xA6BC64);
    DrawItem g;
    g.mesh = &ground;
    g.model = Mat4::identity();
    g.mat = groundMat;
    sc.items.push_back(g);

    Material sphereMat;
    sphereMat.pattern = Pattern::Custom;
    sphereMat.albedo = customStripes;
    sphereMat.color = srgb(0xE76F51);
    sphereMat.spec = 0.4f;
    DrawItem s;
    s.mesh = &sphere;
    s.model = translation(Vec3{0.0f, 1.0f, 0.0f}) * scaling(Vec3{0.8f, 0.8f, 0.8f});
    s.mat = sphereMat;
    sc.items.push_back(s);

    Material paneMat;
    paneMat.pattern = Pattern::Pane;
    paneMat.color = srgb(0xFFD27A);
    paneMat.color2 = srgb(0xFF9A47);
    paneMat.emission = 1.6f;
    paneMat.castShadow = false;
    DrawItem lantern;
    lantern.mesh = &box;
    lantern.model = translation(Vec3{2.0f, 1.4f, 0.5f}) * scaling(Vec3{0.25f, 0.4f, 0.25f});
    lantern.mat = paneMat;
    sc.items.push_back(lantern);

    sc.pointLights.push_back({Vec3{2.0f, 1.4f, 0.5f}, Vec3{1.0f, 0.6f, 0.3f}, 1.2f, 3.0f});
    Glow glow;
    glow.world = Vec3{2.0f, 1.5f, 0.6f};
    glow.color = Vec3{1.0f, 0.7f, 0.4f};
    glow.worldRadius = 0.25f;
    glow.intensity = 0.8f;
    sc.glows.push_back(glow);
    (void)withShadows;
    return sc;
  };

  gCustomCalls.store(0);
  SceneFrame scene = buildScene(true);
  renderer.setShadowsEnabled(true);
  Image lit = renderer.render(scene, 1.0f);
  check(lit.w == 192 && lit.h == 108 && lit.rgb.size() == static_cast<size_t>(192 * 108 * 3), "renderer returns RGB image");
  check(gCustomCalls.load() > 0, "custom albedo callback is invoked");
  long bright = 0;
  for (size_t i = 0; i < lit.rgb.size(); i += 3) bright += (lit.rgb[i] + lit.rgb[i + 1] + lit.rgb[i + 2]) > 30 ? 1 : 0;
  check(bright > 1000, "renderer produces a non-black image");

  renderer.setShadowsEnabled(false);
  Image unshadowed = renderer.render(scene, 1.0f);
  long diff = 0;
  for (size_t i = 0; i < lit.rgb.size(); ++i) diff += std::abs(static_cast<int>(lit.rgb[i]) - static_cast<int>(unshadowed.rgb[i]));
  check(diff > 1000, "shadow map changes the image");

  Image copy = lit;
  OverlayCanvas canvas(copy.w, copy.h);
  cairo_set_source_rgba(canvas.cr(), 1.0, 1.0, 1.0, 1.0);
  cairo_rectangle(canvas.cr(), 4.0, 4.0, 20.0, 10.0);
  cairo_fill(canvas.cr());
  canvas.commit(copy);
  size_t px = (static_cast<size_t>(8) * copy.w + 10) * 3;
  check(copy.rgb[px] == 255 && copy.rgb[px + 1] == 255 && copy.rgb[px + 2] == 255, "overlay canvas composites opaque pixels");
}

void testAudio() {
  using namespace milkman3d::audio;
  Mix a(0.4);
  resetNoise(1234u);
  addPluck(a, 0.0, 440.0, 0.3, 0.2, 0.0, false);
  addChime(a, 0.05, 880.0, 0.1, 0.2, 5.0);
  addThud(a, 0.1, 0.1, 0.0);
  Mix b(0.4);
  resetNoise(1234u);
  addPluck(b, 0.0, 440.0, 0.3, 0.2, 0.0, false);
  addChime(b, 0.05, 880.0, 0.1, 0.2, 5.0);
  addThud(b, 0.1, 0.1, 0.0);
  check(a.left == b.left && a.right == b.right, "audio synthesis is deterministic after resetNoise");
  double energy = 0.0;
  for (float v : a.left) energy += static_cast<double>(v) * v;
  check(energy > 0.01, "audio instruments write samples");

  const char *path = "build/test_audio.wav";
  WriteOptions opts;
  opts.fadeIn = 0.02;
  opts.fadeOut = 0.05;
  check(writeWav(a, path, opts), "writeWav succeeds");
  FILE *f = std::fopen(path, "rb");
  check(f != nullptr, "WAV file exists");
  if (f != nullptr) {
    char header[12] = {};
    size_t n = std::fread(header, 1, 12, f);
    std::fclose(f);
    check(n == 12 && std::memcmp(header, "RIFF", 4) == 0 && std::memcmp(header + 8, "WAVE", 4) == 0, "WAV header is RIFF/WAVE");
  }
  std::remove(path);
}

} // namespace

int main() {
  testMath();
  testMeshes();
  testRenderer();
  testAudio();
  if (gFailures > 0) {
    std::fprintf(stderr, "%d test(s) failed\n", gFailures);
    return 1;
  }
  std::printf("milkman3d tests passed\n");
  return 0;
}

#include <milkman3d/renderer.hpp>

#include <atomic>
#include <cmath>
#include <cstring>
#include <thread>

namespace milkman3d {
namespace {

constexpr int kMaxThreads = 24;

inline Vec3 acesTonemap(const Vec3 &x) {
  Vec3 v{std::max(0.0f, x.x), std::max(0.0f, x.y), std::max(0.0f, x.z)};
  Vec3 num = v * (v * 2.51f + Vec3{0.03f});
  Vec3 den = v * (v * 2.43f + Vec3{0.59f}) + Vec3{0.14f};
  return Vec3{clampf(num.x / den.x, 0.0f, 1.0f), clampf(num.y / den.y, 0.0f, 1.0f),
              clampf(num.z / den.z, 0.0f, 1.0f)};
}

inline float luma(const Vec3 &c) { return 0.2126f * c.x + 0.7152f * c.y + 0.0722f * c.z; }

} // namespace

Renderer::Renderer(int outW, int outH, int supersample) : outW_(outW), outH_(outH), ss_(std::max(1, supersample)) {
  renW_ = outW_ * ss_;
  renH_ = outH_ * ss_;
  unsigned hw = std::thread::hardware_concurrency();
  threadCount_ = static_cast<int>(std::min<unsigned>(hw == 0 ? 8u : hw, kMaxThreads));
  shadowDepth_.assign(static_cast<size_t>(shadowSize_) * shadowSize_, 1.0f);
  hdr_.assign(static_cast<size_t>(renW_) * renH_, Vec3{0.0f});
  depth_.assign(static_cast<size_t>(renW_) * renH_, 1.0e9f);
  hdrFinal_.assign(static_cast<size_t>(outW_) * outH_, Vec3{0.0f});
  outRgb_.assign(static_cast<size_t>(outW_) * outH_ * 3, 0);
  skyW_ = (renW_ + 1) / 2;
  skyH_ = (renH_ + 1) / 2;
  skyBuf_.assign(static_cast<size_t>(skyW_) * skyH_, Vec3{0.0f});
  bloomW_ = (outW_ + 3) / 4;
  bloomH_ = (outH_ + 3) / 4;
  bloomA_.assign(static_cast<size_t>(bloomW_) * bloomH_, Vec3{0.0f});
  bloomB_.assign(static_cast<size_t>(bloomW_) * bloomH_, Vec3{0.0f});
}

template <typename Fn>
void Renderer::parallelBands(int count, Fn &&fn) const {
  if (count <= 0) return;
  int workers = std::min(threadCount_, std::max(1, count / 24));
  if (workers <= 1) {
    fn(0, count);
    return;
  }
  std::vector<std::thread> threads;
  threads.reserve(static_cast<size_t>(workers));
  for (int w = 0; w < workers; ++w) {
    threads.emplace_back([&, w]() {
      int begin = count * w / workers;
      int end = count * (w + 1) / workers;
      fn(begin, end);
    });
  }
  for (std::thread &t : threads) t.join();
}

void Renderer::setShadowSize(int size) {
  int clamped = std::clamp(size, 256, 4096);
  if (clamped == shadowSize_) return;
  shadowSize_ = clamped;
  shadowDepth_.assign(static_cast<size_t>(shadowSize_) * shadowSize_, 1.0f);
}

template <typename Fn>
void Renderer::parallelFor(int count, Fn &&fn) const {
  if (count <= 0) return;
  if (threadCount_ <= 1 || count < 8) {
    fn(0, count);
    return;
  }
  std::atomic<int> next{0};
  const int chunk = 8;
  int workers = std::min(threadCount_, (count + chunk - 1) / chunk);
  std::vector<std::thread> threads;
  threads.reserve(static_cast<size_t>(workers));
  for (int w = 0; w < workers; ++w) {
    threads.emplace_back([&]() {
      for (;;) {
        int begin = next.fetch_add(chunk);
        if (begin >= count) break;
        fn(begin, std::min(begin + chunk, count));
      }
    });
  }
  for (std::thread &t : threads) t.join();
}

void Renderer::setupCamera(const Camera &cam) {
  cam_ = cam;
  view_ = lookAt(cam.pos, cam.target, cam.up);
  float aspect = static_cast<float>(renW_) / static_cast<float>(renH_);
  float fovy = cam.fovYDeg * PI / 180.0f;
  tanHalfFov_ = std::tan(fovy * 0.5f);
  proj_ = perspective(fovy, aspect, 0.1f, 80.0f);
  viewProj_ = proj_ * view_;
  camForward_ = normalize(cam.target - cam.pos);
  camRight_ = normalize(cross(camForward_, cam.up));
  camUp_ = cross(camRight_, camForward_);

  const Environment &env = *env_;
  Vec3 center = env.shadowCenter;
  Vec3 eye = center + env.sunDir * env.shadowDistance;
  Mat4 lightView = lookAt(eye, center, Vec3{0.0f, 1.0f, 0.0f});
  Mat4 lightProj = ortho(-env.shadowExtentX, env.shadowExtentX, -env.shadowExtentY, env.shadowExtentY,
                         env.shadowNear, env.shadowFar);
  lightViewProj_ = lightProj * lightView;
}

void Renderer::buildSky() {
  const float aspect = static_cast<float>(renW_) / static_cast<float>(renH_);
  parallelBands(skyH_, [&](int rowBegin, int rowEnd) {
    for (int y = rowBegin; y < rowEnd; ++y) {
      float v = 1.0f - 2.0f * (static_cast<float>(y) + 0.5f) / static_cast<float>(skyH_);
      size_t base = static_cast<size_t>(y) * skyW_;
      for (int x = 0; x < skyW_; ++x) {
        float u = 2.0f * (static_cast<float>(x) + 0.5f) / static_cast<float>(skyW_) - 1.0f;
        Vec3 dir = normalize(camForward_ + camRight_ * (u * aspect * tanHalfFov_) + camUp_ * (v * tanHalfFov_));
        skyBuf_[base + static_cast<size_t>(x)] = skyColor(dir, time_);
      }
    }
  });
}

void Renderer::renderOpaqueRows(int rowBegin, int rowEnd) {
  // Bilinear upsample of the half-resolution sky.
  for (int y = rowBegin; y < rowEnd; ++y) {
    float fy = (static_cast<float>(y) + 0.5f) * static_cast<float>(skyH_) / static_cast<float>(renH_) - 0.5f;
    int y0 = static_cast<int>(std::floor(fy));
    float ty = fy - static_cast<float>(y0);
    int ya = std::clamp(y0, 0, skyH_ - 1);
    int yb = std::clamp(y0 + 1, 0, skyH_ - 1);
    size_t rowBase = static_cast<size_t>(y) * renW_;
    for (int x = 0; x < renW_; ++x) {
      float fx = (static_cast<float>(x) + 0.5f) * static_cast<float>(skyW_) / static_cast<float>(renW_) - 0.5f;
      int x0 = static_cast<int>(std::floor(fx));
      float tx = fx - static_cast<float>(x0);
      int xa = std::clamp(x0, 0, skyW_ - 1);
      int xb = std::clamp(x0 + 1, 0, skyW_ - 1);
      Vec3 c00 = skyBuf_[static_cast<size_t>(ya) * skyW_ + xa];
      Vec3 c10 = skyBuf_[static_cast<size_t>(ya) * skyW_ + xb];
      Vec3 c01 = skyBuf_[static_cast<size_t>(yb) * skyW_ + xa];
      Vec3 c11 = skyBuf_[static_cast<size_t>(yb) * skyW_ + xb];
      hdr_[rowBase + static_cast<size_t>(x)] = lerp(lerp(c00, c10, tx), lerp(c01, c11, tx), ty);
    }
  }

  for (const RTri &tr : trisOpaque_) {
    int yStart = std::max(rowBegin, std::max(0, static_cast<int>(std::floor(tr.minY))));
    int yEnd = std::min(rowEnd - 1, std::min(renH_ - 1, static_cast<int>(std::ceil(tr.maxY))));
    if (yStart > yEnd) continue;
    int xStart = std::max(0, static_cast<int>(std::floor(tr.minX)));
    int xEnd = std::min(renW_ - 1, static_cast<int>(std::ceil(tr.maxX)));
    if (xStart > xEnd) continue;
    float area = (tr.x[1] - tr.x[0]) * (tr.y[2] - tr.y[0]) - (tr.x[2] - tr.x[0]) * (tr.y[1] - tr.y[0]);
    if (std::fabs(area) < 1e-7f) continue;
    float invArea = 1.0f / area;
    const DrawItem &item = *tr.item;

    for (int y = yStart; y <= yEnd; ++y) {
      float py = static_cast<float>(y) + 0.5f;
      size_t rowBase = static_cast<size_t>(y) * renW_;
      for (int x = xStart; x <= xEnd; ++x) {
        float px = static_cast<float>(x) + 0.5f;
        float b0 = ((tr.x[1] - px) * (tr.y[2] - py) - (tr.x[2] - px) * (tr.y[1] - py)) * invArea;
        float b1 = ((tr.x[2] - px) * (tr.y[0] - py) - (tr.x[0] - px) * (tr.y[2] - py)) * invArea;
        float b2 = 1.0f - b0 - b1;
        if (b0 < -1e-5f || b1 < -1e-5f || b2 < -1e-5f) continue;
        float z = b0 * tr.z[0] + b1 * tr.z[1] + b2 * tr.z[2];
        size_t idx = rowBase + static_cast<size_t>(x);
        if (z >= depth_[idx]) continue;
        if (z < 0.0f || z > 1.0f) continue;

        float w0 = b0 * tr.invW[0], w1 = b1 * tr.invW[1], w2 = b2 * tr.invW[2];
        float wsum = w0 + w1 + w2;
        float iw = wsum > 1e-12f ? 1.0f / wsum : 1.0f;
        Vec3 wp = (tr.world[0] * w0 + tr.world[1] * w1 + tr.world[2] * w2) * iw;
        Vec3 n = (tr.normal[0] * w0 + tr.normal[1] * w1 + tr.normal[2] * w2) * iw;
        Vec3 lp = (tr.local[0] * w0 + tr.local[1] * w1 + tr.local[2] * w2) * iw;
        Vec3 viewDir = normalize(cam_.pos - wp);
        Vec3 col = shade(item, wp, n, lp, viewDir);
        hdr_[idx] = col;
        depth_[idx] = z;
      }
    }
  }
}

void Renderer::renderTransparentRows(int rowBegin, int rowEnd) {
  for (const RTri &tr : trisTrans_) {
    int yStart = std::max(rowBegin, std::max(0, static_cast<int>(std::floor(tr.minY))));
    int yEnd = std::min(rowEnd - 1, std::min(renH_ - 1, static_cast<int>(std::ceil(tr.maxY))));
    if (yStart > yEnd) continue;
    int xStart = std::max(0, static_cast<int>(std::floor(tr.minX)));
    int xEnd = std::min(renW_ - 1, static_cast<int>(std::ceil(tr.maxX)));
    if (xStart > xEnd) continue;
    float area = (tr.x[1] - tr.x[0]) * (tr.y[2] - tr.y[0]) - (tr.x[2] - tr.x[0]) * (tr.y[1] - tr.y[0]);
    if (std::fabs(area) < 1e-7f) continue;
    float invArea = 1.0f / area;
    const DrawItem &item = *tr.item;

    for (int y = yStart; y <= yEnd; ++y) {
      float py = static_cast<float>(y) + 0.5f;
      size_t rowBase = static_cast<size_t>(y) * renW_;
      for (int x = xStart; x <= xEnd; ++x) {
        float px = static_cast<float>(x) + 0.5f;
        float b0 = ((tr.x[1] - px) * (tr.y[2] - py) - (tr.x[2] - px) * (tr.y[1] - py)) * invArea;
        float b1 = ((tr.x[2] - px) * (tr.y[0] - py) - (tr.x[0] - px) * (tr.y[2] - py)) * invArea;
        float b2 = 1.0f - b0 - b1;
        if (b0 < -1e-5f || b1 < -1e-5f || b2 < -1e-5f) continue;
        float z = b0 * tr.z[0] + b1 * tr.z[1] + b2 * tr.z[2];
        size_t idx = rowBase + static_cast<size_t>(x);
        if (z >= depth_[idx]) continue;
        if (z < 0.0f || z > 1.0f) continue;

        float w0 = b0 * tr.invW[0], w1 = b1 * tr.invW[1], w2 = b2 * tr.invW[2];
        float wsum = w0 + w1 + w2;
        float iw = wsum > 1e-12f ? 1.0f / wsum : 1.0f;
        Vec3 wp = (tr.world[0] * w0 + tr.world[1] * w1 + tr.world[2] * w2) * iw;
        Vec3 n = normalize((tr.normal[0] * w0 + tr.normal[1] * w1 + tr.normal[2] * w2) * iw);
        Vec3 lp = (tr.local[0] * w0 + tr.local[1] * w1 + tr.local[2] * w2) * iw;
        Vec3 viewDir = normalize(cam_.pos - wp);
        Vec3 col = shade(item, wp, n, lp, viewDir);
        const Material &m = item.mat;
        float ndv = std::max(0.0f, dot(n, viewDir));
        float alpha = clampf(m.alpha + m.rimAlpha * std::pow(1.0f - ndv, 2.2f), 0.0f, 1.0f);
        hdr_[idx] = hdr_[idx] * (1.0f - alpha) + col * alpha;
      }
    }
  }
}

void Renderer::projectTriangle(const DrawItem &item, uint32_t i0, uint32_t i1, uint32_t i2,
                               const Mat4 &normalMat, bool transparent, std::vector<RTri> &out) {
  const Mesh &mesh = *item.mesh;
  uint32_t ids[3] = {i0, i1, i2};
  RTri tr;
  Vec3 wp[3], wn[3], lp[3];
  float cx[3], cy[3], cz[3], cw[3];
  for (int k = 3 - 1; k >= 0; --k) {
    const Vertex &v = mesh.vertices[ids[k]];
    wp[k] = transformPoint(item.model, v.pos);
    wn[k] = normalize(transformDirection(normalMat, v.normal));
    lp[k] = v.local;
    const Mat4 &vp = viewProj_;
    cx[k] = vp.m[0][0] * wp[k].x + vp.m[0][1] * wp[k].y + vp.m[0][2] * wp[k].z + vp.m[0][3];
    cy[k] = vp.m[1][0] * wp[k].x + vp.m[1][1] * wp[k].y + vp.m[1][2] * wp[k].z + vp.m[1][3];
    cz[k] = vp.m[2][0] * wp[k].x + vp.m[2][1] * wp[k].y + vp.m[2][2] * wp[k].z + vp.m[2][3];
    cw[k] = vp.m[3][0] * wp[k].x + vp.m[3][1] * wp[k].y + vp.m[3][2] * wp[k].z + vp.m[3][3];
  }
  for (int k = 0; k < 3; ++k) {
    if (cw[k] <= 0.05f) return;
  }
  Vec3 avgN = wn[0] + wn[1] + wn[2];
  Vec3 center = (wp[0] + wp[1] + wp[2]) * (1.0f / 3.0f);
  Vec3 toCam = cam_.pos - center;
  if (dot(avgN, toCam) <= 0.0f) {
    if (!item.mat.doubleSided) return;
  }
  // Avoid degenerate screen-space triangles.
  float sx[3], sy[3];
  for (int k = 0; k < 3; ++k) {
    float invw = 1.0f / cw[k];
    float ndcx = cx[k] * invw;
    float ndcy = cy[k] * invw;
    float ndcz = cz[k] * invw;
    sx[k] = (ndcx * 0.5f + 0.5f) * static_cast<float>(renW_);
    sy[k] = (1.0f - (ndcy * 0.5f + 0.5f)) * static_cast<float>(renH_);
    tr.x[k] = sx[k];
    tr.y[k] = sy[k];
    tr.z[k] = ndcz * 0.5f + 0.5f;
    tr.invW[k] = invw;
    tr.world[k] = wp[k];
    tr.normal[k] = wn[k];
    tr.local[k] = lp[k];
  }
  float area = (sx[1] - sx[0]) * (sy[2] - sy[0]) - (sx[2] - sx[0]) * (sy[1] - sy[0]);
  if (std::fabs(area) < 1e-6f) return;
  tr.minX = std::min({sx[0], sx[1], sx[2]});
  tr.maxX = std::max({sx[0], sx[1], sx[2]});
  tr.minY = std::min({sy[0], sy[1], sy[2]});
  tr.maxY = std::max({sy[0], sy[1], sy[2]});
  if (tr.maxX < 0.0f || tr.minX > static_cast<float>(renW_) || tr.maxY < 0.0f || tr.minY > static_cast<float>(renH_)) return;
  tr.item = transparent ? &item : &item;
  out.push_back(tr);
}

void Renderer::buildRasterLists(const SceneFrame &scene) {
  trisOpaque_.clear();
  trisTrans_.clear();
  trisTrans_.reserve(3000);

  std::vector<const DrawItem *> transparentItems;
  for (const DrawItem &item : scene.items) {
    if (item.mesh != nullptr && !item.mesh->indices.empty() && item.mat.alpha < 0.999f) {
      transparentItems.push_back(&item);
    }
  }

  // Project opaque triangles in parallel; the static set is large and this setup used to run
  // on a single thread, dominating the live viewer's frame time.
  const int n = static_cast<int>(scene.items.size());
  int workers = std::min(threadCount_, std::max(1, n / 32));
  if (workers <= 1) {
    trisOpaque_.reserve(120000);
    for (const DrawItem &item : scene.items) {
      if (item.mesh == nullptr || item.mesh->indices.empty() || item.mat.alpha < 0.999f) continue;
      Mat4 nm = normalMatrix(item.model);
      const Mesh &mesh = *item.mesh;
      for (size_t t = 0; t + 2 < mesh.indices.size(); t += 3) {
        projectTriangle(item, mesh.indices[t], mesh.indices[t + 1], mesh.indices[t + 2], nm, false, trisOpaque_);
      }
    }
  } else {
    std::vector<std::vector<RTri>> locals(static_cast<size_t>(workers));
    std::vector<std::thread> threads;
    threads.reserve(static_cast<size_t>(workers));
    for (int w = 0; w < workers; ++w) {
      threads.emplace_back([&, w]() {
        int begin = n * w / workers;
        int end = n * (w + 1) / workers;
        auto &out = locals[static_cast<size_t>(w)];
        out.reserve(static_cast<size_t>(end - begin) * 60);
        for (int i = begin; i < end; ++i) {
          const DrawItem &item = scene.items[static_cast<size_t>(i)];
          if (item.mesh == nullptr || item.mesh->indices.empty() || item.mat.alpha < 0.999f) continue;
          Mat4 nm = normalMatrix(item.model);
          const Mesh &mesh = *item.mesh;
          for (size_t t = 0; t + 2 < mesh.indices.size(); t += 3) {
            projectTriangle(item, mesh.indices[t], mesh.indices[t + 1], mesh.indices[t + 2], nm, false, out);
          }
        }
      });
    }
    for (std::thread &t : threads) t.join();
    size_t total = 0;
    for (const auto &v : locals) total += v.size();
    trisOpaque_.reserve(total);
    for (auto &v : locals) trisOpaque_.insert(trisOpaque_.end(), v.begin(), v.end());
  }
  // Back-to-front for the few transparent surfaces.
  std::sort(transparentItems.begin(), transparentItems.end(), [&](const DrawItem *a, const DrawItem *b) {
    Vec3 pa = transformPoint(a->model, Vec3{0.0f, 0.0f, 0.0f});
    Vec3 pb = transformPoint(b->model, Vec3{0.0f, 0.0f, 0.0f});
    return length(pa - cam_.pos) > length(pb - cam_.pos);
  });
  // projectTriangle stores a pointer to its item argument; transparent items are stable in scene.items.
  for (const DrawItem *item : transparentItems) {
    Mat4 nm = normalMatrix(item->model);
    const Mesh &mesh = *item->mesh;
    for (size_t t = 0; t + 2 < mesh.indices.size(); t += 3) {
      projectTriangle(*item, mesh.indices[t], mesh.indices[t + 1], mesh.indices[t + 2], nm, true, trisTrans_);
    }
  }
}

void Renderer::rasterizeShadow(const ShadowTri &tr, int rowBegin, int rowEnd) {
  int yStart = std::max(rowBegin, static_cast<int>(std::floor(tr.minY)));
  int yEnd = std::min(rowEnd - 1, static_cast<int>(std::ceil(tr.maxY)));
  if (yStart > yEnd) return;
  int xStart = std::max(0, static_cast<int>(std::floor(tr.minX)));
  int xEnd = std::min(shadowSize_ - 1, static_cast<int>(std::ceil(tr.maxX)));
  if (xStart > xEnd || yStart > yEnd) return;
  float area = (tr.x[1] - tr.x[0]) * (tr.y[2] - tr.y[0]) - (tr.x[2] - tr.x[0]) * (tr.y[1] - tr.y[0]);
  if (std::fabs(area) < 1e-7f) return;
  float invArea = 1.0f / area;
  for (int y = yStart; y <= yEnd; ++y) {
    float py = static_cast<float>(y) + 0.5f;
    size_t base = static_cast<size_t>(y) * shadowSize_;
    for (int x = xStart; x <= xEnd; ++x) {
      float px = static_cast<float>(x) + 0.5f;
      float b0 = ((tr.x[1] - px) * (tr.y[2] - py) - (tr.x[2] - px) * (tr.y[1] - py)) * invArea;
      float b1 = ((tr.x[2] - px) * (tr.y[0] - py) - (tr.x[0] - px) * (tr.y[2] - py)) * invArea;
      float b2 = 1.0f - b0 - b1;
      if (b0 < -1e-5f || b1 < -1e-5f || b2 < -1e-5f) continue;
      float z = b0 * tr.z[0] + b1 * tr.z[1] + b2 * tr.z[2];
      size_t idx = base + static_cast<size_t>(x);
      if (z < shadowDepth_[idx]) shadowDepth_[idx] = z;
    }
  }
}

void Renderer::buildShadowMap(const SceneFrame &scene) {
  std::fill(shadowDepth_.begin(), shadowDepth_.end(), 1.0f);
  shadowTris_.clear();
  const float sizeF = static_cast<float>(shadowSize_);
  const Mat4 &vp = lightViewProj_;
  auto collect = [&](int begin, int end, std::vector<ShadowTri> &out) {
    for (int i = begin; i < end; ++i) {
      const DrawItem &item = scene.items[static_cast<size_t>(i)];
      if (item.mesh == nullptr || !item.mat.castShadow || item.mat.alpha < 0.999f) continue;
      const Mesh &mesh = *item.mesh;
      // Petals, flower centres, stems and grass blades are far too small to need shadows;
      // skipping them cuts the shadow triangle count by roughly a quarter.
      if (mesh.indices.size() <= 36 || mesh.indices.size() == 324) continue;
      for (size_t t = 0; t + 2 < mesh.indices.size(); t += 3) {
        uint32_t ids[3] = {mesh.indices[t], mesh.indices[t + 1], mesh.indices[t + 2]};
        ShadowTri tr;
        bool ok = true;
        for (int k = 0; k < 3; ++k) {
          Vec3 wp = transformPoint(item.model, mesh.vertices[ids[k]].pos);
          float cx = vp.m[0][0] * wp.x + vp.m[0][1] * wp.y + vp.m[0][2] * wp.z + vp.m[0][3];
          float cy = vp.m[1][0] * wp.x + vp.m[1][1] * wp.y + vp.m[1][2] * wp.z + vp.m[1][3];
          float cz = vp.m[2][0] * wp.x + vp.m[2][1] * wp.y + vp.m[2][2] * wp.z + vp.m[2][3];
          float cw = vp.m[3][0] * wp.x + vp.m[3][1] * wp.y + vp.m[3][2] * wp.z + vp.m[3][3];
          if (cw <= 0.01f) {
            ok = false;
            break;
          }
          float invw = 1.0f / cw;
          tr.x[k] = (cx * invw * 0.5f + 0.5f) * sizeF;
          tr.y[k] = (1.0f - (cy * invw * 0.5f + 0.5f)) * sizeF;
          tr.z[k] = cz * invw * 0.5f + 0.5f;
        }
        if (!ok) continue;
        tr.minX = std::min({tr.x[0], tr.x[1], tr.x[2]});
        tr.maxX = std::max({tr.x[0], tr.x[1], tr.x[2]});
        tr.minY = std::min({tr.y[0], tr.y[1], tr.y[2]});
        tr.maxY = std::max({tr.y[0], tr.y[1], tr.y[2]});
        if (tr.maxX < 0.0f || tr.minX > sizeF || tr.maxY < 0.0f || tr.minY > sizeF) continue;
        out.push_back(tr);
      }
    }
  };
  const int n = static_cast<int>(scene.items.size());
  const int workers = std::min(threadCount_, std::max(1, n / 32));
  if (workers <= 1) {
    shadowTris_.reserve(320000);
    collect(0, n, shadowTris_);
  } else {
    std::vector<std::vector<ShadowTri>> locals(static_cast<size_t>(workers));
    std::vector<std::thread> threads;
    threads.reserve(static_cast<size_t>(workers));
    for (int w = 0; w < workers; ++w) {
      threads.emplace_back([&, w]() {
        int begin = n * w / workers;
        int end = n * (w + 1) / workers;
        locals[static_cast<size_t>(w)].reserve(static_cast<size_t>(end - begin) * 220);
        collect(begin, end, locals[static_cast<size_t>(w)]);
      });
    }
    for (std::thread &t : threads) t.join();
    size_t total = 0;
    for (const auto &v : locals) total += v.size();
    shadowTris_.reserve(total);
    for (auto &v : locals) shadowTris_.insert(shadowTris_.end(), v.begin(), v.end());
  }
  // Rasterize shadow-map rows in parallel. Bands own disjoint rows, so no atomics are needed.
  parallelBands(shadowSize_, [&](int rowBegin, int rowEnd) {
    for (const ShadowTri &tr : shadowTris_) rasterizeShadow(tr, rowBegin, rowEnd);
  });
}

float Renderer::spotsMask(const Vec3 &dirIn, float freq, float radius, float seed) {
  Vec3 dir = normalize(dirIn);
  float lon = std::atan2(dir.z, dir.x) / TAU + 0.5f;
  float lat = std::asin(clampf(dir.y, -1.0f, 1.0f)) / PI + 0.5f;
  float nx = std::max(4.0f, std::floor(freq * 2.0f + 0.5f));
  float ny = std::max(2.0f, std::floor(freq + 0.5f));
  float u = lon * nx;
  float v = lat * ny;
  int cx = static_cast<int>(std::floor(u));
  int cy = static_cast<int>(std::floor(v));
  float best = 0.0f;
  for (int dy = -1; dy <= 1; ++dy) {
    for (int dx = -1; dx <= 1; ++dx) {
      int cxi = cx + dx;
      int cyi = cy + dy;
      float wx = wrapIndex(static_cast<float>(cxi), nx);
      float jx = hash21(wx * 1.7f + seed, static_cast<float>(cyi) * 2.3f + seed * 0.37f);
      float jy = hash21(wx * 2.9f + seed * 0.71f + 5.0f, static_cast<float>(cyi) * 1.1f + seed);
      float jr = hash21(wx * 3.7f + seed + 13.0f, static_cast<float>(cyi) * 4.1f + seed + 7.0f);
      float cu = static_cast<float>(cxi) + 0.5f + (jx - 0.5f) * 0.46f;
      float cv = static_cast<float>(cyi) + 0.5f + (jy - 0.5f) * 0.46f;
      float r = radius * (0.78f + 0.42f * jr);
      float ddx = u - cu;
      float ddy = v - cv;
      float d = std::sqrt(ddx * ddx + ddy * ddy);
      if (d < r) best = std::max(best, smoothstep(r, r * 0.70f, d));
    }
  }
  return best;
}

Vec3 Renderer::materialAlbedo(const Material &m, const Vec3 &wp, const Vec3 &lp) {
  if (m.albedo != nullptr) return m.albedo(m, wp, lp);
  switch (m.pattern) {
  case Pattern::Solid:
    return m.color;

  case Pattern::FurSpots: {
    Vec3 p = normalize(lp);
    Vec3 base = m.color;
    if (m.bellyCut > -8.0f) {
      float b = smoothstep(m.bellyCut, m.bellyCut - 0.22f, p.y);
      base = lerp(base, m.color2, b * 0.95f);
    }
    float mask = spotsMask(p, m.spotFreq, m.spotRadius, m.seed);
    if (m.spotCutoff > -8.0f) mask *= smoothstep(m.spotCutoff, m.spotCutoff + 0.14f, p.y);
    return lerp(base, m.color2, mask);
  }

  case Pattern::Foliage: {
    Vec3 q = lp * m.noiseScale + Vec3{m.seed * 1.37f, m.seed * 0.71f, m.seed * 2.11f};
    float n = fbm3(q.x, q.y, q.z, 2);
    float fine = valueNoise3(lp.x * 7.3f + m.seed, lp.y * 7.1f, lp.z * 7.7f);
    Vec3 c = lerp(m.color, m.color2, smoothstep(0.32f, 0.70f, n));
    float fleck = smoothstep(0.72f, 0.86f, fine) * 0.22f;
    return c * (0.93f + 0.14f * n) + m.color2 * fleck;
  }

  case Pattern::Ground: {
    float n = fbm2(wp.x * 0.23f + m.seed, wp.z * 0.23f + 1.7f + m.seed * 0.31f, 3);
    float fine = valueNoise2(wp.x * 1.9f + 9.1f, wp.z * 1.9f + 3.3f);
    float patch = smoothstep(0.52f, 0.72f, valueNoise2(wp.x * 0.09f + 4.0f, wp.z * 0.09f + 8.0f));
    Vec3 c = lerp(m.color, m.color2, smoothstep(0.36f, 0.68f, n));
    float blade = valueNoise2(wp.x * 8.0f + wp.z * 1.3f, wp.z * 3.0f);
    c = c * (0.86f + 0.26f * fine + 0.08f * blade);
    c = lerp(c, m.color2 * 1.15f + Vec3{0.03f, 0.015f, 0.0f}, patch * 0.22f);
    return c;
  }

  case Pattern::Plaster: {
    float n = fbm2(wp.x * 1.1f + wp.z * 0.9f, wp.y * 1.5f + wp.z * 2.0f, 3);
    float streak = fbm2(wp.x * 5.0f + wp.y * 0.4f, wp.z * 3.0f, 2);
    Vec3 c = lerp(m.color, m.color2, 0.18f * smoothstep(0.4f, 0.75f, n) + 0.1f * streak);
    c = c * (0.96f + 0.08f * n);
    return c;
  }

  case Pattern::Wood: {
    float grain = std::sin(wp.y * 19.0f + 2.5f * fbm2(wp.x * 1.7f + m.seed, wp.z * 1.7f, 2));
    float knots = fbm2(wp.x * 4.0f + m.seed, wp.z * 4.0f + wp.y * 2.0f, 2);
    Vec3 c = lerp(m.color, m.color2, 0.28f + 0.18f * grain + 0.2f * (knots - 0.5f));
    return c;
  }

  case Pattern::Brick: {
    float bh = 0.22f;
    float bw = 0.46f;
    float ry = wp.y / bh;
    float row = std::floor(ry);
    float rf = ry - row;
    float rx = wp.x / bw + std::fmod(row, 2.0f) * 0.5f;
    float col = std::floor(rx);
    float cf = rx - col;
    float mortar = std::max(smoothstep(0.055f, 0.02f, rf), smoothstep(0.045f, 0.015f, std::min(cf, 1.0f - cf)));
    float tone = hash21(col * 1.3f + m.seed, row * 2.1f + 3.0f);
    Vec3 c = lerp(m.color, m.color2, 0.3f + 0.3f * tone);
    c = lerp(c, m.color2, mortar * 0.85f);
    return c;
  }

  case Pattern::Stripes: {
    float s = std::sin((wp.x + wp.y * 0.25f + wp.z * 0.35f) * m.stripes + m.seed);
    float k = smoothstep(-0.18f, 0.18f, s);
    return lerp(m.color, m.color2, k);
  }

  case Pattern::Pane: {
    float g = 0.5f + 0.5f * std::sin(lp.x * 3.4f + lp.y * 2.0f + m.seed);
    return lerp(m.color, m.color2, g);
  }

  case Pattern::Custom:
    return m.color;
  }
  return m.color;
}

float Renderer::shadowFactor(const Vec3 &worldPos, const Vec3 &normal, float ndl) const {
  Vec3 p = worldPos + normal * 0.035f;
  const Mat4 &vp = lightViewProj_;
  float cx = vp.m[0][0] * p.x + vp.m[0][1] * p.y + vp.m[0][2] * p.z + vp.m[0][3];
  float cy = vp.m[1][0] * p.x + vp.m[1][1] * p.y + vp.m[1][2] * p.z + vp.m[1][3];
  float cz = vp.m[2][0] * p.x + vp.m[2][1] * p.y + vp.m[2][2] * p.z + vp.m[2][3];
  float cw = vp.m[3][0] * p.x + vp.m[3][1] * p.y + vp.m[3][2] * p.z + vp.m[3][3];
  if (cw <= 0.0f) return 1.0f;
  float invw = 1.0f / cw;
  float u = (cx * invw) * 0.5f + 0.5f;
  // Shadow-map rows run top-down, so the lookup V must be flipped.
  float v = 1.0f - ((cy * invw) * 0.5f + 0.5f);
  float d = (cz * invw) * 0.5f + 0.5f;
  if (u < 0.0f || u > 1.0f || v < 0.0f || v > 1.0f || d < 0.0f || d > 1.0f) return 1.0f;
  float bias = 0.0012f + 0.0032f * (1.0f - clampf(ndl, 0.0f, 1.0f));
  static constexpr float off[5][2] = {{0.0f, 0.0f}, {1.3f, 0.45f}, {-0.9f, 1.25f}, {0.25f, -1.15f}, {-1.45f, -0.35f}};
  float invSize = 1.0f / static_cast<float>(shadowSize_);
  float sum = 0.0f;
  for (int i = 0; i < 5; ++i) {
    float su = u + off[i][0] * invSize;
    float sv = v + off[i][1] * invSize;
    if (su < 0.0f || su >= 1.0f || sv < 0.0f || sv >= 1.0f) {
      sum += 1.0f;
      continue;
    }
    int sx = static_cast<int>(su * shadowSize_);
    int sy = static_cast<int>(sv * shadowSize_);
    float sd = shadowDepth_[static_cast<size_t>(sy) * shadowSize_ + sx];
    sum += (d - bias <= sd) ? 1.0f : 0.0f;
  }
  return sum * 0.2f;
}

Vec3 Renderer::shade(const DrawItem &item, const Vec3 &worldPos, const Vec3 &normalIn, const Vec3 &localPos,
                     const Vec3 &viewDir) const {
  const Material &m = item.mat;
  Vec3 n = normalize(normalIn);
  if (m.doubleSided && dot(n, viewDir) < 0.0f) n = -n;
  const Environment &env = *env_;
  Vec3 albedo = materialAlbedo(m, worldPos, localPos);

  float ndlRaw = dot(n, env.sunDir);
  float wrap = (m.pattern == Pattern::FurSpots) ? env.furWrap : 0.0f;
  float ndl = clampf((ndlRaw + wrap) / (1.0f + wrap), 0.0f, 1.0f);
  float sh = (m.alpha < 0.999f || !shadowsEnabled_) ? 1.0f : shadowFactor(worldPos, n, std::max(ndlRaw, 0.0f));
  Vec3 light = env.sunColor * (env.sunIntensity * ndl * sh);

  float hemi = 0.5f + 0.5f * n.y;
  light += lerp(env.groundAmbient, env.skyAmbient, hemi) * env.ambientStrength;
  float fill = std::max(dot(n, env.fillDir), 0.0f);
  light += env.fillColor * (fill * env.fillStrength);

  if (pointLights_ != nullptr) {
    for (const PointLight &pl : *pointLights_) {
      Vec3 d = pl.pos - worldPos;
      float dist = length(d);
      if (dist > pl.radius || dist < 1e-4f) continue;
      float att = 1.0f - dist / pl.radius;
      att = att * att;
      float diff = std::max(dot(n, d / dist), 0.0f) * 0.85f + 0.15f;
      light += pl.color * (pl.intensity * att * diff);
    }
  }

  Vec3 col = albedo * light;

  Vec3 H = normalize(env.sunDir + viewDir);
  float spec = std::pow(std::max(dot(n, H), 0.0f), m.shininess) * m.spec;
  float specMul = (m.alpha < 0.999f) ? 0.75f : env.sunIntensity;
  col += env.sunColor * (spec * sh * specMul);

  if (m.emission > 0.0f) {
    if (m.pattern == Pattern::Pane) col = albedo * (light * 0.30f + Vec3{m.emission, m.emission, m.emission});
    else col += albedo * m.emission;
  }

  // Subtle cool sky rim on fur to lift silhouettes.
  if (m.pattern == Pattern::FurSpots) {
    float rim = std::pow(1.0f - std::max(dot(n, viewDir), 0.0f), 3.0f);
    col += env.furRimColor * (rim * env.furRimStrength);
  }

  float dist = length(worldPos - cam_.pos);
  float fog = 1.0f - std::exp(-std::max(0.0f, dist - env.fogStart) * env.fogDensity);
  fog = clampf(fog, 0.0f, env.fogMax);
  col = lerp(col, env.fogColor, fog);
  return col;
}

Vec3 Renderer::skyColor(const Vec3 &dir, float time) const {
  const Environment &env = *env_;
  float h = dir.y;
  Vec3 col = lerp(env.skyHorizon, env.skyMid, smoothstep(0.0f, env.skyHorizonToMid, h));
  col = lerp(col, env.skyZenith, smoothstep(env.skyMidStart, env.skyMidEnd, h));
  if (h < 0.0f) col = env.skyHorizon;

  float sd = std::max(dot(dir, env.sunDiscDir), 0.0f);
  float disc = std::pow(sd, env.sunDiscSharpness) * env.sunDiscIntensity;
  float halo = std::pow(sd, env.sunHaloSharpness) * env.sunHaloIntensity +
               std::pow(sd, env.sunHaloWideSharpness) * env.sunHaloWideIntensity;
  col += env.sunDiscColor * (disc + halo);

  if (env.clouds && h > 0.01f) {
    float px = dir.x / (h + 0.22f);
    float pz = dir.z / (h + 0.22f);
    float n1 = fbm2(px * 0.85f + pz * 0.22f + 3.1f + time * env.cloudDrift,
                    pz * 2.25f + 1.7f - time * env.cloudDriftY, 3);
    float n2 = valueNoise2(px * 2.5f - 7.3f, pz * 5.6f + 2.2f);
    float n = n1 * 0.80f + n2 * 0.20f;
    float mask = smoothstep(env.cloudCoverage, env.cloudCoverage + env.cloudSoftness, n) *
                 smoothstep(env.cloudLowFadeStart, env.cloudLowFadeEnd, h) *
                 (1.0f - smoothstep(env.cloudHighFadeStart, env.cloudHighFadeEnd, h));
    float lit = smoothstep(0.46f, 0.82f, n1);
    Vec3 cloudCol = lerp(env.cloudShadowColor, env.cloudLitColor, lit);
    cloudCol += env.cloudSunColor * (std::pow(sd, env.cloudSunGlowSharpness) * env.cloudSunGlow);
    col = lerp(col, cloudCol, mask * env.cloudOpacity);
  }
  return col;
}

void Renderer::downsampleHdr() {
  if (ss_ == 1) {
    hdrFinal_ = hdr_;
    return;
  }
  float inv = 1.0f / static_cast<float>(ss_ * ss_);
  for (int y = 0; y < outH_; ++y) {
    for (int x = 0; x < outW_; ++x) {
      Vec3 sum{0.0f};
      for (int sy = 0; sy < ss_; ++sy) {
        size_t rowBase = static_cast<size_t>(y * ss_ + sy) * renW_;
        for (int sx = 0; sx < ss_; ++sx) {
          sum += hdr_[rowBase + static_cast<size_t>(x * ss_ + sx)];
        }
      }
      hdrFinal_[static_cast<size_t>(y) * outW_ + x] = sum * inv;
    }
  }
}

void Renderer::applyGlows(const SceneFrame &scene) {
  for (const Glow &g : scene.glows) {
    const Mat4 &vp = viewProj_;
    float cx = vp.m[0][0] * g.world.x + vp.m[0][1] * g.world.y + vp.m[0][2] * g.world.z + vp.m[0][3];
    float cy = vp.m[1][0] * g.world.x + vp.m[1][1] * g.world.y + vp.m[1][2] * g.world.z + vp.m[1][3];
    float cw = vp.m[3][0] * g.world.x + vp.m[3][1] * g.world.y + vp.m[3][2] * g.world.z + vp.m[3][3];
    if (cw <= 0.2f) continue;
    float ndcx = cx / cw, ndcy = cy / cw;
    float sx = (ndcx * 0.5f + 0.5f) * static_cast<float>(outW_);
    float sy = (1.0f - (ndcy * 0.5f + 0.5f)) * static_cast<float>(outH_);
    float radiusPx = g.worldRadius * (static_cast<float>(outH_) * 0.5f / tanHalfFov_) / cw;
    radiusPx = clampf(radiusPx, 1.0f, 220.0f);
    int x0 = std::max(0, static_cast<int>(std::floor(sx - radiusPx * 2.2f)));
    int x1 = std::min(outW_ - 1, static_cast<int>(std::ceil(sx + radiusPx * 2.2f)));
    int y0 = std::max(0, static_cast<int>(std::floor(sy - radiusPx * 2.2f)));
    int y1 = std::min(outH_ - 1, static_cast<int>(std::ceil(sy + radiusPx * 2.2f)));
    float invR = 1.0f / radiusPx;
    for (int y = y0; y <= y1; ++y) {
      float dy = (static_cast<float>(y) + 0.5f - sy) * invR;
      size_t base = static_cast<size_t>(y) * outW_;
      for (int x = x0; x <= x1; ++x) {
        float dx = (static_cast<float>(x) + 0.5f - sx) * invR;
        float d2 = dx * dx + dy * dy;
        if (d2 > 4.0f) continue;
        float f = std::exp(-d2 * 3.0f);
        hdrFinal_[base + static_cast<size_t>(x)] += g.color * (g.intensity * f);
      }
    }
  }
}

void Renderer::bloomPass() {
  const int bw = bloomW_, bh = bloomH_;
  const PostConfig &post = *post_;
  const float threshold = post.bloomThreshold;
  // Bright-pass + downsample by four.
  for (int y = 0; y < bh; ++y) {
    for (int x = 0; x < bw; ++x) {
      Vec3 sum{0.0f};
      int count = 0;
      for (int dy = 0; dy < 4; ++dy) {
        int py = y * 4 + dy;
        if (py >= outH_) continue;
        for (int dx = 0; dx < 4; ++dx) {
          int px = x * 4 + dx;
          if (px >= outW_) continue;
          sum += hdrFinal_[static_cast<size_t>(py) * outW_ + px];
          ++count;
        }
      }
      sum = count > 0 ? sum / static_cast<float>(count) : Vec3{0.0f};
      float l = luma(sum);
      float w = std::max(0.0f, l - threshold) / std::max(l, 1e-4f);
      Vec3 bright = sum * w;
      // Clamp very bright fireflies.
      bright.x = std::min(bright.x, 6.0f);
      bright.y = std::min(bright.y, 6.0f);
      bright.z = std::min(bright.z, 6.0f);
      bloomA_[static_cast<size_t>(y) * bw + x] = bright;
    }
  }
  static constexpr float k[7] = {0.0285f, 0.1036f, 0.2227f, 0.2904f, 0.2227f, 0.1036f, 0.0285f};
  auto blurH = [&](const std::vector<Vec3> &src, std::vector<Vec3> &dst) {
    for (int y = 0; y < bh; ++y) {
      size_t base = static_cast<size_t>(y) * bw;
      for (int x = 0; x < bw; ++x) {
        Vec3 s{0.0f};
        for (int t = -3; t <= 3; ++t) {
          int xx = std::clamp(x + t, 0, bw - 1);
          s += src[base + static_cast<size_t>(xx)] * k[t + 3];
        }
        dst[base + static_cast<size_t>(x)] = s;
      }
    }
  };
  auto blurV = [&](const std::vector<Vec3> &src, std::vector<Vec3> &dst) {
    for (int y = 0; y < bh; ++y) {
      for (int x = 0; x < bw; ++x) {
        Vec3 s{0.0f};
        for (int t = -3; t <= 3; ++t) {
          int yy = std::clamp(y + t, 0, bh - 1);
          s += src[static_cast<size_t>(yy) * bw + static_cast<size_t>(x)] * k[t + 3];
        }
        dst[static_cast<size_t>(y) * bw + static_cast<size_t>(x)] = s;
      }
    }
  };
  for (int pass = 0; pass < 3; ++pass) {
    blurH(bloomA_, bloomB_);
    blurV(bloomB_, bloomA_);
  }
  // Bilinear upsample and add.
  const float strength = post.bloomStrength;
  for (int y = 0; y < outH_; ++y) {
    float fy = (static_cast<float>(y) + 0.5f) / 4.0f - 0.5f;
    int y0 = static_cast<int>(std::floor(fy));
    float ty = fy - y0;
    int ya = std::clamp(y0, 0, bh - 1);
    int yb = std::clamp(y0 + 1, 0, bh - 1);
    for (int x = 0; x < outW_; ++x) {
      float fx = (static_cast<float>(x) + 0.5f) / 4.0f - 0.5f;
      int x0 = static_cast<int>(std::floor(fx));
      float tx = fx - x0;
      int xa = std::clamp(x0, 0, bw - 1);
      int xb = std::clamp(x0 + 1, 0, bw - 1);
      Vec3 c00 = bloomA_[static_cast<size_t>(ya) * bw + xa];
      Vec3 c10 = bloomA_[static_cast<size_t>(ya) * bw + xb];
      Vec3 c01 = bloomA_[static_cast<size_t>(yb) * bw + xa];
      Vec3 c11 = bloomA_[static_cast<size_t>(yb) * bw + xb];
      Vec3 b = lerp(lerp(c00, c10, tx), lerp(c01, c11, tx), ty);
      hdrFinal_[static_cast<size_t>(y) * outW_ + x] += b * strength;
    }
  }
}

void Renderer::tonemapToRgb() {
  const PostConfig &post = *post_;
  const float exposure = post.exposure;
  const float invGamma = 1.0f / 2.2f;
  float cx = static_cast<float>(outW_) * 0.5f;
  float cy = static_cast<float>(outH_) * 0.46f;
  float invMaxR = 1.0f / std::sqrt(cx * cx + cy * cy);
  parallelBands(outH_, [&](int yBegin, int yEnd) {
  for (int y = yBegin; y < yEnd; ++y) {
    float ny = (static_cast<float>(y) - cy) * invMaxR;
    for (int x = 0; x < outW_; ++x) {
      Vec3 hdr = hdrFinal_[static_cast<size_t>(y) * outW_ + x] * exposure;
      Vec3 c = acesTonemap(hdr);
      c.x = std::pow(c.x, invGamma);
      c.y = std::pow(c.y, invGamma);
      c.z = std::pow(c.z, invGamma);
      // Gentle S-curve for contrast before grading.
      c.x = c.x + post.contrast * (c.x - 0.5f) * (1.0f - std::fabs(2.0f * c.x - 1.0f) * 0.35f);
      c.y = c.y + post.contrast * (c.y - 0.5f) * (1.0f - std::fabs(2.0f * c.y - 1.0f) * 0.35f);
      c.z = c.z + post.contrast * (c.z - 0.5f) * (1.0f - std::fabs(2.0f * c.z - 1.0f) * 0.35f);
      c.x = clampf(c.x, 0.0f, 1.0f);
      c.y = clampf(c.y, 0.0f, 1.0f);
      c.z = clampf(c.z, 0.0f, 1.0f);
      float l = luma(c);
      // Saturation lift.
      c = lerp(Vec3{l}, c, post.saturation);
      // Gentle split-tone: cool shadows, warm highlights.
      float shadowW = 1.0f - smoothstep(0.0f, post.shadowCoolRange, l);
      float highW = smoothstep(post.highlightStart, post.highlightEnd, l);
      c.x += post.shadowCool.x * shadowW;
      c.y += post.shadowCool.y * shadowW;
      c.z += post.shadowCool.z * shadowW;
      c.x *= 1.0f + post.highlightWarm.x * highW;
      c.y *= 1.0f + post.highlightWarm.y * highW;
      c.z *= 1.0f + post.highlightWarm.z * highW;
      // Vignette.
      float nx = (static_cast<float>(x) - cx) * invMaxR;
      float r = std::sqrt(nx * nx + ny * ny);
      float vig = 1.0f - post.vignette * smoothstep(0.48f, 1.02f, r);
      c = c * vig;
      // Film grain, deterministic per pixel.
      float grain =
          (hash21(static_cast<float>(x) * 0.731f + 3.0f, static_cast<float>(y) * 1.137f + 9.0f) - 0.5f) * (post.grain / 255.0f);
      c.x += grain;
      c.y += grain;
      c.z += grain;
      size_t o = (static_cast<size_t>(y) * outW_ + x) * 3;
      outRgb_[o + 0] = static_cast<uint8_t>(clampf(c.x, 0.0f, 1.0f) * 255.0f + 0.5f);
      outRgb_[o + 1] = static_cast<uint8_t>(clampf(c.y, 0.0f, 1.0f) * 255.0f + 0.5f);
      outRgb_[o + 2] = static_cast<uint8_t>(clampf(c.z, 0.0f, 1.0f) * 255.0f + 0.5f);
    }
  }
  });
}

Image Renderer::render(const SceneFrame &scene, float time) {
  time_ = time;
  env_ = &scene.environment;
  post_ = &scene.post;
  pointLights_ = &scene.pointLights;
  setupCamera(scene.camera);
  if (shadowsEnabled_) buildShadowMap(scene);
  buildRasterLists(scene);
  std::fill(depth_.begin(), depth_.end(), 1.0e9f);
  buildSky();
  parallelBands(renH_, [&](int y0, int y1) { renderOpaqueRows(y0, y1); });
  if (!trisTrans_.empty()) {
    parallelBands(renH_, [&](int y0, int y1) { renderTransparentRows(y0, y1); });
  }
  downsampleHdr();
  applyGlows(scene);
  if (bloomEnabled_) bloomPass();
  tonemapToRgb();
  Image img;
  img.w = outW_;
  img.h = outH_;
  img.rgb = outRgb_;
  return img;
}

} // namespace milkman3d

#pragma once

#include "math.hpp"

#include <cstdint>
#include <vector>

namespace milkman3d {

// ---------------------------------------------------------------------------
// Materials
// ---------------------------------------------------------------------------

// Custom albedo shaders receive the material, the world-space position and the
// interpolated local mesh coordinate. Use them for story-specific surfaces.
struct Material;
using AlbedoFn = Vec3 (*)(const Material &material, const Vec3 &worldPos, const Vec3 &localPos);

enum class Pattern {
  Solid,
  FurSpots,
  Foliage,
  Ground,
  Plaster,
  Wood,
  Brick,
  Stripes,
  Pane,
  Custom
};

struct Material {
  Vec3 color{1.0f, 1.0f, 1.0f};  // base / first colour
  Vec3 color2{0.5f, 0.5f, 0.5f}; // detail / second colour
  Pattern pattern = Pattern::Solid;
  AlbedoFn albedo = nullptr; // overrides pattern when non-null
  float spec = 0.16f;
  float shininess = 24.0f;
  float alpha = 1.0f;
  float rimAlpha = 0.0f;
  float emission = 0.0f;
  float spotFreq = 2.4f;
  float spotRadius = 0.34f;
  float spotCutoff = -9.0f; // spots only where normalize(local).y > cutoff
  float bellyCut = -9.0f;   // blend to color2 where normalize(local).y < cutoff
  float seed = 0.0f;
  float noiseScale = 2.0f;
  float stripes = 8.0f;
  bool doubleSided = false;
  bool castShadow = true;
};

inline Vec3 srgb(uint32_t hex) {
  auto channel = [](uint32_t v) {
    float c = static_cast<float>(v) / 255.0f;
    return std::pow(c, 2.2f);
  };
  return {channel((hex >> 16) & 0xFFu), channel((hex >> 8) & 0xFFu), channel(hex & 0xFFu)};
}

inline Material solid(uint32_t hex, float spec = 0.16f, float shininess = 24.0f) {
  Material m;
  m.color = srgb(hex);
  m.spec = spec;
  m.shininess = shininess;
  return m;
}

inline Material colored(Vec3 c, float spec = 0.16f, float shininess = 24.0f) {
  Material m;
  m.color = c;
  m.spec = spec;
  m.shininess = shininess;
  return m;
}

// ---------------------------------------------------------------------------
// Meshes
// ---------------------------------------------------------------------------

struct Vertex {
  Vec3 pos;
  Vec3 normal;
  Vec3 local;
};

struct Mesh {
  std::vector<Vertex> vertices;
  std::vector<uint32_t> indices;
};

using MeshId = int;

namespace meshgen {

inline void addTri(Mesh &m, uint32_t a, uint32_t b, uint32_t c) {
  m.indices.push_back(a);
  m.indices.push_back(b);
  m.indices.push_back(c);
}

inline Mesh sphere(int stacks = 22, int slices = 32) {
  Mesh m;
  for (int i = 0; i <= stacks; ++i) {
    float lat = -PI * 0.5f + PI * static_cast<float>(i) / static_cast<float>(stacks);
    float cl = std::cos(lat), sl = std::sin(lat);
    for (int j = 0; j <= slices; ++j) {
      float lon = TAU * static_cast<float>(j) / static_cast<float>(slices);
      Vec3 p{cl * std::sin(lon), sl, cl * std::cos(lon)};
      m.vertices.push_back({p, p, p});
    }
  }
  int stride = slices + 1;
  for (int i = 0; i < stacks; ++i) {
    for (int j = 0; j < slices; ++j) {
      uint32_t a = static_cast<uint32_t>(i * stride + j);
      uint32_t b = a + 1;
      uint32_t c = a + static_cast<uint32_t>(stride);
      uint32_t d = c + 1;
      addTri(m, a, c, b);
      addTri(m, b, c, d);
    }
  }
  return m;
}

// Unit capsule: radius 1, cylinder from y=-1 to y=1, rounded caps to y=+-2.
inline Mesh capsule(int sides = 22, int capRings = 5) {
  Mesh m;
  struct Ring {
    float y;
    float r;
    float nr;
    float ny;
  };
  std::vector<Ring> rings;
  for (int i = 0; i <= capRings; ++i) {
    float phi = -PI * 0.5f + (PI * 0.5f) * static_cast<float>(i) / static_cast<float>(capRings);
    rings.push_back({-1.0f + std::sin(phi), std::cos(phi), std::cos(phi), std::sin(phi)});
  }
  rings.push_back({1.0f, 1.0f, 1.0f, 0.0f});
  for (int i = 0; i <= capRings; ++i) {
    float phi = (PI * 0.5f) * static_cast<float>(i) / static_cast<float>(capRings);
    rings.push_back({1.0f + std::sin(phi), std::cos(phi), std::cos(phi), std::sin(phi)});
  }
  for (const Ring &ring : rings) {
    for (int j = 0; j <= sides; ++j) {
      float lon = TAU * static_cast<float>(j) / static_cast<float>(sides);
      Vec3 n{ring.nr * std::sin(lon), ring.ny, ring.nr * std::cos(lon)};
      Vec3 p{ring.r * std::sin(lon), ring.y, ring.r * std::cos(lon)};
      m.vertices.push_back({p, normalize(n), p});
    }
  }
  int stride = sides + 1;
  int nrings = static_cast<int>(rings.size());
  for (int i = 0; i + 1 < nrings; ++i) {
    for (int j = 0; j < sides; ++j) {
      uint32_t a = static_cast<uint32_t>(i * stride + j);
      uint32_t b = a + 1;
      uint32_t c = a + static_cast<uint32_t>(stride);
      uint32_t d = c + 1;
      addTri(m, a, c, b);
      addTri(m, b, c, d);
    }
  }
  return m;
}

// Cylinder / cone frustum along Y. Local coordinates: x=sin, y=vertical fraction, z=cos.
inline Mesh cylinder(int sides, float y0, float y1, float r0, float r1, bool caps = true) {
  Mesh m;
  float h = y1 - y0;
  float slope = (r1 - r0) / (h != 0.0f ? h : 1.0f);
  for (int j = 0; j <= sides; ++j) {
    float lon = TAU * static_cast<float>(j) / static_cast<float>(sides);
    Vec3 radial{std::sin(lon), 0.0f, std::cos(lon)};
    Vec3 n = normalize(Vec3{radial.x, -slope, radial.z});
    Vec3 local{radial.x, 0.0f, radial.z};
    m.vertices.push_back({radial * r0 + Vec3{0.0f, y0, 0.0f}, n, local});
    m.vertices.push_back({radial * r1 + Vec3{0.0f, y1, 0.0f}, n, Vec3{radial.x, 1.0f, radial.z}});
  }
  for (int j = 0; j < sides; ++j) {
    uint32_t a = static_cast<uint32_t>(j * 2);
    uint32_t b = a + 1;
    uint32_t c = a + 2;
    uint32_t d = a + 3;
    addTri(m, a, c, b);
    addTri(m, b, c, d);
  }
  if (caps) {
    auto cap = [&](float y, float r, float sign) {
      if (r <= 1e-6f) return;
      uint32_t center = static_cast<uint32_t>(m.vertices.size());
      m.vertices.push_back({Vec3{0.0f, y, 0.0f}, Vec3{0.0f, sign, 0.0f}, Vec3{0.0f, sign > 0 ? 1.0f : 0.0f, 0.0f}});
      for (int j = 0; j <= sides; ++j) {
        float lon = TAU * static_cast<float>(j) / static_cast<float>(sides);
        Vec3 radial{std::sin(lon), 0.0f, std::cos(lon)};
        m.vertices.push_back({radial * r + Vec3{0.0f, y, 0.0f}, Vec3{0.0f, sign, 0.0f}, Vec3{radial.x, sign > 0 ? 1.0f : 0.0f, radial.z}});
      }
      for (int j = 0; j < sides; ++j) {
        uint32_t a = center + 1 + static_cast<uint32_t>(j);
        uint32_t b = a + 1;
        if (sign > 0) addTri(m, center, b, a);
        else addTri(m, center, a, b);
      }
    };
    cap(y0, r0, -1.0f);
    cap(y1, r1, 1.0f);
  }
  return m;
}

// Lathe of a profile (radius, y) ordered from bottom to top. Local: x=sin, y=height fraction, z=cos.
inline Mesh lathe(const std::vector<Vec2> &profile, int sides = 32) {
  Mesh m;
  int n = static_cast<int>(profile.size());
  float ymin = profile.front().y, ymax = profile.back().y;
  float yr = ymax - ymin > 1e-6f ? ymax - ymin : 1.0f;
  for (int i = 0; i < n; ++i) {
    Vec2 prev = profile[std::max(0, i - 1)];
    Vec2 next = profile[std::min(n - 1, i + 1)];
    Vec2 tangent = next - prev;
    Vec2 nrm = normalize(Vec2{tangent.y, -tangent.x});
    if (nrm.x == 0.0f && nrm.y == 0.0f) nrm = {1.0f, 0.0f};
    Vec2 p = profile[i];
    for (int j = 0; j <= sides; ++j) {
      float lon = TAU * static_cast<float>(j) / static_cast<float>(sides);
      float sx = std::sin(lon), cz = std::cos(lon);
      Vec3 normal = normalize(Vec3{nrm.x * sx, nrm.y, nrm.x * cz});
      Vec3 pos{p.x * sx, p.y, p.x * cz};
      Vec3 local{sx, (p.y - ymin) / yr, cz};
      m.vertices.push_back({pos, normal, local});
    }
  }
  int stride = sides + 1;
  for (int i = 0; i + 1 < n; ++i) {
    for (int j = 0; j < sides; ++j) {
      uint32_t a = static_cast<uint32_t>(i * stride + j);
      uint32_t b = a + 1;
      uint32_t c = a + static_cast<uint32_t>(stride);
      uint32_t d = c + 1;
      addTri(m, a, c, b);
      addTri(m, b, c, d);
    }
  }
  return m;
}

// Box centred at origin with per-face normals. Local runs [-0.5, 0.5] on each face.
inline Mesh box(float sx = 1.0f, float sy = 1.0f, float sz = 1.0f) {
  Mesh m;
  Vec3 h{sx * 0.5f, sy * 0.5f, sz * 0.5f};
  auto face = [&](Vec3 n, Vec3 u, Vec3 v, Vec3 uu, Vec3 vv) {
    uint32_t base = static_cast<uint32_t>(m.vertices.size());
    Vec3 p[4] = {n - uu - vv, n + uu - vv, n + uu + vv, n - uu + vv};
    for (int i = 0; i < 4; ++i) {
      Vec3 unit{(i == 1 || i == 2) ? 0.5f : -0.5f, (i >= 2) ? 0.5f : -0.5f, 0.0f};
      m.vertices.push_back({p[i], normalize(n), unit});
    }
    addTri(m, base, base + 1, base + 2);
    addTri(m, base, base + 2, base + 3);
    (void)u;
    (void)v;
  };
  face(Vec3{0, 0, 1} * h.z, Vec3{1, 0, 0}, Vec3{0, 1, 0}, Vec3{h.x, 0, 0}, Vec3{0, h.y, 0});
  face(Vec3{0, 0, -1} * h.z, Vec3{-1, 0, 0}, Vec3{0, 1, 0}, Vec3{h.x, 0, 0}, Vec3{0, h.y, 0});
  face(Vec3{1, 0, 0} * h.x, Vec3{0, 0, -1}, Vec3{0, 1, 0}, Vec3{0, 0, h.z}, Vec3{0, h.y, 0});
  face(Vec3{-1, 0, 0} * h.x, Vec3{0, 0, 1}, Vec3{0, 1, 0}, Vec3{0, 0, h.z}, Vec3{0, h.y, 0});
  face(Vec3{0, 1, 0} * h.y, Vec3{1, 0, 0}, Vec3{0, 0, 1}, Vec3{h.x, 0, 0}, Vec3{0, 0, h.z});
  face(Vec3{0, -1, 0} * h.y, Vec3{1, 0, 0}, Vec3{0, 0, -1}, Vec3{h.x, 0, 0}, Vec3{0, 0, h.z});
  return m;
}

// Torus around the Y axis, centred at origin.
inline Mesh torus(float R, float r, int major = 40, int minor = 16) {
  Mesh m;
  for (int i = 0; i <= major; ++i) {
    float th = TAU * static_cast<float>(i) / static_cast<float>(major);
    float st = std::sin(th), ct = std::cos(th);
    for (int j = 0; j <= minor; ++j) {
      float ph = TAU * static_cast<float>(j) / static_cast<float>(minor);
      float sp = std::sin(ph), cp = std::cos(ph);
      Vec3 n{cp * st, sp, cp * ct};
      Vec3 p{(R + r * cp) * st, r * sp, (R + r * cp) * ct};
      m.vertices.push_back({p, n, p});
    }
  }
  int stride = minor + 1;
  for (int i = 0; i < major; ++i) {
    for (int j = 0; j < minor; ++j) {
      uint32_t a = static_cast<uint32_t>(i * stride + j);
      uint32_t b = a + 1;
      uint32_t c = a + static_cast<uint32_t>(stride);
      uint32_t d = c + 1;
      addTri(m, a, c, b);
      addTri(m, b, c, d);
    }
  }
  return m;
}

// Arched slab in the XY plane, extruded along Z and centred on Z.
// local.x = 0..1 across the width, local.y = 0..1 up, local.z = +-0.5.
inline Mesh archPanel(float width, float height, float depth) {
  Mesh m;
  float hw = width * 0.5f;
  float r = hw;
  float straightTop = height - r;
  std::vector<Vec2> boundary;
  boundary.push_back({-hw, 0.0f});
  boundary.push_back({hw, 0.0f});
  boundary.push_back({hw, straightTop});
  const int arcSteps = 22;
  for (int i = 1; i < arcSteps; ++i) {
    float a = PI * static_cast<float>(i) / static_cast<float>(arcSteps);
    boundary.push_back({r * std::cos(a), straightTop + r * std::sin(a)});
  }
  boundary.push_back({-hw, straightTop});
  float hz = depth * 0.5f;
  int n = static_cast<int>(boundary.size());
  auto localOf = [&](Vec2 p, float z) {
    return Vec3{p.x / width + 0.5f, p.y / height, z / depth};
  };
  // Front cap (+Z) and back cap (-Z), as fans around a centre vertex.
  for (int side = 0; side < 2; ++side) {
    float z = side == 0 ? hz : -hz;
    Vec3 nrm{0.0f, 0.0f, side == 0 ? 1.0f : -1.0f};
    uint32_t center = static_cast<uint32_t>(m.vertices.size());
    m.vertices.push_back({Vec3{0.0f, height * 0.45f, z}, nrm, localOf(Vec2{0.0f, height * 0.45f}, z)});
    uint32_t base = static_cast<uint32_t>(m.vertices.size());
    for (int i = 0; i < n; ++i) {
      Vec2 p = boundary[i];
      m.vertices.push_back({Vec3{p.x, p.y, z}, nrm, localOf(p, z)});
    }
    for (int i = 0; i < n; ++i) {
      uint32_t a = base + static_cast<uint32_t>(i);
      uint32_t b = base + static_cast<uint32_t>((i + 1) % n);
      if (side == 0) addTri(m, center, a, b);
      else addTri(m, center, b, a);
    }
  }
  // Rim.
  for (int i = 0; i < n; ++i) {
    Vec2 a = boundary[i];
    Vec2 b = boundary[(i + 1) % n];
    Vec2 e = b - a;
    Vec2 en = normalize(Vec2{e.y, -e.x});
    Vec3 nrm{en.x, en.y, 0.0f};
    uint32_t base = static_cast<uint32_t>(m.vertices.size());
    m.vertices.push_back({Vec3{a.x, a.y, hz}, nrm, localOf(a, hz)});
    m.vertices.push_back({Vec3{a.x, a.y, -hz}, nrm, localOf(a, -hz)});
    m.vertices.push_back({Vec3{b.x, b.y, hz}, nrm, localOf(b, hz)});
    m.vertices.push_back({Vec3{b.x, b.y, -hz}, nrm, localOf(b, -hz)});
    addTri(m, base, base + 1, base + 2);
    addTri(m, base + 2, base + 1, base + 3);
  }
  return m;
}

// Arched picture-frame ring in the XY plane, extruded along Z. Both boundaries share
// the same base y=0 and arc sampling, so the ring can be stitched cleanly.
inline Mesh archFrame(float wOut, float hOut, float wIn, float hIn, float depth) {
  Mesh m;
  auto boundaryOf = [](float w, float h) {
    std::vector<Vec2> pts;
    float hw = w * 0.5f;
    float r = hw;
    float straightTop = h - r;
    pts.push_back({-hw, 0.0f});
    pts.push_back({hw, 0.0f});
    pts.push_back({hw, straightTop});
    const int arcSteps = 22;
    for (int i = 1; i < arcSteps; ++i) {
      float a = PI * static_cast<float>(i) / static_cast<float>(arcSteps);
      pts.push_back({r * std::cos(a), straightTop + r * std::sin(a)});
    }
    pts.push_back({-hw, straightTop});
    return pts;
  };
  std::vector<Vec2> outer = boundaryOf(wOut, hOut);
  std::vector<Vec2> inner = boundaryOf(wIn, hIn);
  int n = static_cast<int>(outer.size());
  float hz = depth * 0.5f;
  auto localOf = [&](Vec2 p) { return Vec3{p.x / wOut + 0.5f, p.y / hOut, 0.0f}; };
  // Front and back face quads.
  for (int side = 0; side < 2; ++side) {
    float z = side == 0 ? hz : -hz;
    Vec3 nrm{0.0f, 0.0f, side == 0 ? 1.0f : -1.0f};
    for (int i = 0; i < n; ++i) {
      Vec2 o0 = outer[i], o1 = outer[(i + 1) % n];
      Vec2 i0 = inner[i], i1 = inner[(i + 1) % n];
      uint32_t base = static_cast<uint32_t>(m.vertices.size());
      m.vertices.push_back({Vec3{o0.x, o0.y, z}, nrm, localOf(o0)});
      m.vertices.push_back({Vec3{o1.x, o1.y, z}, nrm, localOf(o1)});
      m.vertices.push_back({Vec3{i1.x, i1.y, z}, nrm, localOf(i1)});
      m.vertices.push_back({Vec3{i0.x, i0.y, z}, nrm, localOf(i0)});
      addTri(m, base, base + 1, base + 2);
      addTri(m, base, base + 2, base + 3);
    }
  }
  // Outer and inner rims.
  auto rim = [&](const std::vector<Vec2> &pts, bool pointsInward) {
    for (int i = 0; i < n; ++i) {
      Vec2 a = pts[i], b = pts[(i + 1) % n];
      Vec2 e = b - a;
      Vec2 en = normalize(Vec2{pointsInward ? -e.y : e.y, pointsInward ? e.x : -e.x});
      Vec3 nrm{en.x, en.y, 0.0f};
      uint32_t base = static_cast<uint32_t>(m.vertices.size());
      m.vertices.push_back({Vec3{a.x, a.y, hz}, nrm, localOf(a)});
      m.vertices.push_back({Vec3{a.x, a.y, -hz}, nrm, localOf(a)});
      m.vertices.push_back({Vec3{b.x, b.y, hz}, nrm, localOf(b)});
      m.vertices.push_back({Vec3{b.x, b.y, -hz}, nrm, localOf(b)});
      addTri(m, base, base + 1, base + 2);
      addTri(m, base + 2, base + 1, base + 3);
    }
  };
  rim(outer, false);
  rim(inner, true);
  return m;
}

// Tube following a polyline. Used for smiles, eyebrows, stems and wires.
inline Mesh tube(const std::vector<Vec3> &pts, float radius, int sides = 8, bool capEnds = true) {
  Mesh m;
  int n = static_cast<int>(pts.size());
  if (n < 2) return m;
  for (int i = 0; i < n; ++i) {
    Vec3 tangent;
    if (i == 0) tangent = pts[1] - pts[0];
    else if (i == n - 1) tangent = pts[n - 1] - pts[n - 2];
    else tangent = pts[i + 1] - pts[i - 1];
    tangent = normalize(tangent);
    Vec3 ref(0.0f, 0.0f, 1.0f);
    if (std::fabs(dot(tangent, ref)) > 0.95f) ref = Vec3{0.0f, 1.0f, 0.0f};
    Vec3 xAxis = normalize(cross(tangent, ref));
    Vec3 yAxis = cross(tangent, xAxis);
    for (int j = 0; j <= sides; ++j) {
      float a = TAU * static_cast<float>(j) / static_cast<float>(sides);
      Vec3 radial = xAxis * std::cos(a) + yAxis * std::sin(a);
      Vec3 p = pts[i] + radial * radius;
      m.vertices.push_back({p, radial, p});
    }
  }
  int stride = sides + 1;
  for (int i = 0; i + 1 < n; ++i) {
    for (int j = 0; j < sides; ++j) {
      uint32_t a = static_cast<uint32_t>(i * stride + j);
      uint32_t b = a + 1;
      uint32_t c = a + static_cast<uint32_t>(stride);
      uint32_t d = c + 1;
      addTri(m, a, c, b);
      addTri(m, b, c, d);
    }
  }
  if (capEnds) {
    for (int end = 0; end < 2; ++end) {
      int i = end == 0 ? 0 : n - 1;
      Vec3 tangent = end == 0 ? normalize(pts[1] - pts[0]) : normalize(pts[n - 1] - pts[n - 2]);
      Vec3 nrm = tangent * (end == 0 ? -1.0f : 1.0f);
      uint32_t center = static_cast<uint32_t>(m.vertices.size());
      m.vertices.push_back({pts[i], nrm, pts[i]});
      uint32_t base = center + 1;
      Vec3 ref(0.0f, 0.0f, 1.0f);
      if (std::fabs(dot(tangent, ref)) > 0.95f) ref = Vec3{0.0f, 1.0f, 0.0f};
      Vec3 xAxis = normalize(cross(tangent, ref));
      Vec3 yAxis = cross(tangent, xAxis);
      for (int j = 0; j <= sides; ++j) {
        float a = TAU * static_cast<float>(j) / static_cast<float>(sides);
        Vec3 radial = xAxis * std::cos(a) + yAxis * std::sin(a);
        m.vertices.push_back({pts[i] + radial * radius, nrm, pts[i]});
      }
      for (int j = 0; j < sides; ++j) {
        uint32_t a = base + static_cast<uint32_t>(j);
        uint32_t b = a + 1;
        addTri(m, center, a, b);
      }
    }
  }
  return m;
}

// Gabled roof panel: local x across width, local z in [-length, 0], thickness along local y.
// Top face local coordinates hold (u, v, 0) with u across and v down the slope.
inline Mesh roofPanel(float width, float length, float thickness = 0.10f) {
  Mesh m;
  float hw = width * 0.5f;
  float ht = thickness * 0.5f;
  const int nx = 16, nz = 8;
  // Top face.
  for (int iz = 0; iz <= nz; ++iz) {
    float v = static_cast<float>(iz) / static_cast<float>(nz);
    float z = -length * v;
    for (int ix = 0; ix <= nx; ++ix) {
      float u = static_cast<float>(ix) / static_cast<float>(nx);
      float x = -hw + width * u;
      m.vertices.push_back({Vec3{x, ht, z}, Vec3{0, 1, 0}, Vec3{u, v, 0}});
    }
  }
  int stride = nx + 1;
  for (int iz = 0; iz < nz; ++iz) {
    for (int ix = 0; ix < nx; ++ix) {
      uint32_t a = static_cast<uint32_t>(iz * stride + ix);
      uint32_t b = a + 1;
      uint32_t c = a + static_cast<uint32_t>(stride);
      uint32_t d = c + 1;
      addTri(m, a, c, b);
      addTri(m, b, c, d);
    }
  }
  // Underside.
  uint32_t under = static_cast<uint32_t>(m.vertices.size());
  m.vertices.push_back({Vec3{-hw, -ht, 0}, Vec3{0, -1, 0}, Vec3{0, 0, 0}});
  m.vertices.push_back({Vec3{hw, -ht, 0}, Vec3{0, -1, 0}, Vec3{1, 0, 0}});
  m.vertices.push_back({Vec3{hw, -ht, -length}, Vec3{0, -1, 0}, Vec3{1, 1, 0}});
  m.vertices.push_back({Vec3{-hw, -ht, -length}, Vec3{0, -1, 0}, Vec3{0, 1, 0}});
  addTri(m, under, under + 1, under + 2);
  addTri(m, under, under + 2, under + 3);
  // Edge rims.
  auto rim = [&](Vec3 a, Vec3 b, Vec3 n) {
    uint32_t base = static_cast<uint32_t>(m.vertices.size());
    m.vertices.push_back({Vec3{a.x, ht, a.z}, n, Vec3{0, 0, 0}});
    m.vertices.push_back({Vec3{a.x, -ht, a.z}, n, Vec3{0, 0, 1}});
    m.vertices.push_back({Vec3{b.x, ht, b.z}, n, Vec3{1, 0, 0}});
    m.vertices.push_back({Vec3{b.x, -ht, b.z}, n, Vec3{1, 0, 1}});
    addTri(m, base, base + 1, base + 2);
    addTri(m, base + 2, base + 1, base + 3);
  };
  rim({-hw, 0, 0}, {hw, 0, 0}, Vec3{0, 0, 1});
  rim({hw, 0, 0}, {hw, 0, -length}, Vec3{1, 0, 0});
  rim({hw, 0, -length}, {-hw, 0, -length}, Vec3{0, 0, -1});
  rim({-hw, 0, -length}, {-hw, 0, 0}, Vec3{-1, 0, 0});
  return m;
}

// Flat rectangular grid on the XZ plane centred at origin.
inline Mesh groundPlane(float width, float depth, int nx = 48, int nz = 48) {
  Mesh m;
  for (int iz = 0; iz <= nz; ++iz) {
    float z = -depth * 0.5f + depth * static_cast<float>(iz) / static_cast<float>(nz);
    for (int ix = 0; ix <= nx; ++ix) {
      float x = -width * 0.5f + width * static_cast<float>(ix) / static_cast<float>(nx);
      m.vertices.push_back({Vec3{x, 0, z}, Vec3{0, 1, 0}, Vec3{x, 0, z}});
    }
  }
  int stride = nx + 1;
  for (int iz = 0; iz < nz; ++iz) {
    for (int ix = 0; ix < nx; ++ix) {
      uint32_t a = static_cast<uint32_t>(iz * stride + ix);
      uint32_t b = a + 1;
      uint32_t c = a + static_cast<uint32_t>(stride);
      uint32_t d = c + 1;
      addTri(m, a, c, b);
      addTri(m, b, c, d);
    }
  }
  return m;
}

} // namespace meshgen

} // namespace milkman3d

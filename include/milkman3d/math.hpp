#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace milkman3d {

constexpr float PI = 3.14159265358979323846f;
constexpr float TAU = 6.28318530717958647692f;

struct Vec2 {
  float x = 0.0f;
  float y = 0.0f;
  Vec2() = default;
  Vec2(float x_, float y_) : x(x_), y(y_) {}
  Vec2 operator+(const Vec2 &o) const { return {x + o.x, y + o.y}; }
  Vec2 operator-(const Vec2 &o) const { return {x - o.x, y - o.y}; }
  Vec2 operator*(float s) const { return {x * s, y * s}; }
};

inline Vec2 operator*(float s, const Vec2 &v) { return {v.x * s, v.y * s}; }
inline float dot(const Vec2 &a, const Vec2 &b) { return a.x * b.x + a.y * b.y; }
inline float length(const Vec2 &v) { return std::sqrt(v.x * v.x + v.y * v.y); }
inline Vec2 normalize(const Vec2 &v) {
  float l = length(v);
  return l > 1e-8f ? Vec2{v.x / l, v.y / l} : Vec2{1.0f, 0.0f};
}

struct Vec3 {
  float x = 0.0f;
  float y = 0.0f;
  float z = 0.0f;
  Vec3() = default;
  Vec3(float x_, float y_, float z_) : x(x_), y(y_), z(z_) {}
  explicit Vec3(float v) : x(v), y(v), z(v) {}
  Vec3 operator+(const Vec3 &o) const { return {x + o.x, y + o.y, z + o.z}; }
  Vec3 operator-(const Vec3 &o) const { return {x - o.x, y - o.y, z - o.z}; }
  Vec3 operator-() const { return {-x, -y, -z}; }
  Vec3 operator*(float s) const { return {x * s, y * s, z * s}; }
  Vec3 operator/(float s) const { return {x / s, y / s, z / s}; }
  Vec3 &operator+=(const Vec3 &o) {
    x += o.x;
    y += o.y;
    z += o.z;
    return *this;
  }
  Vec3 &operator*=(float s) {
    x *= s;
    y *= s;
    z *= s;
    return *this;
  }
};

inline Vec3 operator*(float s, const Vec3 &v) { return {v.x * s, v.y * s, v.z * s}; }
inline Vec3 operator*(const Vec3 &a, const Vec3 &b) { return {a.x * b.x, a.y * b.y, a.z * b.z}; }
inline Vec3 operator/(const Vec3 &a, const Vec3 &b) { return {a.x / b.x, a.y / b.y, a.z / b.z}; }
inline float dot(const Vec3 &a, const Vec3 &b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline Vec3 cross(const Vec3 &a, const Vec3 &b) {
  return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}
inline float length(const Vec3 &v) { return std::sqrt(dot(v, v)); }
inline Vec3 normalize(const Vec3 &v) {
  float l = length(v);
  return l > 1e-8f ? v / l : Vec3{0.0f, 1.0f, 0.0f};
}
inline Vec3 lerp(const Vec3 &a, const Vec3 &b, float t) { return a + (b - a) * t; }
inline float lerp(float a, float b, float t) { return a + (b - a) * t; }
inline Vec3 vmin(const Vec3 &a, const Vec3 &b) {
  return {std::min(a.x, b.x), std::min(a.y, b.y), std::min(a.z, b.z)};
}
inline Vec3 vmax(const Vec3 &a, const Vec3 &b) {
  return {std::max(a.x, b.x), std::max(a.y, b.y), std::max(a.z, b.z)};
}

inline float clampf(float x, float lo, float hi) { return std::max(lo, std::min(hi, x)); }
inline float saturate(float x) { return clampf(x, 0.0f, 1.0f); }
inline float smooth01(float t) {
  t = saturate(t);
  return t * t * (3.0f - 2.0f * t);
}
inline float smoother01(float t) {
  t = saturate(t);
  return t * t * t * (t * (t * 6.0f - 15.0f) + 10.0f);
}
inline float smoothstep(float a, float b, float x) {
  if (a == b) return x < a ? 0.0f : 1.0f;
  return smooth01((x - a) / (b - a));
}
inline float easeOutCubic(float t) {
  t = saturate(t);
  float u = 1.0f - t;
  return 1.0f - u * u * u;
}
inline float easeInCubic(float t) {
  t = saturate(t);
  return t * t * t;
}
inline float easeInOutCubic(float t) {
  t = saturate(t);
  return t < 0.5f ? 4.0f * t * t * t : 1.0f - std::pow(-2.0f * t + 2.0f, 3.0f) * 0.5f;
}
inline float easeInOutQuad(float t) {
  t = saturate(t);
  return t < 0.5f ? 2.0f * t * t : 1.0f - std::pow(-2.0f * t + 2.0f, 2.0f) * 0.5f;
}

// Smooth bump that rises over [a,b], holds, and falls over [c,d].
inline float pulse(float t, float a, float b, float c, float d) {
  return smoothstep(a, b, t) * (1.0f - smoothstep(c, d, t));
}

// A window that is 1 between a and b and 0 outside, with soft edges.
inline float windowed(float t, float a, float b, float edge) {
  return smoothstep(a - edge, a, t) * (1.0f - smoothstep(b, b + edge, t));
}

struct Mat4 {
  float m[4][4]{};

  static Mat4 identity() {
    Mat4 r;
    for (int i = 0; i < 4; ++i) r.m[i][i] = 1.0f;
    return r;
  }
};

inline Mat4 operator*(const Mat4 &a, const Mat4 &b) {
  Mat4 r;
  for (int i = 0; i < 4; ++i) {
    for (int j = 0; j < 4; ++j) {
      float s = 0.0f;
      for (int k = 0; k < 4; ++k) s += a.m[i][k] * b.m[k][j];
      r.m[i][j] = s;
    }
  }
  return r;
}

inline Vec3 transformPoint(const Mat4 &m, const Vec3 &p) {
  return {m.m[0][0] * p.x + m.m[0][1] * p.y + m.m[0][2] * p.z + m.m[0][3],
          m.m[1][0] * p.x + m.m[1][1] * p.y + m.m[1][2] * p.z + m.m[1][3],
          m.m[2][0] * p.x + m.m[2][1] * p.y + m.m[2][2] * p.z + m.m[2][3]};
}

inline Vec3 transformDirection(const Mat4 &m, const Vec3 &v) {
  return {m.m[0][0] * v.x + m.m[0][1] * v.y + m.m[0][2] * v.z,
          m.m[1][0] * v.x + m.m[1][1] * v.y + m.m[1][2] * v.z,
          m.m[2][0] * v.x + m.m[2][1] * v.y + m.m[2][2] * v.z};
}

inline Mat4 translation(const Vec3 &t) {
  Mat4 r = Mat4::identity();
  r.m[0][3] = t.x;
  r.m[1][3] = t.y;
  r.m[2][3] = t.z;
  return r;
}

inline Mat4 scaling(const Vec3 &s) {
  Mat4 r = Mat4::identity();
  r.m[0][0] = s.x;
  r.m[1][1] = s.y;
  r.m[2][2] = s.z;
  return r;
}

inline Mat4 scaling(float s) { return scaling(Vec3{s, s, s}); }

inline Mat4 rotationX(float a) {
  Mat4 r = Mat4::identity();
  float c = std::cos(a), s = std::sin(a);
  r.m[1][1] = c;
  r.m[1][2] = -s;
  r.m[2][1] = s;
  r.m[2][2] = c;
  return r;
}

inline Mat4 rotationY(float a) {
  Mat4 r = Mat4::identity();
  float c = std::cos(a), s = std::sin(a);
  r.m[0][0] = c;
  r.m[0][2] = s;
  r.m[2][0] = -s;
  r.m[2][2] = c;
  return r;
}

inline Mat4 rotationZ(float a) {
  Mat4 r = Mat4::identity();
  float c = std::cos(a), s = std::sin(a);
  r.m[0][0] = c;
  r.m[0][1] = -s;
  r.m[1][0] = s;
  r.m[1][1] = c;
  return r;
}

inline Mat4 rotationAxis(const Vec3 &axis, float a) {
  Vec3 n = normalize(axis);
  float c = std::cos(a), s = std::sin(a), t = 1.0f - c;
  Mat4 r = Mat4::identity();
  r.m[0][0] = t * n.x * n.x + c;
  r.m[0][1] = t * n.x * n.y - s * n.z;
  r.m[0][2] = t * n.x * n.z + s * n.y;
  r.m[1][0] = t * n.y * n.x + s * n.z;
  r.m[1][1] = t * n.y * n.y + c;
  r.m[1][2] = t * n.y * n.z - s * n.x;
  r.m[2][0] = t * n.z * n.x - s * n.y;
  r.m[2][1] = t * n.z * n.y + s * n.x;
  r.m[2][2] = t * n.z * n.z + c;
  return r;
}

inline Mat4 basisMatrix(const Vec3 &xAxis, const Vec3 &yAxis, const Vec3 &zAxis, const Vec3 &origin) {
  Mat4 r = Mat4::identity();
  r.m[0][0] = xAxis.x;
  r.m[0][1] = yAxis.x;
  r.m[0][2] = zAxis.x;
  r.m[0][3] = origin.x;
  r.m[1][0] = xAxis.y;
  r.m[1][1] = yAxis.y;
  r.m[1][2] = zAxis.y;
  r.m[1][3] = origin.y;
  r.m[2][0] = xAxis.z;
  r.m[2][1] = yAxis.z;
  r.m[2][2] = zAxis.z;
  r.m[2][3] = origin.z;
  return r;
}

// Matrix whose local +Y points from a to b, translated to the midpoint.
// Scales X/Z by radius and Y so a unit capsule spanning y in [-2, 2] fits the segment.
inline Mat4 alignCapsule(const Vec3 &a, const Vec3 &b, float radius, float unitHalfHeight = 2.0f) {
  Vec3 d = b - a;
  float len = length(d);
  Vec3 yAxis = len > 1e-6f ? d / len : Vec3{0.0f, 1.0f, 0.0f};
  Vec3 ref(0.0f, 0.0f, 1.0f);
  if (std::fabs(dot(yAxis, ref)) > 0.97f) ref = Vec3{1.0f, 0.0f, 0.0f};
  Vec3 xAxis = normalize(cross(yAxis, ref));
  Vec3 zAxis = cross(xAxis, yAxis);
  xAxis = xAxis * radius;
  zAxis = zAxis * radius;
  Vec3 yy = yAxis * (len / (2.0f * unitHalfHeight));
  return basisMatrix(xAxis, yy, zAxis, (a + b) * 0.5f);
}

inline Mat4 perspective(float fovy, float aspect, float znear, float zfar) {
  float f = 1.0f / std::tan(fovy * 0.5f);
  Mat4 r;
  r.m[0][0] = f / aspect;
  r.m[1][1] = f;
  r.m[2][2] = (zfar + znear) / (znear - zfar);
  r.m[2][3] = (2.0f * zfar * znear) / (znear - zfar);
  r.m[3][2] = -1.0f;
  return r;
}

inline Mat4 ortho(float left, float right, float bottom, float top, float znear, float zfar) {
  Mat4 r = Mat4::identity();
  r.m[0][0] = 2.0f / (right - left);
  r.m[1][1] = 2.0f / (top - bottom);
  r.m[2][2] = -2.0f / (zfar - znear);
  r.m[0][3] = -(right + left) / (right - left);
  r.m[1][3] = -(top + bottom) / (top - bottom);
  r.m[2][3] = -(zfar + znear) / (zfar - znear);
  return r;
}

inline Mat4 lookAt(const Vec3 &eye, const Vec3 &target, const Vec3 &up) {
  Vec3 f = normalize(target - eye);
  Vec3 s = normalize(cross(f, up));
  Vec3 u = cross(s, f);
  Mat4 r = Mat4::identity();
  r.m[0][0] = s.x;
  r.m[0][1] = s.y;
  r.m[0][2] = s.z;
  r.m[1][0] = u.x;
  r.m[1][1] = u.y;
  r.m[1][2] = u.z;
  r.m[2][0] = -f.x;
  r.m[2][1] = -f.y;
  r.m[2][2] = -f.z;
  r.m[0][3] = -dot(s, eye);
  r.m[1][3] = -dot(u, eye);
  r.m[2][3] = dot(f, eye);
  return r;
}

inline Mat4 inverse(const Mat4 &m) {
  float a[4][8];
  for (int i = 0; i < 4; ++i) {
    for (int j = 0; j < 4; ++j) a[i][j] = m.m[i][j];
    for (int j = 0; j < 4; ++j) a[i][j + 4] = (i == j) ? 1.0f : 0.0f;
  }
  for (int col = 0; col < 4; ++col) {
    int pivot = col;
    for (int r = col + 1; r < 4; ++r) {
      if (std::fabs(a[r][col]) > std::fabs(a[pivot][col])) pivot = r;
    }
    if (std::fabs(a[pivot][col]) < 1e-12f) return Mat4::identity();
    if (pivot != col) {
      for (int j = 0; j < 8; ++j) std::swap(a[pivot][j], a[col][j]);
    }
    float div = a[col][col];
    for (int j = 0; j < 8; ++j) a[col][j] /= div;
    for (int r = 0; r < 4; ++r) {
      if (r == col) continue;
      float f = a[r][col];
      if (f == 0.0f) continue;
      for (int j = 0; j < 8; ++j) a[r][j] -= f * a[col][j];
    }
  }
  Mat4 out;
  for (int i = 0; i < 4; ++i)
    for (int j = 0; j < 4; ++j) out.m[i][j] = a[i][j + 4];
  return out;
}

// Inverse-transpose of the upper-left 3x3, returned as a Mat4 with translation zero.
inline Mat4 normalMatrix(const Mat4 &model) {
  Mat4 inv = inverse(model);
  Mat4 r = Mat4::identity();
  for (int i = 0; i < 3; ++i)
    for (int j = 0; j < 3; ++j) r.m[i][j] = inv.m[j][i];
  r.m[0][3] = r.m[1][3] = r.m[2][3] = 0.0f;
  return r;
}

// Cheap deterministic hashes and value noise.
inline float hash11(float x) {
  x = std::fmod(x * 0.1031f, 1.0f);
  x *= x + 33.33f;
  x *= x + x;
  return x - std::floor(x);
}

inline float hash21(float x, float y) {
  float a = std::fmod(x * 127.1f + y * 311.7f, 43758.5453f);
  return a - std::floor(a);
}

inline float hash31(float x, float y, float z) {
  float a = std::fmod(x * 127.1f + y * 311.7f + z * 74.7f, 43758.5453f);
  return a - std::floor(a);
}

inline float valueNoise2(float x, float y) {
  float ix = std::floor(x), iy = std::floor(y);
  float fx = x - ix, fy = y - iy;
  fx = fx * fx * (3.0f - 2.0f * fx);
  fy = fy * fy * (3.0f - 2.0f * fy);
  float a = hash21(ix, iy);
  float b = hash21(ix + 1.0f, iy);
  float c = hash21(ix, iy + 1.0f);
  float d = hash21(ix + 1.0f, iy + 1.0f);
  return lerp(lerp(a, b, fx), lerp(c, d, fx), fy);
}

inline float valueNoise3(float x, float y, float z) {
  float ix = std::floor(x), iy = std::floor(y), iz = std::floor(z);
  float fx = x - ix, fy = y - iy, fz = z - iz;
  fx = fx * fx * (3.0f - 2.0f * fx);
  fy = fy * fy * (3.0f - 2.0f * fy);
  fz = fz * fz * (3.0f - 2.0f * fz);
  float n000 = hash31(ix, iy, iz), n100 = hash31(ix + 1.0f, iy, iz);
  float n010 = hash31(ix, iy + 1.0f, iz), n110 = hash31(ix + 1.0f, iy + 1.0f, iz);
  float n001 = hash31(ix, iy, iz + 1.0f), n101 = hash31(ix + 1.0f, iy, iz + 1.0f);
  float n011 = hash31(ix, iy + 1.0f, iz + 1.0f), n111 = hash31(ix + 1.0f, iy + 1.0f, iz + 1.0f);
  float x00 = lerp(n000, n100, fx), x10 = lerp(n010, n110, fx);
  float x01 = lerp(n001, n101, fx), x11 = lerp(n011, n111, fx);
  return lerp(lerp(x00, x10, fy), lerp(x01, x11, fy), fz);
}

inline float fbm2(float x, float y, int octaves = 4) {
  float s = 0.0f, a = 0.5f, norm = 0.0f;
  for (int i = 0; i < octaves; ++i) {
    s += a * valueNoise2(x, y);
    norm += a;
    x = x * 2.03f + 11.7f;
    y = y * 2.03f + 5.3f;
    a *= 0.5f;
  }
  return s / norm;
}

inline float fbm3(float x, float y, float z, int octaves = 3) {
  float s = 0.0f, a = 0.5f, norm = 0.0f;
  for (int i = 0; i < octaves; ++i) {
    s += a * valueNoise3(x, y, z);
    norm += a;
    x = x * 2.03f + 11.7f;
    y = y * 2.03f + 5.3f;
    z = z * 2.03f + 7.1f;
    a *= 0.5f;
  }
  return s / norm;
}

inline float wrapIndex(float x, float n) {
  float r = std::fmod(x, n);
  return r < 0.0f ? r + n : r;
}

} // namespace milkman3d

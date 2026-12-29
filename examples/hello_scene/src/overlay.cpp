#include "scene.hpp"

#include <milkman3d/overlay.hpp>
#include <milkman3d/renderer.hpp>

#include <algorithm>
#include <cmath>

namespace {

using namespace milkman3d;

inline float clamp01(float x) { return std::max(0.0f, std::min(1.0f, x)); }
inline float smoothstepF(float a, float b, float x) {
  float t = clamp01((x - a) / (b - a));
  return t * t * (3.0f - 2.0f * t);
}
inline float easeOutCubicF(float t) {
  t = clamp01(t);
  float u = 1.0f - t;
  return 1.0f - u * u * u;
}

void selectFont(cairo_t *cr, const char *family, cairo_font_slant_t slant, cairo_font_weight_t weight, float px) {
  cairo_select_font_face(cr, family, slant, weight);
  cairo_set_font_size(cr, px);
}

} // namespace

void applyHelloOverlay(Image &img, float t) {
  const int W = img.w, H = img.h;
  const float S = static_cast<float>(H) / 1080.0f;
  const float cx = static_cast<float>(W) * 0.5f;
  const float cy = static_cast<float>(H) * 0.5f;

  // Fade in from deep indigo.
  if (t < 0.45f) {
    float f = smoothstepF(0.0f, 0.40f, t);
    for (int y = 0; y < H; ++y) {
      for (int x = 0; x < W; ++x) {
        size_t o = (static_cast<size_t>(y) * W + x) * 3;
        float k = f;
        img.rgb[o + 0] = static_cast<uint8_t>(img.rgb[o + 0] * k + 10.0f * (1.0f - k));
        img.rgb[o + 1] = static_cast<uint8_t>(img.rgb[o + 1] * k + 12.0f * (1.0f - k));
        img.rgb[o + 2] = static_cast<uint8_t>(img.rgb[o + 2] * k + 31.0f * (1.0f - k));
      }
    }
  }

  // Dissolve to night for the end card.
  const float fadeStart = 5.02f, fadeEnd = 5.52f;
  if (t > fadeStart) {
    float fade = smoothstepF(fadeStart, fadeEnd, t);
    for (int y = 0; y < H; ++y) {
      float fy = static_cast<float>(y) / static_cast<float>(H);
      for (int x = 0; x < W; ++x) {
        size_t o = (static_cast<size_t>(y) * W + x) * 3;
        float bgR = 0.045f + 0.040f * fy;
        float bgG = 0.050f + 0.045f * fy;
        float bgB = 0.160f - 0.030f * fy;
        float r = static_cast<float>(img.rgb[o + 0]) / 255.0f;
        float g = static_cast<float>(img.rgb[o + 1]) / 255.0f;
        float b = static_cast<float>(img.rgb[o + 2]) / 255.0f;
        img.rgb[o + 0] = static_cast<uint8_t>(clamp01(r + (bgR - r) * fade) * 255.0f + 0.5f);
        img.rgb[o + 1] = static_cast<uint8_t>(clamp01(g + (bgG - g) * fade) * 255.0f + 0.5f);
        img.rgb[o + 2] = static_cast<uint8_t>(clamp01(b + (bgB - b) * fade) * 255.0f + 0.5f);
      }
    }
  }

  OverlayCanvas canvas(W, H);
  cairo_t *cr = canvas.cr();

  // Opening title.
  float tIn = smoothstepF(0.28f, 0.85f, t);
  float tOut = 1.0f - smoothstepF(2.05f, 2.55f, t);
  float titleAlpha = tIn * tOut;
  if (titleAlpha > 0.002f) {
    float ease = easeOutCubicF(smoothstepF(0.28f, 1.05f, t));
    float slide = (1.0f - ease) * 22.0f * S;
    {
      cairo_pattern_t *pool = cairo_pattern_create_radial(cx, 160.0f * S, 20.0f * S, cx, 160.0f * S, 620.0f * S);
      cairo_pattern_add_color_stop_rgba(pool, 0.0, 0.035f, 0.03f, 0.10f, 0.42f * titleAlpha);
      cairo_pattern_add_color_stop_rgba(pool, 1.0, 0.035f, 0.03f, 0.10f, 0.0f);
      cairo_set_source(cr, pool);
      cairo_rectangle(cr, 0.0, 0.0, static_cast<double>(W), static_cast<double>(H));
      cairo_fill(cr);
      cairo_pattern_destroy(pool);
    }
    selectFont(cr, "Adwaita Sans", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_BOLD, 20.0f * S);
    cairo_set_source_rgba(cr, 0.98f, 0.86f, 0.70f, 0.95f * titleAlpha);
    float overW = spacedWidth(cr, "A TINY C++ STORY ENGINE", 5.5f * S);
    drawSpacedText(cr, "A TINY C++ STORY ENGINE", cx - overW * 0.5f, 118.0f * S + slide * 0.5f, 5.5f * S);

    selectFont(cr, "C059", CAIRO_FONT_SLANT_ITALIC, CAIRO_FONT_WEIGHT_BOLD, 138.0f * S);
    cairo_set_source_rgba(cr, 1.0f, 0.95f, 0.85f, titleAlpha);
    drawSoftText(cr, "milkman3d", cx, 240.0f * S + slide, titleAlpha, true, false, 0.0f, S * 1.15f);
  }

  // End card.
  float endIn = smoothstepF(5.28f, 5.78f, t);
  if (endIn > 0.002f) {
    cairo_pattern_t *glow = cairo_pattern_create_radial(cx, cy, 10.0f * S, cx, cy, 460.0f * S);
    cairo_pattern_add_color_stop_rgba(glow, 0.0, 0.35f, 0.28f, 0.60f, 0.22f * endIn);
    cairo_pattern_add_color_stop_rgba(glow, 1.0, 0.20f, 0.16f, 0.40f, 0.0f);
    cairo_set_source(cr, glow);
    cairo_rectangle(cr, 0.0, 0.0, static_cast<double>(W), static_cast<double>(H));
    cairo_fill(cr);
    cairo_pattern_destroy(glow);

    selectFont(cr, "C059", CAIRO_FONT_SLANT_ITALIC, CAIRO_FONT_WEIGHT_BOLD, 122.0f * S);
    cairo_set_source_rgba(cr, 1.0f, 0.95f, 0.86f, endIn);
    drawSoftText(cr, "Make something.", cx, cy - 6.0f * S, endIn, true, false, 0.0f, S * 1.3f);

    cairo_set_source_rgba(cr, 0.96f, 0.80f, 0.60f, 0.85f * endIn);
    cairo_set_line_width(cr, 1.7f * S);
    cairo_move_to(cr, cx - 96.0f * S, cy + 54.0f * S);
    cairo_line_to(cr, cx - 16.0f * S, cy + 54.0f * S);
    cairo_move_to(cr, cx + 16.0f * S, cy + 54.0f * S);
    cairo_line_to(cr, cx + 96.0f * S, cy + 54.0f * S);
    cairo_stroke(cr);
    cairo_arc(cr, cx, cy + 54.0f * S, 5.0f * S, 0.0, 2.0 * 3.14159265358979323846);
    cairo_fill(cr);

    selectFont(cr, "Adwaita Sans", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_BOLD, 20.0f * S);
    cairo_set_source_rgba(cr, 0.95f, 0.82f, 0.66f, 0.9f * endIn);
    float subW = spacedWidth(cr, "ONE PLAYER · ANY STORY", 5.0f * S);
    drawSpacedText(cr, "ONE PLAYER · ANY STORY", cx - subW * 0.5f, cy + 118.0f * S, 5.0f * S);
  }

  canvas.commit(img);
}

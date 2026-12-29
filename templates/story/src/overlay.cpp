#include "overlay.hpp"

#include <milkman3d/overlay.hpp>

#include <algorithm>
#include <cmath>

namespace {

using namespace milkman3d;

inline float clamp01(float x) { return std::max(0.0f, std::min(1.0f, x)); }
inline float smoothstepF(float a, float b, float x) {
  float t = clamp01((x - a) / (b - a));
  return t * t * (3.0f - 2.0f * t);
}

} // namespace

void applyTemplateOverlay(Image &img, float time) {
  const int W = img.w, H = img.h;
  const float S = static_cast<float>(H) / 1080.0f;
  const float cx = static_cast<float>(W) * 0.5f;
  const float cy = static_cast<float>(H) * 0.5f;

  // Fade in at the start and out at the end.
  float fade = smoothstepF(0.0f, 0.45f, time) * (1.0f - smoothstepF(4.25f, 4.95f, time));
  if (fade < 0.999f) {
    for (int y = 0; y < H; ++y) {
      for (int x = 0; x < W; ++x) {
        size_t o = (static_cast<size_t>(y) * W + x) * 3;
        img.rgb[o + 0] = static_cast<uint8_t>(img.rgb[o + 0] * fade + 10.0f * (1.0f - fade));
        img.rgb[o + 1] = static_cast<uint8_t>(img.rgb[o + 1] * fade + 10.0f * (1.0f - fade));
        img.rgb[o + 2] = static_cast<uint8_t>(img.rgb[o + 2] * fade + 26.0f * (1.0f - fade));
      }
    }
  }

  float titleAlpha = smoothstepF(0.35f, 0.95f, time) * (1.0f - smoothstepF(2.25f, 2.75f, time));
  if (titleAlpha <= 0.002f) return;

  OverlayCanvas canvas(W, H);
  cairo_t *cr = canvas.cr();
  cairo_select_font_face(cr, "C059", CAIRO_FONT_SLANT_ITALIC, CAIRO_FONT_WEIGHT_BOLD);
  cairo_set_font_size(cr, 112.0f * S);
  cairo_set_source_rgba(cr, 1.0f, 0.95f, 0.86f, titleAlpha);
  drawSoftText(cr, "My Story", cx, cy * 0.36f, titleAlpha, true, false, 0.0f, S * 1.2f);

  cairo_select_font_face(cr, "Adwaita Sans", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_BOLD);
  cairo_set_font_size(cr, 20.0f * S);
  cairo_set_source_rgba(cr, 0.98f, 0.86f, 0.68f, 0.92f * titleAlpha);
  float w = spacedWidth(cr, "A MILKMAN3D STORY", 5.5f * S);
  drawSpacedText(cr, "A MILKMAN3D STORY", cx - w * 0.5f, cy * 0.36f - 96.0f * S, 5.5f * S);
  canvas.commit(img);
}

#include <milkman3d/overlay.hpp>

#include <algorithm>

namespace milkman3d {
namespace {

void drawSpacedRaw(cairo_t *cr, const std::string &text, float x, float y, float spacing) {
  float cx = x;
  for (size_t i = 0; i < text.size(); ++i) {
    char ch[2] = {text[i], '\0'};
    cairo_move_to(cr, cx, y);
    cairo_show_text(cr, ch);
    cx += textWidth(cr, ch) + spacing;
  }
}

} // namespace

float textWidth(cairo_t *cr, const std::string &text) {
  cairo_text_extents_t ext;
  cairo_text_extents(cr, text.c_str(), &ext);
  return static_cast<float>(ext.x_advance);
}

float spacedWidth(cairo_t *cr, const std::string &text, float spacing) {
  float w = 0.0f;
  for (size_t i = 0; i < text.size(); ++i) {
    char ch[2] = {text[i], '\0'};
    w += textWidth(cr, ch);
    if (i + 1 < text.size()) w += spacing;
  }
  return w;
}

void drawSpacedText(cairo_t *cr, const std::string &text, float x, float y, float spacing) {
  drawSpacedRaw(cr, text, x, y, spacing);
}

void drawSoftText(cairo_t *cr, const std::string &text, float x, float y, float alpha, bool centered, bool spaced,
                  float spacing, float shadowScale) {
  cairo_pattern_t *keep = cairo_get_source(cr);
  cairo_pattern_reference(keep);
  cairo_text_extents_t ext;
  cairo_text_extents(cr, text.c_str(), &ext);
  float width = spaced ? spacedWidth(cr, text, spacing) : static_cast<float>(ext.x_advance);
  float px = centered ? x - width * 0.5f : x;
  for (int pass = 0; pass < 2; ++pass) {
    float off = (pass == 0 ? shadowScale * 3.2f : shadowScale * 1.5f);
    cairo_set_source_rgba(cr, 0.07f, 0.045f, 0.045f, alpha * (pass == 0 ? 0.20f : 0.26f));
    if (spaced) drawSpacedRaw(cr, text, px + off * 0.35f, y + off, spacing);
    else {
      cairo_move_to(cr, px + off * 0.35f, y + off);
      cairo_show_text(cr, text.c_str());
    }
  }
  cairo_set_source(cr, keep);
  if (spaced) drawSpacedRaw(cr, text, px, y, spacing);
  else {
    cairo_move_to(cr, px, y);
    cairo_show_text(cr, text.c_str());
  }
  cairo_pattern_destroy(keep);
}

OverlayCanvas::OverlayCanvas(int width, int height) : width_(width), height_(height) {
  surface_ = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, width, height);
  cr_ = cairo_create(surface_);
  cairo_set_operator(cr_, CAIRO_OPERATOR_OVER);
  cairo_set_antialias(cr_, CAIRO_ANTIALIAS_BEST);
}

OverlayCanvas::~OverlayCanvas() {
  if (cr_ != nullptr) cairo_destroy(cr_);
  if (surface_ != nullptr) cairo_surface_destroy(surface_);
}

void OverlayCanvas::commit(Image &img) {
  cairo_surface_flush(surface_);
  compositeOverlay(img, surface_);
}

void compositeOverlay(Image &img, cairo_surface_t *surface) {
  cairo_surface_flush(surface);
  unsigned char *data = cairo_image_surface_get_data(surface);
  int stride = cairo_image_surface_get_stride(surface);
  for (int y = 0; y < img.h; ++y) {
    const unsigned char *row = data + static_cast<size_t>(y) * stride;
    size_t outBase = static_cast<size_t>(y) * img.w * 3;
    for (int x = 0; x < img.w; ++x) {
      const unsigned char *p = row + static_cast<size_t>(x) * 4;
      unsigned a = p[3];
      if (a == 0) continue;
      float inv = 1.0f - static_cast<float>(a) / 255.0f;
      size_t o = outBase + static_cast<size_t>(x) * 3;
      img.rgb[o + 0] = static_cast<uint8_t>(std::min(255.0f, static_cast<float>(p[2]) + img.rgb[o + 0] * inv));
      img.rgb[o + 1] = static_cast<uint8_t>(std::min(255.0f, static_cast<float>(p[1]) + img.rgb[o + 1] * inv));
      img.rgb[o + 2] = static_cast<uint8_t>(std::min(255.0f, static_cast<float>(p[0]) + img.rgb[o + 2] * inv));
    }
  }
}

} // namespace milkman3d

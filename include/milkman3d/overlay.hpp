#pragma once

#include "renderer.hpp"

#include <cairo/cairo.h>

#include <string>

namespace milkman3d {

// RAII Cairo canvas for vector overlays. Draw on cr(), then call commit(image)
// to composite the premultiplied ARGB canvas over an sRGB image.
class OverlayCanvas {
public:
  OverlayCanvas(int width, int height);
  ~OverlayCanvas();
  OverlayCanvas(const OverlayCanvas &) = delete;
  OverlayCanvas &operator=(const OverlayCanvas &) = delete;

  cairo_t *cr() const { return cr_; }
  int width() const { return width_; }
  int height() const { return height_; }

  void commit(Image &img);

private:
  cairo_surface_t *surface_ = nullptr;
  cairo_t *cr_ = nullptr;
  int width_ = 0;
  int height_ = 0;
};

// Compose a premultiplied ARGB Cairo surface over an sRGB image.
void compositeOverlay(Image &img, cairo_surface_t *surface);

float textWidth(cairo_t *cr, const std::string &text);
float spacedWidth(cairo_t *cr, const std::string &text, float spacing);

// Draw text with extra tracking between characters.
void drawSpacedText(cairo_t *cr, const std::string &text, float x, float y, float spacing);

// Draw text with two soft shadows. The caller's current Cairo source is kept for the fill,
// so set the foreground colour before calling.
void drawSoftText(cairo_t *cr, const std::string &text, float x, float y, float alpha, bool centered, bool spaced,
                  float spacing, float shadowScale);

} // namespace milkman3d

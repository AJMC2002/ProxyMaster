//+----------------------------------------------------------------------------+
//| Description:  Magic Set Editor - Program to make card games                |
//| Copyright:    (C) Twan van Laarhoven and the other MSE developers          |
//| License:      GNU General Public License 2 or later (see file COPYING)     |
//+----------------------------------------------------------------------------+

#pragma once

// ----------------------------------------------------------------------------- : Includes

#include <core/picture_fit.hpp>
#include <cstddef>
#include <vector>

// ----------------------------------------------------------------------------- : Raster

/// A picture without transparency
struct Raster {
  Raster() = default;
  Raster(int width, int height) : width(width), height(height), rgb((size_t)width * height * 3) {}

  int width = 0, height = 0;
  std::vector<unsigned char> rgb;

  bool empty() const { return rgb.empty(); }
  unsigned char*       at(int x, int y)       { return &rgb[((size_t)y * width + x) * 3]; }
  const unsigned char* at(int x, int y) const { return &rgb[((size_t)y * width + x) * 3]; }
};

/// The shape of something, 0 is outside and 255 is inside
struct Mask {
  Mask() = default;
  Mask(int width, int height) : width(width), height(height), alpha((size_t)width * height) {}

  int width = 0, height = 0;
  std::vector<unsigned char> alpha;

  bool empty() const { return alpha.empty(); }
  unsigned char&       at(int x, int y)       { return alpha[(size_t)y * width + x]; }
  const unsigned char& at(int x, int y) const { return alpha[(size_t)y * width + x]; }
};

/// For each pixel the distance to the shape, 0 for pixels inside it
std::vector<float> distance_to_shape(const Mask& mask);

/// Put a color on top of a pixel, amount is from 0 to 1
void blend_pixel(unsigned char* pixel, const PixelColor& color, float amount);

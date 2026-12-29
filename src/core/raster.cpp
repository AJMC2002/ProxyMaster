//+----------------------------------------------------------------------------+
//| Description:  Magic Set Editor - Program to make card games                |
//| Copyright:    (C) Twan van Laarhoven and the other MSE developers          |
//| License:      GNU General Public License 2 or later (see file COPYING)     |
//+----------------------------------------------------------------------------+

// ----------------------------------------------------------------------------- : Includes

#include <core/raster.hpp>
#include <algorithm>
#include <cmath>

// ----------------------------------------------------------------------------- : Distance

static const float FAR_AWAY = 1e12f;

/// One dimensional squared distance transform, see "Distance Transforms of Sampled Functions" by Felzenszwalb and Huttenlocher
static void squared_distance(const std::vector<float>& in, int n, std::vector<float>& out, std::vector<int>& centers, std::vector<float>& borders) {
  int last = -1; // the last of the parabolas that are the lowest somewhere
  for (int q = 0; q < n; ++q) {
    if (in[q] >= FAR_AWAY) continue;
    float start = -FAR_AWAY;
    while (last >= 0) {
      const int p = centers[last];
      start = ((in[q] + (float)q * q) - (in[p] + (float)p * p)) / (2.0f * (q - p));
      if (start > borders[last]) break;
      --last;
      start = -FAR_AWAY;
    }
    ++last;
    centers[last] = q;
    borders[last] = start;
  }
  if (last < 0) {
    std::fill(out.begin(), out.begin() + n, FAR_AWAY);
    return;
  }
  int k = 0;
  for (int q = 0; q < n; ++q) {
    while (k < last && borders[k + 1] < q) ++k;
    const float d = (float)(q - centers[k]);
    out[q] = d * d + in[centers[k]];
  }
}

std::vector<float> distance_to_shape(const Mask& mask) {
  const int w = mask.width, h = mask.height, n = std::max(w, h);
  std::vector<float> result((size_t)w * h);
  std::vector<float> in(n), out(n), borders(n);
  std::vector<int> centers(n);
  for (int x = 0; x < w; ++x) {
    for (int y = 0; y < h; ++y) {
      // pixels at the edge are a bit further away if they are only partly covered
      const float outside = std::max(0.0f, 0.5f - mask.at(x, y) / 255.0f);
      in[y] = mask.at(x, y) == 0 ? FAR_AWAY : outside * outside;
    }
    squared_distance(in, h, out, centers, borders);
    for (int y = 0; y < h; ++y) result[(size_t)y * w + x] = out[y];
  }
  for (int y = 0; y < h; ++y) {
    std::copy_n(result.begin() + (ptrdiff_t)y * w, w, in.begin());
    squared_distance(in, w, out, centers, borders);
    for (int x = 0; x < w; ++x) result[(size_t)y * w + x] = std::sqrt(out[x]);
  }
  return result;
}

// ----------------------------------------------------------------------------- : Drawing

void blend_pixel(unsigned char* pixel, const PixelColor& color, float amount) {
  const float a = std::min(1.0f, std::max(0.0f, amount));
  const unsigned char channels[] = {color.r, color.g, color.b};
  for (int i = 0; i < 3; ++i) pixel[i] = (unsigned char)std::lround(pixel[i] + (channels[i] - pixel[i]) * a);
}

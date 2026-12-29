//+----------------------------------------------------------------------------+
//| Description:  Magic Set Editor - Program to make card games                |
//| Copyright:    (C) Twan van Laarhoven and the other MSE developers          |
//| License:      GNU General Public License 2 or later (see file COPYING)     |
//+----------------------------------------------------------------------------+

// ----------------------------------------------------------------------------- : Includes

#include <core/card_back.hpp>
#include <algorithm>
#include <cmath>
#include <cstdint>

using std::max;
using std::min;

// ----------------------------------------------------------------------------- : CardBack

const char* const CLASSIC_BACK_ID = "classic";

bool operator==(const CardBackLine& a, const CardBackLine& b) {
  return a.text == b.text && a.font == b.font && a.color == b.color && a.size == b.size && a.move_x == b.move_x && a.move_y == b.move_y;
}

CardBack classic_card_back() {
  CardBack back;
  back.id   = CLASSIC_BACK_ID;
  back.name = "Magic";
  back.lines[BACK_TITLE]   .text = "Magic";
  back.lines[BACK_SUBTITLE].text = "The Gathering";
  back.lines[BACK_FOOTER]  .text = "DECKMASTER";
  // the real lettering is not available as a font, these are the most similar ones of the Magic templates
  back.lines[BACK_TITLE]   .font = "Beleren Small Caps";
  back.lines[BACK_SUBTITLE].font = "ModMatrix";
  back.lines[BACK_FOOTER]  .font = "MagicMedieval";
  back.lines[BACK_TITLE].color = {81, 120, 125};
  back.lines[BACK_SUBTITLE].color = {186, 212, 214};
  back.lines[BACK_FOOTER]  .color = {20, 26, 22};
  return back;
}

CardBack picture_card_back() {
  CardBack back = classic_card_back();
  back.id.clear();
  back.name.clear();
  back.classic = false;
  for (auto& line : back.lines) line.text.clear();
  back.lines[BACK_FOOTER].color = back.lines[BACK_SUBTITLE].color; // there is no box behind it
  return back;
}

bool CardBack::isOriginal(CardBackLineId line) const {
  if (!classic) return false;
  static const CardBack original = classic_card_back();
  if (line == BACK_TITLE && !large_first_letter) return false;
  return lines[line] == original.lines[line];
}

// ----------------------------------------------------------------------------- : Using card backs

std::vector<CardBack> all_card_backs(CardBackStore& store) {
  std::vector<CardBack> backs = store.load();
  std::stable_sort(backs.begin(), backs.end(), [](const CardBack& a, const CardBack& b) { return a.name < b.name; });
  backs.insert(backs.begin(), classic_card_back());
  return backs;
}

CardBack find_card_back(CardBackStore& store, const std::string& id) {
  for (const CardBack& back : all_card_backs(store)) {
    if (back.id == id) return back;
  }
  return classic_card_back();
}

std::string unused_card_back_name(const std::vector<CardBack>& backs, const std::string& name) {
  auto used = [&](const std::string& candidate) {
    return std::any_of(backs.begin(), backs.end(), [&](const CardBack& back) { return back.name == candidate; });
  };
  std::string result = name;
  for (int i = 2; used(result); ++i) result = name + " " + std::to_string(i);
  return result;
}

// ----------------------------------------------------------------------------- : CardBackLibrary

void CardBackLibrary::load(const std::string& id) {
  std::vector<CardBack> new_backs = all_card_backs(store);
  size_t found = 0;
  for (size_t i = 0; i < new_backs.size(); ++i) {
    if (new_backs[i].id == id) found = i;
  }
  backs.swap(new_backs);
  selected = found;
  changed = false;
}

void CardBackLibrary::select(size_t index) {
  save();
  if (index < backs.size()) selected = index;
}

void CardBackLibrary::save() {
  if (!changed) return;
  store.save(current());
  changed = false;
}

void CardBackLibrary::add(CardBack back, const std::string& name, const std::string& picture_filename) {
  save();
  back.id.clear();
  back.name = unused_card_back_name(backs, name);
  try {
    if (picture_filename.empty()) store.save(back);
    else store.setPicture(back, picture_filename);
  } catch (...) {
    if (!back.id.empty()) store.remove(back); // it is not complete
    throw;
  }
  load(back.id);
}

void CardBackLibrary::setPicture(const std::string& filename, const PictureCrop& crop) {
  CardBack back = current();
  back.crop = crop;
  store.setPicture(back, filename);
  current() = back;
  changed = false;
}

void CardBackLibrary::removePicture() {
  CardBack back = current();
  back.crop = PictureCrop();
  store.removePicture(back);
  current() = back;
  changed = false;
}

void CardBackLibrary::remove() {
  if (!canChange()) return;
  store.remove(current());
  load(backs[selected - 1].id);
}

// ----------------------------------------------------------------------------- : Places on the classic back

/// The positions below are in pixels of a picture with this width
static const double UNIT_WIDTH = 672;
/// The part of the oval above its middle is the mirror image of the part below it, apart from the text.
/** This gives the sum of a position and the position of its mirror image. The scan of the card is not completely straight */
static double mirror_sum(double x) {
  return 934.5 - 0.018 * (x - 336);
}
/// The box of the footer starts here, it is not a part of the mirror image
static const double MIRROR_BOTTOM = 751;

struct UnitRect {
  double left, top, right, bottom;
};

// The bottom of the oval has some gems, their mirror image is just below the small letters of the title
static const UnitRect TITLE_PLACES[]    = {{64, 181, 239, 337}, {239, 181, 612, 325}};
static const UnitRect SUBTITLE_PLACES[] = {{309.5, 283, 562, 303}, {311, 303, 562, 319}, {562, 273, 603, 319}};
static const UnitRect FOOTER_PLACE      = {153, 761.5, 519, 801};

static const double TITLE_MIDDLE = 337, TITLE_TOP = 190, TITLE_WIDTH = 524, TITLE_HEIGHT = 74;
static const double FIRST_LETTER_SCALE = 1.72;
static const double SUBTITLE_MIDDLE = 437, SUBTITLE_BASELINE = 308, SUBTITLE_WIDTH = 250, SUBTITLE_HEIGHT = 22;
static const double FOOTER_MIDDLE = 336, FOOTER_BASELINE = 793, FOOTER_WIDTH = 350, FOOTER_HEIGHT = 26;

/// The inside of the oval
static const double OVAL_X = 338, OVAL_Y = 467, OVAL_WIDTH = 258, OVAL_HEIGHT = 384; // the middle, and half of the size
/// The gems are between these rows
static const double GEMS_TOP = 350, GEMS_BOTTOM = 745;

PixelSize card_back_picture_size(const CardBack& back, const PixelSize& card) {
  if (!back.classic) return card;
  const double scale = card.width / UNIT_WIDTH;
  return {max(1, (int)std::lround(2 * OVAL_WIDTH * scale)), max(1, (int)std::lround(2 * OVAL_HEIGHT * scale))};
}

PixelRect card_back_picture_place(const CardBack& back, const PixelSize& card) {
  if (!back.classic) return {0, 0, card.width, card.height};
  const double scale = card.width / UNIT_WIDTH;
  const PixelSize size = card_back_picture_size(back, card);
  return {(int)std::lround((OVAL_X - OVAL_WIDTH) * scale), (int)std::lround((OVAL_Y - OVAL_HEIGHT) * scale), size.width, size.height};
}

CardBackPlaces card_back_text_places(const CardBack& back, const PixelSize& card, const CardBackPlaces& drawn) {
  static const UnitRect ORIGINAL[] = {{64, 181, 612, 337}, {310, 275, 603, 319}, {168, 764, 504, 798}};
  const double subtitle_middle = drawn[BACK_SUBTITLE].x > 0 ? drawn[BACK_SUBTITLE].x * UNIT_WIDTH / card.width : SUBTITLE_MIDDLE;
  const UnitRect EMPTY[] = {
    {TITLE_MIDDLE - 170, TITLE_TOP, TITLE_MIDDLE + 170, TITLE_TOP + TITLE_HEIGHT},
    {subtitle_middle - SUBTITLE_WIDTH / 2, SUBTITLE_BASELINE - SUBTITLE_HEIGHT - 4, subtitle_middle + SUBTITLE_WIDTH / 2, SUBTITLE_BASELINE + 8},
    {FOOTER_PLACE.left, FOOTER_PLACE.top, FOOTER_PLACE.right, FOOTER_PLACE.bottom}};
  CardBackPlaces places = drawn;
  const double scale = card.width / UNIT_WIDTH;
  for (int i = 0; i < BACK_LINE_COUNT; ++i) {
    if (places[i].width > 0) continue;
    const UnitRect& r = back.isOriginal((CardBackLineId)i) ? ORIGINAL[i] : EMPTY[i];
    const double move_x = back.lines[i].move_x * card.width / 1000.0, move_y = back.lines[i].move_y * card.width / 1000.0;
    places[i] = {(int)std::lround(r.left * scale + move_x), (int)std::lround(r.top * scale + move_y), (int)std::lround((r.right - r.left) * scale), (int)std::lround((r.bottom - r.top) * scale)};
  }
  return places;
}

// ----------------------------------------------------------------------------- : Removing text

template <size_t N>
static bool in_places(const UnitRect (&places)[N], double x, double y) {
  return std::any_of(std::begin(places), std::end(places), [&](const UnitRect& r) { return x >= r.left && x < r.right && y >= r.top && y < r.bottom; });
}

static unsigned char to_channel(double value) {
  return (unsigned char)std::lround(min(255.0, max(0.0, value)));
}

/// Is this position in the leather border around the oval?
static bool outside_oval(double x, double y) {
  const double dx = (x - 336) / 263, dy = (y - 467) / 391;
  return dx * dx + dy * dy > 1.05;
}

/// A color with fractions
struct FloatColor {
  float c[3] = {0, 0, 0};
};

/// The color of the mirror image of a pixel
static FloatColor mirrored_pixel(const Raster& image, int x, int y) {
  const double scale = image.width / UNIT_WIDTH;
  const double from = min(MIRROR_BOTTOM, mirror_sum((x + 0.5) / scale) - (y + 0.5) / scale) * scale - 0.5;
  const int row = min(image.height - 2, max(0, (int)from));
  const float part = min(1.0f, max(0.0f, (float)(from - row)));
  const unsigned char* a = image.at(x, row), *b = image.at(x, row + 1);
  FloatColor out;
  for (int i = 0; i < 3; ++i) out.c[i] = a[i] * (1 - part) + b[i] * part;
  return out;
}

/// How much lighter or darker the leather is than its mirror image, for each column. Uses the rows from top to bottom
static std::vector<FloatColor> mirror_difference(const Raster& image, double top, double bottom) {
  const double scale = image.width / UNIT_WIDTH;
  const int first = max(0, (int)(top * scale)), last = min(image.height - 1, (int)(bottom * scale));
  std::vector<FloatColor> sums(image.width + 1); // sums of all columns to the left
  std::vector<int> counts(image.width + 1);
  for (int x = 0; x < image.width; ++x) {
    sums[x + 1] = sums[x];
    counts[x + 1] = counts[x];
    for (int y = first; y <= last; ++y) {
      const double ux = (x + 0.5) / scale, uy = (y + 0.5) / scale;
      if (!outside_oval(ux, uy) || mirror_sum(ux) - uy > MIRROR_BOTTOM) continue;
      const FloatColor mirror = mirrored_pixel(image, x, y);
      const unsigned char* c = image.at(x, y);
      const float difference[] = {(float)c[0] - mirror.c[0], (float)c[1] - mirror.c[1], (float)c[2] - mirror.c[2]};
      for (int i = 0; i < 3; ++i) sums[x + 1].c[i] += difference[i];
      ++counts[x + 1];
    }
  }
  // the average of the columns nearby on the same side, further away if there is nothing there
  const int half = image.width / 2;
  std::vector<FloatColor> out(image.width);
  for (int x = 0; x < image.width; ++x) {
    for (int radius = max(1, (int)(16 * scale)); radius < 2 * image.width; radius *= 2) {
      const int from = max(x < half ? 0 : half, x - radius), to = min(x < half ? half : image.width, x + radius + 1);
      const int count = counts[to] - counts[from];
      if (count == 0) continue;
      for (int i = 0; i < 3; ++i) out[x].c[i] = (sums[to].c[i] - sums[from].c[i]) / (float)count;
      break;
    }
  }
  return out;
}

/// Hide the title and/or subtitle, with the mirror image of the bottom half
static void remove_title(Raster& image, bool title, bool subtitle) {
  const double scale = image.width / UNIT_WIDTH;
  // first find what to keep, to make a soft edge
  const int top = max(0, (int)(170 * scale)), bottom = min(image.height, (int)(348 * scale));
  if (bottom <= top) return;
  Mask keep(image.width, bottom - top);
  for (int y = 0; y < keep.height; ++y) {
    for (int x = 0; x < keep.width; ++x) {
      const double ux = (x + 0.5) / scale, uy = (y + top + 0.5) / scale;
      const bool in_subtitle = in_places(SUBTITLE_PLACES, ux, uy);
      const bool remove = in_subtitle ? subtitle : title && in_places(TITLE_PLACES, ux, uy);
      keep.at(x, y) = remove ? 0 : 255;
    }
  }
  const std::vector<float> distance = distance_to_shape(keep);
  // the light on the leather is not the same everywhere, go from the difference above the text to the one below it
  const std::vector<FloatColor> above = mirror_difference(image, 164, 180), below = mirror_difference(image, 338, 354);
  for (int y = 0; y < keep.height; ++y) {
    const float down = min(1.0f, max(0.0f, (float)(((y + top) / scale - 180) / (338 - 180))));
    for (int x = 0; x < keep.width; ++x) {
      const float d = distance[(size_t)y * keep.width + x];
      if (d <= 0) continue;
      FloatColor mirror = mirrored_pixel(image, x, y + top);
      if (outside_oval((x + 0.5) / scale, (y + top + 0.5) / scale)) {
        for (int i = 0; i < 3; ++i) mirror.c[i] += above[x].c[i] * (1 - down) + below[x].c[i] * down;
      }
      unsigned char color[3];
      for (int i = 0; i < 3; ++i) color[i] = to_channel(mirror.c[i]);
      blend_pixel(image.at(x, y + top), {color[0], color[1], color[2]}, d / (float)(3 * scale));
    }
  }
}

/// A number from -1 to 1 that is always the same for a pixel
static float pixel_noise(int x, int y, uint32_t seed) {
  uint32_t h = (uint32_t)x * 374761393u + (uint32_t)y * 668265263u + seed * 2246822519u;
  h = (h ^ (h >> 13)) * 1274126177u;
  h ^= h >> 16;
  return (h & 0xffff) / 32767.5f - 1.0f;
}

/// Noise with spots of the given size
static float smooth_noise(float x, float y, float size, uint32_t seed) {
  x /= size;
  y /= size;
  const int xi = (int)std::floor(x), yi = (int)std::floor(y);
  float fx = x - (float)xi, fy = y - (float)yi;
  fx = fx * fx * (3 - 2 * fx);
  fy = fy * fy * (3 - 2 * fy);
  const float top    = pixel_noise(xi, yi, seed)     * (1 - fx) + pixel_noise(xi + 1, yi, seed)     * fx;
  const float bottom = pixel_noise(xi, yi + 1, seed) * (1 - fx) + pixel_noise(xi + 1, yi + 1, seed) * fx;
  return top * (1 - fy) + bottom * fy;
}

/// Fill the box of the footer with its own color
static void remove_footer(Raster& image) {
  const double scale = image.width / UNIT_WIDTH;
  const int left = (int)std::ceil(FOOTER_PLACE.left * scale), right  = min(image.width,  (int)(FOOTER_PLACE.right  * scale));
  const int top  = (int)std::ceil(FOOTER_PLACE.top  * scale), bottom = min(image.height, (int)(FOOTER_PLACE.bottom * scale));
  // the average color, the text is a lot darker
  double sum[3] = {0, 0, 0};
  int count = 0;
  for (int y = top; y < bottom; ++y) {
    for (int x = left; x < right; ++x) {
      const unsigned char* c = image.at(x, y);
      if (c[0] + c[1] + c[2] < 300) continue;
      for (int i = 0; i < 3; ++i) sum[i] += c[i];
      ++count;
    }
  }
  if (count == 0) return;
  for (int y = top; y < bottom; ++y) {
    for (int x = left; x < right; ++x) {
      const double noise = 5 * smooth_noise((float)x, (float)y, (float)(1.5 * scale), 1) + 4 * smooth_noise((float)x, (float)y, (float)(14 * scale), 2);
      unsigned char* c = image.at(x, y);
      for (int i = 0; i < 3; ++i) c[i] = to_channel(sum[i] / count + noise);
    }
  }
}

// ----------------------------------------------------------------------------- : Picture in the oval

/// About how far a position is from the edge of the oval, less than 0 is outside
static double distance_to_oval_edge(double x, double y) {
  const double dx = (x - OVAL_X) / OVAL_WIDTH, dy = (y - OVAL_Y) / OVAL_HEIGHT;
  return (1 - std::sqrt(dx * dx + dy * dy)) * OVAL_WIDTH;
}

/// Find what is on top of the leather in the oval: letters, gems, and the box of the footer
static Mask find_things_on_leather(const Raster& image, const PixelRect& area, bool title, bool gems) {
  const double scale = image.width / UNIT_WIDTH;
  Mask things(area.width, area.height);
  for (int y = 0; y < area.height; ++y) {
    const double uy = (y + area.y + 0.5) / scale;
    if (!gems && uy > GEMS_TOP && uy < GEMS_BOTTOM) continue;
    const bool text = (title && uy > 176 && uy < 345) || uy > GEMS_BOTTOM;
    for (int x = 0; x < area.width; ++x) {
      // the edge of the oval has other colors, only text goes over it
      if (!text && distance_to_oval_edge((x + area.x + 0.5) / scale, uy) < 12) continue;
      // the average color nearby, because the leather has a lot of grain
      int sum[3] = {0, 0, 0};
      for (int ny = max(0, y + area.y - 1); ny <= min(image.height - 1, y + area.y + 1); ++ny) {
        for (int nx = max(0, x + area.x - 1); nx <= min(image.width - 1, x + area.x + 1); ++nx) {
          for (int i = 0; i < 3; ++i) sum[i] += image.at(nx, ny)[i];
        }
      }
      const float r = (float)max(1, sum[0]), g = (float)sum[1] / r, b = (float)sum[2] / r;
      if (r < 9 * 88 || r > 9 * 190 || std::fabs(g - 0.63f) > 0.11f || std::fabs(b - 0.27f) > 0.16f) things.at(x, y) = 255;
    }
  }
  // fill the thin lines of leather color between the parts of a letter
  const auto gap = (float)(3 * scale);
  std::vector<float> distance = distance_to_shape(things);
  Mask outside(area.width, area.height);
  for (size_t i = 0; i < distance.size(); ++i) outside.alpha[i] = distance[i] > gap ? 255 : 0;
  distance = distance_to_shape(outside);
  for (size_t i = 0; i < distance.size(); ++i) things.alpha[i] = to_channel(255 * (distance[i] - gap + 1.5));
  return things;
}

static float blend_channel(PictureBlend blend, float below, float above) {
  if (blend == BLEND_MULTIPLY) return below * above / 255;
  if (blend == BLEND_OVERLAY) return below < 127.5f ? 2 * below * above / 255 : 255 - 2 * (255 - below) * (255 - above) / 255;
  return above;
}

/// Draw a picture on the leather in the oval
static void draw_oval_picture(Raster& image, const Raster& picture, const Mask& picture_opacity, const CardBack& back) {
  const double scale = image.width / UNIT_WIDTH;
  PixelRect area = card_back_picture_place(back, {image.width, image.height});
  area.width = picture.width;
  area.height = picture.height;
  const Mask things = find_things_on_leather(image, area, back.isOriginal(BACK_TITLE) || back.isOriginal(BACK_SUBTITLE), back.gems_on_top);
  for (int y = max(0, -area.y); y < min(area.height, image.height - area.y); ++y) {
    for (int x = max(0, -area.x); x < min(area.width, image.width - area.x); ++x) {
      const double inside = distance_to_oval_edge((x + area.x + 0.5) / scale, (y + area.y + 0.5) / scale);
      if (inside <= 0) continue;
      double opacity = min(1.0, inside / 4) * back.opacity / 100 * (255 - things.at(x, y)) / 255;
      if (!picture_opacity.empty()) opacity = opacity * picture_opacity.at(x, y) / 255;
      unsigned char* below = image.at(x + area.x, y + area.y);
      const unsigned char* above = picture.at(x, y);
      for (int i = 0; i < 3; ++i) below[i] = to_channel(below[i] + (blend_channel(back.blend, below[i], above[i]) - below[i]) * opacity);
    }
  }
}

// ----------------------------------------------------------------------------- : Drawing text

/// An outline around letters
struct Outline {
  double     radius; ///< Distance from the letters to the outside of this outline
  PixelColor color;
};

/// How to draw letters
struct LetterStyle {
  std::vector<Outline> outlines; ///< From the outside to the inside
  double texture  = 0;           ///< Strength of the spots in the color
  double lighting = 0;           ///< How much lighter the top is than the bottom
};

static const PixelColor INK = {18, 12, 8};
static const LetterStyle TITLE_STYLE = {{{5.6, INK}, {2.8, {200, 97, 47}}, {1.0, INK}}, 1.0, 0.0};
static const LetterStyle SMALL_STYLE  = {{{1.8, INK}}, 0.0, 0.25};
static const LetterStyle PRINT_STYLE  = {};

/// The grain in the letters of the original title: mostly fine, with some larger spots. The result has an average of 0 and a deviation of 1
static float letter_grain(float x, float y) {
  return 1.45f * smooth_noise(x, y, 1.9f, 5) + 1.45f * smooth_noise(0.8f * x + 0.6f * y, 0.8f * y - 0.6f * x, 1.6f, 6) + 0.75f * smooth_noise(x, y, 6, 4) + 0.75f * smooth_noise(x, y, 19, 3);
}

/// Variation between olive and blue in the original title, these spots are larger. Also has an average of 0 and a deviation of 1
static float letter_hue(float x, float y) {
  return 1.45f * smooth_noise(x, y, 5, 7) + 1.3f * smooth_noise(x, y, 14, 8) + 1.3f * smooth_noise(x, y, 34, 9);
}

/// Put a shape on another one
static void add_shape(Mask& target, const Mask& shape, int left, int top) {
  for (int y = max(0, -top); y < min(shape.height, target.height - top); ++y) {
    for (int x = max(0, -left); x < min(shape.width, target.width - left); ++x) {
      unsigned char& a = target.at(x + left, y + top);
      a = max(a, shape.at(x, y));
    }
  }
}

/// Position of text that was drawn
struct TextPlace {
  PixelRect pixels;
  double left = 0, right = 0; ///< In units, like the positions above
  double first_right = 0; ///< Right side of the large first letter
};

/// Draw letters, the top left corner of the shape comes at the given position
static void draw_shape(Raster& image, const Mask& shape, int left, int top, const LetterStyle& style, const PixelColor& color) {
  const double scale = image.width / UNIT_WIDTH;
  const int border = style.outlines.empty() ? 1 : (int)std::ceil(style.outlines.front().radius * scale) + 2;
  Mask mask(shape.width + 2 * border, shape.height + 2 * border);
  add_shape(mask, shape, border, border);
  const std::vector<float> distance = distance_to_shape(mask);
  for (int y = 0; y < mask.height; ++y) {
    const int iy = y + top - border;
    if (iy < 0 || iy >= image.height) continue;
    for (int x = 0; x < mask.width; ++x) {
      const int ix = x + left - border;
      if (ix < 0 || ix >= image.width) continue;
      unsigned char* pixel = image.at(ix, iy);
      const float d = distance[(size_t)y * mask.width + x];
      for (const Outline& outline : style.outlines) blend_pixel(pixel, outline.color, (float)(outline.radius * scale) + 0.5f - d);
      if (mask.at(x, y) == 0) continue;
      // the color of the letters themselves
      double light = 1.0, grain = 0, hue = 0;
      if (style.texture > 0) {
        grain = style.texture * letter_grain((float)(ix / scale), (float)(iy / scale));
        hue = style.texture * letter_hue((float)(ix / scale), (float)(iy / scale));
      }
      if (style.lighting > 0) light += style.lighting * (1.0 - 2.0 * y / mask.height);
      // the dark spots of the original have less red
      blend_pixel(pixel, {to_channel(color.r * (light + 0.21 * grain - 0.11 * hue)), to_channel(color.g * (light + 0.18 * grain)), to_channel(color.b * (light + 0.19 * grain + 0.05 * hue))}, mask.at(x, y) / 255.0f);
    }
  }
}

/// Split off the first letter of utf-8 text
static size_t first_letter_size(const std::string& text) {
  size_t i = min<size_t>(1, text.size());
  while (i < text.size() && ((unsigned char)text[i] & 0xC0) == 0x80) ++i;
  return i;
}

/// The title, the first letter goes below the line
static LetterShape paint_title(LetterPainter& letters, const CardBackLine& line, bool large_first_letter, int height, double scale, int& first_width) {
  first_width = 0;
  const size_t split = first_letter_size(line.text);
  if (!large_first_letter || line.text.empty()) return letters.paint(line.text, line.font, height);
  const LetterShape first = letters.paint(line.text.substr(0, split), line.font, (int)std::lround(height * FIRST_LETTER_SCALE));
  if (split == line.text.size()) {
    first_width = first.mask.width;
    return {first.mask, first.baseline - (int)std::lround(height * (FIRST_LETTER_SCALE - 1))};
  }
  const LetterShape rest  = letters.paint(line.text.substr(split), line.font, height);
  // the tops of the letters are on one line
  const int first_top = first.baseline - (int)std::lround(height * FIRST_LETTER_SCALE), rest_top = rest.baseline - height;
  const int above = max(0, max(first_top, rest_top));
  const int gap = (int)std::lround(3 * scale);
  LetterShape out;
  out.mask = Mask(first.mask.width + gap + rest.mask.width, max(above - first_top + first.mask.height, above - rest_top + rest.mask.height));
  add_shape(out.mask, first.mask, 0, above - first_top);
  add_shape(out.mask, rest.mask, first.mask.width + gap, above - rest_top);
  out.baseline = above + height;
  first_width = first.mask.width;
  return out;
}

/// Draw a line in the middle of some space, smaller if it doesn't fit
template <typename Paint>
static TextPlace draw_line(Raster& image, const CardBackLine& line, double middle, double baseline, double width, double height, const LetterStyle& style, const Paint& paint) {
  const double scale = image.width / UNIT_WIDTH;
  const int size = max(1, (int)std::lround(height * scale * line.size / 100));
  int first_width = 0;
  LetterShape shape = paint(size, first_width);
  const double available = max(1.0, width * scale);
  if (shape.mask.width > available) shape = paint(max(1, (int)(size * available / shape.mask.width)), first_width);
  if (shape.mask.empty()) return {};
  const int left = (int)std::lround(middle * scale + line.move_x * image.width / 1000.0 - shape.mask.width / 2.0);
  const int top  = (int)std::lround(baseline * scale + line.move_y * image.width / 1000.0) - shape.baseline;
  draw_shape(image, shape.mask, left, top, style, line.color);
  return {{left, top, shape.mask.width, shape.mask.height}, left / scale, (left + shape.mask.width) / scale, (left + first_width) / scale};
}

// ----------------------------------------------------------------------------- : CardBackRenderer

std::vector<double> CardBackRenderer::letterEdges(const CardBack& back, CardBackLineId id) {
  const CardBackLine& line = back.lines[id];
  if (line.text.empty()) return {0.5};
  const int height = 40; // only the proportions matter
  const auto width = [&](const std::string& text) {
    CardBackLine part = line;
    part.text = text;
    int ignored = 0;
    return (double)(id == BACK_TITLE ? paint_title(letters, part, back.large_first_letter, height, 1.0, ignored) : letters.paint(text, line.font, height)).mask.width;
  };
  const double total = max(1.0, width(line.text));
  // a letter at the end, because spaces have no shape of their own
  const std::string end = "l";
  const double end_width = letters.paint(end, line.font, height).mask.width;
  const bool one_letter = first_letter_size(line.text) == line.text.size();
  std::vector<double> edges = {0};
  for (size_t i = first_letter_size(line.text); i < line.text.size();) {
    edges.push_back(max(edges.back(), (width(line.text.substr(0, i) + end) - end_width) / total));
    i += first_letter_size(line.text.substr(i));
  }
  // there is some space after a large first letter, that is not a part of the text
  edges.push_back(one_letter ? 1.0 : max(1.0, (width(line.text + end) - end_width) / total));
  return edges;
}

Raster CardBackRenderer::render(const CardBack& back, const PixelSize& size, CardBackPlaces* places) {
  CardBackPlaces ignored;
  return render(back, size, places ? *places : ignored, true);
}

Raster CardBackRenderer::render(const CardBack& back, const PixelSize& size, CardBackPlaces& text_places, bool keep_subtitle) {
  text_places = {};
  Mask opacity;
  Raster image = back.classic ? pictures.classic(size) : pictures.picture(back, size, opacity);
  if (image.empty()) return image;
  const bool new_title = !back.isOriginal(BACK_TITLE), new_subtitle = !keep_subtitle || !back.isOriginal(BACK_SUBTITLE), new_footer = !back.isOriginal(BACK_FOOTER);
  if (back.classic) {
    if (new_title || new_subtitle) remove_title(image, new_title, new_subtitle);
    if (new_footer) remove_footer(image);
    if (!back.picture.empty() && back.opacity > 0) {
      const Raster picture = pictures.picture(back, card_back_picture_size(back, size), opacity);
      if (!picture.empty()) draw_oval_picture(image, picture, opacity, back);
    }
  }
  const CardBackLine& title = back.lines[BACK_TITLE], &subtitle = back.lines[BACK_SUBTITLE], &footer = back.lines[BACK_FOOTER];
  // the subtitle comes below the small letters of the title
  double subtitle_middle = SUBTITLE_MIDDLE, subtitle_width = SUBTITLE_WIDTH;
  if (new_title && !title.text.empty()) {
    const double height = TITLE_HEIGHT * title.size / 100;
    const double scale = image.width / UNIT_WIDTH;
    const TextPlace place = draw_line(image, title, TITLE_MIDDLE, TITLE_TOP + height, TITLE_WIDTH, TITLE_HEIGHT, TITLE_STYLE, [&](int h, int& first_width) {
      return paint_title(letters, title, back.large_first_letter, h, scale, first_width);
    });
    text_places[BACK_TITLE] = place.pixels;
    // the large first letter of a short title would cover the original subtitle, so move that
    if (!new_subtitle && place.first_right > SUBTITLE_PLACES[0].left - 6) return render(back, size, text_places, false);
    const double left = max(place.left, place.first_right + 10);
    if (place.right - left > 120) {
      subtitle_middle = (left + place.right) / 2;
      subtitle_width = place.right - left;
    } else {
      subtitle_middle = TITLE_MIDDLE;
    }
  } else if (new_title) {
    subtitle_middle = TITLE_MIDDLE;
    subtitle_width = TITLE_WIDTH;
  }
  if (new_subtitle && subtitle.text.empty()) text_places[BACK_SUBTITLE].x = (int)std::lround(subtitle_middle * image.width / UNIT_WIDTH);
  if (new_subtitle && !subtitle.text.empty()) {
    text_places[BACK_SUBTITLE] = draw_line(image, subtitle, subtitle_middle, SUBTITLE_BASELINE, subtitle_width, SUBTITLE_HEIGHT, SMALL_STYLE, [&](int h, int&) {
      return letters.paint(subtitle.text, subtitle.font, h);
    }).pixels;
  }
  if (new_footer && !footer.text.empty()) {
    text_places[BACK_FOOTER] = draw_line(image, footer, FOOTER_MIDDLE, FOOTER_BASELINE, FOOTER_WIDTH, FOOTER_HEIGHT, back.classic ? PRINT_STYLE : SMALL_STYLE, [&](int h, int&) {
      return letters.paint(footer.text, footer.font, h);
    }).pixels;
  }
  return image;
}

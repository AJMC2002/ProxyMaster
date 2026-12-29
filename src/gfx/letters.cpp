//+----------------------------------------------------------------------------+
//| Description:  Magic Set Editor - Program to make card games                |
//| Copyright:    (C) Twan van Laarhoven and the other MSE developers          |
//| License:      GNU General Public License 2 or later (see file COPYING)     |
//+----------------------------------------------------------------------------+

// ----------------------------------------------------------------------------- : Includes

#include <util/prec.hpp>
#include <gfx/letters.hpp>

// ----------------------------------------------------------------------------- : FontLetterPainter

/// Draw text in white on black, with some space around it
static LetterShape draw_text(const String& text, const std::string& font_name, int font_size) {
  const wxFont font(wxFontInfo(wxSize(0, max(1, font_size))).FaceName(String::FromUTF8(font_name)));
  wxBitmap measure_bitmap(1, 1, 24);
  wxMemoryDC dc(measure_bitmap);
  dc.SetFont(font);
  int width = 0, height = 0, descent = 0;
  dc.GetTextExtent(text, &width, &height, &descent);
  // decorations of letters can be outside their box
  const int border = font_size / 2 + 2;
  wxBitmap bitmap(width + 2 * border, height + 2 * border, 24);
  dc.SelectObject(bitmap);
  dc.SetBackground(*wxBLACK_BRUSH);
  dc.Clear();
  dc.SetTextForeground(*wxWHITE);
  dc.SetBackgroundMode(wxBRUSHSTYLE_TRANSPARENT);
  dc.DrawText(text, border, border);
  dc.SelectObject(wxNullBitmap);
  const Image image = bitmap.ConvertToImage();
  LetterShape shape;
  shape.mask = Mask(image.GetWidth(), image.GetHeight());
  shape.baseline = border + height - descent;
  const Byte* data = image.GetData();
  for (size_t i = 0; i < shape.mask.alpha.size(); ++i) shape.mask.alpha[i] = data[3 * i + 1];
  return shape;
}

/// Remove the empty space around a shape
static LetterShape trim(const LetterShape& shape) {
  const Mask& mask = shape.mask;
  int left = mask.width, right = -1, top = mask.height, bottom = -1;
  for (int y = 0; y < mask.height; ++y) {
    for (int x = 0; x < mask.width; ++x) {
      if (mask.at(x, y) == 0) continue;
      left = min(left, x);
      right = max(right, x);
      top = min(top, y);
      bottom = max(bottom, y);
    }
  }
  if (right < 0) return {};
  LetterShape out;
  out.mask = Mask(right - left + 1, bottom - top + 1);
  out.baseline = shape.baseline - top;
  for (int y = 0; y < out.mask.height; ++y) {
    std::copy_n(&mask.at(left, y + top), out.mask.width, &out.mask.at(0, y));
  }
  return out;
}

double FontLetterPainter::fontScale(const std::string& font) {
  auto known = font_scales.find(font);
  if (known != font_scales.end()) return known->second;
  const int size = 200;
  const LetterShape capital = trim(draw_text(_("H"), font, size));
  return font_scales[font] = capital.baseline > 0 ? (double)size / capital.baseline : 1.4;
}

LetterShape FontLetterPainter::paint(const std::string& text, const std::string& font, int capital_height) {
  const String string = String::FromUTF8(text);
  if (string.empty()) return {};
  return trim(draw_text(string, font, max(1, (int)lround(capital_height * fontScale(font)))));
}

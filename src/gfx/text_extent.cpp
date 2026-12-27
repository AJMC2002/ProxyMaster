//+----------------------------------------------------------------------------+
//| Description:  Magic Set Editor - Program to make card games                |
//| Copyright:    (C) Twan van Laarhoven and the other MSE developers          |
//| License:      GNU General Public License 2 or later (see file COPYING)     |
//+----------------------------------------------------------------------------+

// ----------------------------------------------------------------------------- : Includes

#include <util/prec.hpp>
#include <gfx/text_extent.hpp>
#include <unordered_map>
#ifdef __WXGTK__
#  include <wx/graphics.h>
#  include <pango/pangocairo.h>
#endif

// ----------------------------------------------------------------------------- : Remembered sizes

const size_t MAX_REMEMBERED = 400000; // characters, this takes about 25 MB

struct KnownText {
  uint32_t id;
  int width = -1, height = -1; ///< -1 if not measured yet
};

/// Texts are stored as a tree: the key is the id of the text before the last character, and that character
static std::unordered_map<uint64_t, KnownText> known_texts;
static std::unordered_map<std::string, uint32_t> known_fonts;
static uint32_t next_id = 1;

void clear_text_extents() {
  known_texts.clear();
  known_fonts.clear();
}

/// Everything that has an influence on the size of text. Empty if that is not known
static std::string font_key(const wxDC& dc) {
#ifdef __WXGTK__
  if (!wxThread::IsMain()) return std::string();
  wxGraphicsContext* graphics = dc.GetGraphicsContext();
  cairo_t* cairo = graphics ? static_cast<cairo_t*>(graphics->GetNativeContext()) : nullptr;
  if (!cairo) return std::string();
  // For example, windows and images can use other settings for making text sharper
  cairo_font_options_t* options = cairo_font_options_create();
  cairo_get_font_options(cairo, options);
  unsigned long own_options = cairo_font_options_hash(options);
  cairo_surface_get_font_options(cairo_get_target(cairo), options);
  unsigned long surface_options = cairo_font_options_hash(options);
  cairo_font_options_destroy(options);
  cairo_matrix_t m;
  cairo_get_matrix(cairo, &m);
  double dpi = pango_cairo_font_map_get_resolution(PANGO_CAIRO_FONT_MAP(pango_cairo_font_map_get_default()));
  char settings[200];
  snprintf(settings, sizeof(settings), "%lx %lx %g %g %g %g %g ", own_options, surface_options, dpi, m.xx, m.xy, m.yx, m.yy);
  return settings + dc.GetFont().GetNativeFontInfoDesc().ToStdString(wxConvUTF8);
#else
  return std::string();
#endif
}

// ----------------------------------------------------------------------------- : TextMeasurer

TextMeasurer::TextMeasurer(const wxDC& dc)
  : dc(dc) {
  const std::string key = font_key(dc);
  remember = !key.empty();
  if (!remember) return;
  if (known_texts.size() > MAX_REMEMBERED) clear_text_extents();
  uint32_t& id = known_fonts[key];
  if (id == 0) id = next_id++;
  font = id;
}

void TextMeasurer::start() {
  node = font;
  known = nullptr;
}

void TextMeasurer::next(Char c) {
  if (!remember) return;
  auto added = known_texts.try_emplace((uint64_t(node) << 32) | uint32_t(c), KnownText{next_id});
  if (added.second) ++next_id;
  node = added.first->second.id;
  known = &added.first->second; // stays valid when others are added
}

wxSize TextMeasurer::currentSize(const String& text, size_t length) {
  KnownText* k = static_cast<KnownText*>(known);
  if (k && k->width >= 0) return wxSize(k->width, k->height);
  wxSize size = measure(text.substr(0, length));
  if (k) {
    k->width = size.x;
    k->height = size.y;
  }
  return size;
}

wxSize TextMeasurer::size(const String& text) {
  start();
  for (size_t i = 0; i < text.size(); ++i) next(text.GetChar(i));
  return currentSize(text, text.size());
}

wxSize TextMeasurer::measure(const String& text) {
  int w, h;
  dc.GetTextExtent(text, &w, &h);
#ifdef __WXGTK__
  // HACK: Some fonts don't get the descender height set correctly.
  if (char_height < 0) char_height = dc.GetCharHeight();
  if (char_height != h) h += h - char_height;
#endif
  return wxSize(w, h);
}

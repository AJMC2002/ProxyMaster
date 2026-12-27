//+----------------------------------------------------------------------------+
//| Description:  Magic Set Editor - Program to make card games                |
//| Copyright:    (C) Twan van Laarhoven and the other MSE developers          |
//| License:      GNU General Public License 2 or later (see file COPYING)     |
//+----------------------------------------------------------------------------+

// ----------------------------------------------------------------------------- : Includes

#include <util/prec.hpp>
#include <render/text/element.hpp>
#include <data/font.hpp>

// ----------------------------------------------------------------------------- : FontTextElement

void FontTextElement::draw(RotatedDC& dc, double scale, const RealRect& rect, const double* xs, DrawWhat what, size_t start, size_t end, bool native_look) const {
  if ((what & draw_as) != draw_as) return; // don't draw
  // text
  String text = content.substr(start - this->start, end - start);
  if (!text.empty() && text.GetChar(text.size() - 1) == _('\n')) {
    text = text.substr(0, text.size() - 1); // don't draw last \n
  }
  // draw
  Color font_color = font->color;
  RealSize margin(0, 0);
  if (native_look) {
    font->color = wxSystemSettings::GetColour(wxSYS_COLOUR_WINDOWTEXT);
    margin = RealSize(1., 0);
  }
  dc.SetFont(*font, scale);
  dc.DrawTextWithShadowOrStroke(text, *font, rect.position() + margin);
  if (native_look) font->color = font_color;
}

void FontTextElement::getCharInfo(RotatedDC& dc, double scale, vector<CharInfo>& out) const {
  // font
  dc.SetFont(*font, scale);
  // find sizes & breaks
  double prev_width = 0;
  size_t line_start = start; // start of the current line
  vector<RealSize> sizes;    // of the current line, up to and including each character
  for (size_t i = start ; i < end ; ++i) {
    Char c = content.GetChar(i - this->start);
    if (c == _('\n')) {
      out.push_back(CharInfo(RealSize(0, dc.GetCharHeight()), break_style, draw_as == DRAW_ACTIVE));
      line_start = i + 1;
      sizes.clear();
      prev_width = 0;
    } else {
      if (sizes.empty()) {
        size_t line_end = min(content.find(_('\n'), i - this->start), end - this->start);
        sizes = dc.GetPrefixExtents(content.substr(line_start - this->start, line_end - (line_start - this->start)));
      }
      RealSize s = sizes[i - line_start];
      out.push_back(CharInfo(
        RealSize(s.width - prev_width, s.height),
        c == _(' ') ? LineBreak::SPACE : LineBreak::MAYBE,
        draw_as == DRAW_ACTIVE, // from <soft> tag
        c == wxChar(0x2022) //bullet point character
      ));
      prev_width = s.width;
    }
  }
}

double FontTextElement::minScale() const {
  return min(font->size(), font->scale_down_to) / max(0.01, font->size());
}
double FontTextElement::scaleStep() const {
  return 1. / max(font->size() * 4, 1.);
}

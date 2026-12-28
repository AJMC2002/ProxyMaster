//+----------------------------------------------------------------------------+
//| Description:  Magic Set Editor - Program to make card games                |
//| Copyright:    (C) Twan van Laarhoven and the other MSE developers          |
//| License:      GNU General Public License 2 or later (see file COPYING)     |
//+----------------------------------------------------------------------------+

// ----------------------------------------------------------------------------- : Includes

#include <util/prec.hpp>
#include <render/value/information.hpp>
#include <render/card/viewer.hpp>

// ----------------------------------------------------------------------------- : InfoValueViewer

IMPLEMENT_VALUE_VIEWER(Info);

void InfoValueViewer::draw(RotatedDC& dc) {
  dc.SetPen(*wxTRANSPARENT_PEN);
  if (nativeLook()) {
    dc.SetTextForeground(wxSystemSettings::GetColour(wxSYS_COLOUR_WINDOWTEXT));
    dc.SetBrush(*wxTRANSPARENT_BRUSH);
    dc.SetFont(wxNORMAL_FONT->Scaled(1.3f));
  } else {
    dc.SetTextForeground(style().font.color);
    dc.SetBrush(style().background_color);
    dc.SetFont(style().font, 1.0);
  }
  // draw background
  RealRect rect = dc.getInternalRect();
  dc.DrawRectangle(rect.grow(2));
  // draw text
  if (!nativeLook()) {
    rect = rect.move(
      style().padding_left,
      style().padding_top,
      -style().padding_left - style().padding_right,
      -style().padding_top - style().padding_bottom);
  }
  const Alignment alignment = nativeLook() ? (Alignment)(ALIGN_BOTTOM | ALIGN_LEFT) : style().alignment;
  // for some reason, while inside the style tab, this value is empty
  // so as a hack for now, if the value is empty, go fetch the caption instead
  if (value().value.empty()) {
    RealSize size = dc.GetTextExtent(field().caption.get());
    dc.DrawText(field().caption.get(), align_in_rect(alignment, size, rect));
  }
  // this is what should happen
  else {
    RealSize size = dc.GetTextExtent(value().value);
    dc.DrawText(value().value, align_in_rect(alignment, size, rect));
  }
}

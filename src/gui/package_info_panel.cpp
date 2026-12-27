//+----------------------------------------------------------------------------+
//| Description:  Magic Set Editor - Program to make card games                |
//| Copyright:    (C) Twan van Laarhoven and the other MSE developers          |
//| License:      GNU General Public License 2 or later (see file COPYING)     |
//+----------------------------------------------------------------------------+

// ----------------------------------------------------------------------------- : Includes

#include <util/prec.hpp>
#include <gui/package_info_panel.hpp>
#include <gui/loading_picture.hpp>
#include <wx/dcbuffer.h>
#include <wx/tokenzr.h>

// ----------------------------------------------------------------------------- : PackageInfoPanel

const wxSize LOADING_SIZE(75, 105); // most images of card frames are about this size
const int border = 8;

PackageInfoPanel::PackageInfoPanel(Window* parent, int direction)
  : wxPanel(parent, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxBORDER_THEME)
  , direction(direction)
  , loading_image(new LoadingPicture(this, LOADING_SIZE)) {}

void PackageInfoPanel::setInfo(const Image& image, const String& title, const vector<String>& lines, bool loading) {
  this->image = image.Ok() ? Bitmap(image) : Bitmap();
  this->title = title;
  this->lines = lines;
  this->loading = loading;
  if (loading) loading_image->start();
  else loading_image->stop();
  Refresh(false);
}

void PackageInfoPanel::onPaint(wxPaintEvent&) {
  wxBufferedPaintDC dc(this);
  try {
    draw(dc);
  }
  CATCH_ALL_ERRORS(false); // don't show message boxes in onPaint!
}
void PackageInfoPanel::onSize(wxSizeEvent& ev) {
  const wxSize cs = GetClientSize();
  if (direction == wxVERTICAL) loading_image->Move((cs.x - LOADING_SIZE.x) / 2, border);
  else loading_image->Move(border, (cs.y - LOADING_SIZE.y) / 2);
  Refresh(false);
  ev.Skip();
}
void PackageInfoPanel::draw(DC& dc) {
  wxSize cs = GetClientSize();
  dc.SetPen(*wxTRANSPARENT_PEN);
  dc.SetBrush(wxSystemSettings::GetColour(wxSYS_COLOUR_WINDOW));
  dc.SetTextForeground(wxSystemSettings::GetColour(wxSYS_COLOUR_WINDOWTEXT));
  dc.DrawRectangle(0, 0, cs.x, cs.y);
  int x = border, y = border;
  if (image.Ok() && direction == wxVERTICAL) {
    dc.DrawBitmap(image, max(x, (cs.x - image.GetWidth()) / 2), y);
    y += image.GetHeight() + 2 * border;
  } else if (image.Ok()) {
    dc.DrawBitmap(image, x, max(y, (cs.y - image.GetHeight()) / 2));
    x += image.GetWidth() + 2 * border;
  }
  if (loading && direction == wxVERTICAL) {
    y += LOADING_SIZE.y + 2 * border; // leave the space, so the text doesn't move when the image is there
  } else if (loading) {
    x += LOADING_SIZE.x + 2 * border;
  }
  const int width = cs.x - x - border;
  if (width <= 0) return;
  // Draw text on as many lines as needed
  auto draw_text = [&](const String& text, int space_after) {
    String line;
    auto draw_line = [&] {
      dc.DrawText(line, x, y);
      y += dc.GetCharHeight() + 2;
      line.clear();
    };
    wxStringTokenizer words(text, _(" "));
    while (words.HasMoreTokens()) {
      String word = words.GetNextToken();
      if (!line.empty()) {
        if (dc.GetTextExtent(line + _(" ") + word).x <= width) line += _(" ");
        else draw_line();
      }
      // names of files can be longer than a line
      for (auto c : word) {
        if (!line.empty() && dc.GetTextExtent(line + c).x > width) draw_line();
        line += c;
      }
    }
    draw_line();
    y += space_after;
  };
  dc.SetFont(GetFont().Scaled(1.3f).Bold());
  draw_text(title, 4);
  dc.SetFont(GetFont());
  FOR_EACH_CONST(text, lines) draw_text(text, 2);
}

wxSize PackageInfoPanel::DoGetBestSize() const {
  if (direction == wxVERTICAL) return wxSize(280, 400);
  return wxSize(200, max(158, 8 * (GetCharHeight() + 3) + 16));
}

BEGIN_EVENT_TABLE(PackageInfoPanel, wxPanel)
EVT_PAINT(PackageInfoPanel::onPaint)
EVT_SIZE(PackageInfoPanel::onSize)
END_EVENT_TABLE()

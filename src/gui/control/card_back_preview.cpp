//+----------------------------------------------------------------------------+
//| Description:  Magic Set Editor - Program to make card games                |
//| Copyright:    (C) Twan van Laarhoven and the other MSE developers          |
//| License:      GNU General Public License 2 or later (see file COPYING)     |
//+----------------------------------------------------------------------------+

// ----------------------------------------------------------------------------- : Includes

#include <util/prec.hpp>
#include <gui/control/card_back_preview.hpp>
#include <data/card_back_files.hpp>
#include <wx/dcbuffer.h>

// ----------------------------------------------------------------------------- : CardBackPreview

CardBackPreview::CardBackPreview(Window* parent, CardBackLibrary& library, CardBackPictures& pictures, LetterPainter& letters, const std::function<void()>& on_move)
  : wxPanel(parent, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxBORDER_NONE | wxFULL_REPAINT_ON_RESIZE)
  , library(library)
  , renderer(pictures, letters)
  , on_move(on_move) {
  SetBackgroundStyle(wxBG_STYLE_PAINT);
  Bind(wxEVT_PAINT, [this](wxPaintEvent&) { paint(); });
  Bind(wxEVT_LEFT_DOWN, &CardBackPreview::onLeftDown, this);
  Bind(wxEVT_LEFT_UP, [this](wxMouseEvent&) { stopDragging(); });
  Bind(wxEVT_MOUSE_CAPTURE_LOST, [this](wxMouseCaptureLostEvent&) { dragging = -1; });
  Bind(wxEVT_MOTION, &CardBackPreview::onMotion, this);
}

void CardBackPreview::update() {
  bitmap = wxBitmap();
  Refresh(false);
}

wxRect CardBackPreview::cardRect() const {
  const wxSize size = GetClientSize();
  const double scale = min(size.x / (double)CARD_BACK_WIDTH, size.y / (double)CARD_BACK_HEIGHT);
  const int width = max(1, (int)(CARD_BACK_WIDTH * scale)), height = max(1, (int)(CARD_BACK_HEIGHT * scale));
  return wxRect((size.x - width) / 2, (size.y - height) / 2, width, height);
}

void CardBackPreview::paint() {
  wxAutoBufferedPaintDC dc(this);
  dc.SetBackground(wxBrush(GetBackgroundColour()));
  dc.Clear();
  const wxRect rect = cardRect();
  const double pixels = GetContentScaleFactor();
  const PixelSize size = {(int)lround(rect.width * pixels), (int)lround(rect.height * pixels)};
  if (!bitmap.IsOk() || bitmap.GetWidth() != size.width || bitmap.GetHeight() != size.height) {
    const Image image = raster_to_image(renderer.render(library.current(), size, &places));
    if (!image.IsOk()) {
      dc.SetPen(wxSystemSettings::GetColour(wxSYS_COLOUR_GRAYTEXT));
      dc.SetBrush(*wxTRANSPARENT_BRUSH);
      dc.DrawRoundedRectangle(rect, rect.width * 0.05);
      dc.SetFont(GetFont());
      dc.SetTextForeground(GetForegroundColour());
      dc.DrawLabel(_LABEL_("card back not available"), rect, wxALIGN_CENTER);
      return;
    }
    bitmap = wxBitmap(image);
    bitmap.SetScaleFactor(pixels);
  }
  dc.DrawBitmap(bitmap, rect.GetPosition());
}

int CardBackPreview::findLine(const wxPoint& pos) const {
  if (!library.canChange() || !bitmap.IsOk()) return -1;
  const wxPoint origin = cardRect().GetPosition();
  const double pixels = GetContentScaleFactor();
  const int x = (int)((pos.x - origin.x) * pixels), y = (int)((pos.y - origin.y) * pixels);
  for (int i = BACK_LINE_COUNT - 1; i >= 0; --i) {
    const PixelRect& r = places[i];
    if (r.width > 0 && wxRect(r.x, r.y, r.width, r.height).Inflate(4).Contains(x, y)) return i;
  }
  return -1;
}

void CardBackPreview::onLeftDown(wxMouseEvent& ev) {
  dragging = findLine(ev.GetPosition());
  if (dragging < 0) return;
  const CardBackLine& line = library.current().lines[dragging];
  drag_start = ev.GetPosition();
  start_x = line.move_x;
  start_y = line.move_y;
  CaptureMouse();
}

void CardBackPreview::onMotion(wxMouseEvent& ev) {
  if (dragging < 0) {
    SetCursor(findLine(ev.GetPosition()) >= 0 ? wxCursor(wxCURSOR_SIZING) : wxNullCursor);
    return;
  }
  CardBackLine& line = library.current().lines[dragging];
  const double units = 1000.0 / cardRect().width;
  const wxPoint delta = ev.GetPosition() - drag_start;
  line.move_x = min(1000, max(-1000, start_x + (int)lround(delta.x * units)));
  line.move_y = min(1400, max(-1400, start_y + (int)lround(delta.y * units)));
  update();
  on_move();
}

void CardBackPreview::stopDragging() {
  dragging = -1;
  if (HasCapture()) ReleaseMouse();
}

//+----------------------------------------------------------------------------+
//| Description:  Magic Set Editor - Program to make card games                |
//| Copyright:    (C) Twan van Laarhoven and the other MSE developers          |
//| License:      GNU General Public License 2 or later (see file COPYING)     |
//+----------------------------------------------------------------------------+

// ----------------------------------------------------------------------------- : Includes

#include <util/prec.hpp>
#include <gui/control/card_back_preview.hpp>
#include <data/card_back_files.hpp>
#include <gui/util.hpp>
#include <wx/dcbuffer.h>
#include <wx/dcgraph.h>
#include <wx/dnd.h>

// ----------------------------------------------------------------------------- : CardBackPreview

const int CURSOR_BLINK = 530; // milliseconds
const int MOVE_DISTANCE = 5;  // the mouse has to move this far before text moves

/// Lets the user drop a picture on the card
class CardBackDropTarget : public wxFileDropTarget {
public:
  CardBackDropTarget(Window* window, const std::function<void(const String&)>& on_drop)
    : window(window)
    , on_drop(on_drop) {}
  bool OnDropFiles(wxCoord, wxCoord, const wxArrayString& files) override {
    if (files.empty()) return false;
    // not directly, because this opens a window
    window->CallAfter([on_drop = on_drop, file = files[0]] { on_drop(file); });
    return true;
  }

private:
  Window* window;
  std::function<void(const String&)> on_drop;
};

CardBackPreview::CardBackPreview(Window* parent, CardBackLibrary& library, CardBackPictures& pictures, LetterPainter& letters, const CardBackPreviewEvents& events)
  : wxPanel(parent, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxBORDER_NONE | wxFULL_REPAINT_ON_RESIZE)
  , library(library)
  , renderer(pictures, letters)
  , events(events) {
  SetBackgroundStyle(wxBG_STYLE_PAINT);
  SetDropTarget(new CardBackDropTarget(this, events.picture));
  Bind(wxEVT_PAINT, [this](wxPaintEvent&) { paint(); });
  Bind(wxEVT_IDLE, &CardBackPreview::onIdle, this);
  Bind(wxEVT_LEFT_DOWN, &CardBackPreview::onLeftDown, this);
  Bind(wxEVT_LEFT_UP, &CardBackPreview::onLeftUp, this);
  Bind(wxEVT_LEFT_DCLICK, &CardBackPreview::onLeftDClick, this);
  Bind(wxEVT_RIGHT_UP, &CardBackPreview::onRightUp, this);
  Bind(wxEVT_MOTION, &CardBackPreview::onMotion, this);
  Bind(wxEVT_LEAVE_WINDOW, [this](wxMouseEvent&) {
    mouse_inside = false;
    setHovered(NOTHING);
    Refresh(false);
  });
  Bind(wxEVT_MOUSE_CAPTURE_LOST, [this](wxMouseCaptureLostEvent&) { pressed = NOTHING; moving = false; });
  cursor_timer.Bind(wxEVT_TIMER, [this](wxTimerEvent&) {
    cursor_visible = !cursor_visible;
    Refresh(false);
  });
}

void CardBackPreview::setTextFields(const CardBackTextFields& fields) {
  this->fields = fields;
}

void CardBackPreview::update() {
  bitmap = wxBitmap();
  typing = NOTHING; // find the cursor again, the text can be different
  Refresh(false);
}

// ----------------------------------------------------------------------------- : CardBackPreview : Parts

wxRect CardBackPreview::cardRect() const {
  const wxSize size = GetClientSize();
  const double scale = min(size.x / (double)CARD_BACK_WIDTH, size.y / (double)CARD_BACK_HEIGHT);
  const int width = max(1, (int)(CARD_BACK_WIDTH * scale)), height = max(1, (int)(CARD_BACK_HEIGHT * scale));
  return wxRect((size.x - width) / 2, (size.y - height) / 2, width, height);
}

wxRect CardBackPreview::partRect(int part) const {
  if (part == NOTHING || !bitmap.IsOk()) return wxRect();
  const PixelSize size = {bitmap.GetWidth(), bitmap.GetHeight()};
  const CardBack& back = library.current();
  const PixelRect r = part == PICTURE ? card_back_picture_place(back, size) : card_back_text_places(back, size, drawn)[part];
  const double pixels = GetContentScaleFactor();
  const wxPoint origin = cardRect().GetPosition();
  return wxRect(origin.x + (int)(r.x / pixels), origin.y + (int)(r.y / pixels), (int)(r.width / pixels), (int)(r.height / pixels));
}

int CardBackPreview::findPart(const wxPoint& pos) const {
  if (!bitmap.IsOk()) return NOTHING;
  for (int i = BACK_LINE_COUNT - 1; i >= 0; --i) {
    if (canType(i) && partRect(i).Inflate(3).Contains(pos)) return i;
  }
  const wxRect r = partRect(PICTURE);
  if (!r.Contains(pos)) return NOTHING;
  if (!library.current().classic) return PICTURE;
  const double x = (pos.x - r.x) * 2.0 / r.width - 1, y = (pos.y - r.y) * 2.0 / r.height - 1;
  return x * x + y * y <= 1 ? PICTURE : NOTHING;
}

bool CardBackPreview::canType(int part) const {
  return part >= 0 && part < BACK_LINE_COUNT && fields[part] && fields[part]->IsEnabled();
}

long CardBackPreview::findLetter(int line, int x) {
  const wxRect r = partRect(line);
  const double pos = (x - r.x) / (double)max(1, r.width);
  const std::vector<double> letters = renderer.letterEdges(library.current(), (CardBackLineId)line);
  const auto closest = std::min_element(letters.begin(), letters.end(), [&](double a, double b) { return std::fabs(a - pos) < std::fabs(b - pos); });
  return (long)(closest - letters.begin());
}

void CardBackPreview::setHovered(int part) {
  if (part == hovered) return;
  hovered = part;
  SetCursor(part == PICTURE || part == NOTHING ? wxNullCursor : wxCursor(wxCURSOR_IBEAM));
  if (part == PICTURE && typing == NOTHING) SetToolTip(_HELP_("card back picture"));
  else UnsetToolTip();
  set_status_text(this, part == NOTHING ? String() : part == PICTURE ? _HELP_("card back picture") : _HELP_("card back text"));
  Refresh(false);
}

// ----------------------------------------------------------------------------- : CardBackPreview : Drawing

void CardBackPreview::paint() {
  wxAutoBufferedPaintDC dc(this);
  dc.SetBackground(wxBrush(GetBackgroundColour()));
  dc.Clear();
  const wxRect rect = cardRect();
  const double pixels = GetContentScaleFactor();
  const PixelSize size = {(int)lround(rect.width * pixels), (int)lround(rect.height * pixels)};
  if (!bitmap.IsOk() || bitmap.GetWidth() != size.width || bitmap.GetHeight() != size.height) {
    const Image image = raster_to_image(renderer.render(library.current(), size, &drawn));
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
  drawOutlines(dc);
  drawCursor(dc);
}

void CardBackPreview::drawOutlines(wxDC& dc) {
  dc.SetBrush(*wxTRANSPARENT_BRUSH);
  const auto outline = [&](int part, const wxPen& pen) {
    dc.SetPen(pen);
    if (part == PICTURE && library.current().classic) dc.DrawEllipse(partRect(part));
    else if (part == PICTURE) dc.DrawRectangle(partRect(part).Deflate(2));
    else dc.DrawRectangle(partRect(part).Inflate(3));
  };
  // the same as for the fields on the front, see ValueViewer::drawFieldBorder
  for (int i = 0; i < BACK_LINE_COUNT; ++i) {
    if (!canType(i)) continue;
    if (i == typing) {
      outline(i, wxPen(Color(0, 128, 255), 1));
    } else if (mouse_inside && i != hovered) {
      outline(i, wxPen(Color(0, 0, 0), 1));
      outline(i, wxPen(Color(255, 255, 255), 1, wxPENSTYLE_DOT));
    }
  }
  if (hovered != NOTHING && hovered != typing) {
    outline(hovered, wxPen(Color(255, 255, 255), 4));
    outline(hovered, wxPen(Color(0, 110, 230), 2));
  }
}

void CardBackPreview::drawCursor(wxDC& dc) {
  if (typing == NOTHING || edges.empty()) return;
  const wxRect r = partRect(typing);
  const auto position = [&](long letter) { return r.x + (int)lround(edges[min((size_t)max(0L, letter), edges.size() - 1)] * r.width); };
  if (select_from != select_to) {
    const int left = position(select_from), right = position(select_to);
    wxGraphicsContext* context = wxGraphicsContext::CreateFromUnknownDC(dc);
    if (!context) return;
    wxGCDC blended(context);
    blended.SetPen(*wxTRANSPARENT_PEN);
    blended.SetBrush(Color(0, 128, 255, 110));
    blended.DrawRectangle(left, r.y, max(1, right - left), r.height);
  } else if (cursor_visible) {
    // readable on light and dark backgrounds
    dc.SetPen(*wxTRANSPARENT_PEN);
    dc.SetBrush(*wxBLACK_BRUSH);
    dc.DrawRectangle(position(select_to) - 1, r.y - 1, 4, r.height + 2);
    dc.SetBrush(*wxWHITE_BRUSH);
    dc.DrawRectangle(position(select_to), r.y, 2, r.height);
  }
}

void CardBackPreview::onIdle(wxIdleEvent& ev) {
  ev.Skip();
  int now_typing = NOTHING;
  long from = 0, to = 0;
  const wxWindow* focus = wxWindow::FindFocus();
  for (int i = 0; i < BACK_LINE_COUNT; ++i) {
    if (!focus || fields[i] != focus || !canType(i)) continue;
    now_typing = i;
    fields[i]->GetSelection(&from, &to);
    if (from == to) from = to = fields[i]->GetInsertionPoint();
  }
  if (now_typing == typing && from == select_from && to == select_to) return;
  if (now_typing == NOTHING) cursor_timer.Stop();
  else if (now_typing != typing) edges = renderer.letterEdges(library.current(), (CardBackLineId)now_typing);
  typing = now_typing;
  select_from = from;
  select_to = to;
  if (typing != NOTHING) {
    UnsetToolTip(); // it would cover the text
    cursor_visible = true;
    cursor_timer.Start(CURSOR_BLINK);
  }
  Refresh(false);
}

// ----------------------------------------------------------------------------- : CardBackPreview : Mouse

void CardBackPreview::onLeftDown(wxMouseEvent& ev) {
  pressed = findPart(ev.GetPosition());
  moving = false;
  if (!canType(pressed)) {
    pressed = NOTHING;
    return;
  }
  press_pos = ev.GetPosition();
  const CardBackLine& line = library.current().lines[pressed];
  start_x = line.move_x;
  start_y = line.move_y;
  const long letter = findLetter(pressed, press_pos.x);
  fields[pressed]->SetFocus();
  fields[pressed]->SetInsertionPoint(letter);
  CaptureMouse();
}

void CardBackPreview::onLeftUp(wxMouseEvent&) {
  pressed = NOTHING;
  moving = false;
  if (HasCapture()) ReleaseMouse();
}

void CardBackPreview::onLeftDClick(wxMouseEvent& ev) {
  const int part = findPart(ev.GetPosition());
  if (canType(part)) {
    fields[part]->SetFocus();
    fields[part]->SelectAll();
  } else if (part == PICTURE) {
    events.picture(String());
  }
}

void CardBackPreview::onRightUp(wxMouseEvent&) {
  events.menu();
}

void CardBackPreview::onMotion(wxMouseEvent& ev) {
  if (!mouse_inside) {
    mouse_inside = true;
    Refresh(false);
  }
  if (pressed == NOTHING) {
    setHovered(findPart(ev.GetPosition()));
    return;
  }
  const wxPoint delta = ev.GetPosition() - press_pos;
  // the original letters are a part of the picture, they can't be moved
  if (drawn[pressed].width == 0) return;
  if (!moving && abs(delta.x) < MOVE_DISTANCE && abs(delta.y) < MOVE_DISTANCE) return;
  moving = true;
  CardBackLine& line = library.current().lines[pressed];
  const double units = 1000.0 / cardRect().width;
  line.move_x = min(1000, max(-1000, start_x + (int)lround(delta.x * units)));
  line.move_y = min(1400, max(-1400, start_y + (int)lround(delta.y * units)));
  update();
  events.moved();
}

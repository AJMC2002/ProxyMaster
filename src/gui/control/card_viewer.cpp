//+----------------------------------------------------------------------------+
//| Description:  Magic Set Editor - Program to make card games                |
//| Copyright:    (C) Twan van Laarhoven and the other MSE developers          |
//| License:      GNU General Public License 2 or later (see file COPYING)     |
//+----------------------------------------------------------------------------+

// ----------------------------------------------------------------------------- : Includes

#include <util/prec.hpp>
#include <gui/control/card_viewer.hpp>
#include <gui/control/image_card_list.hpp>
#include <gui/set/cards_panel.hpp>
#include <gui/util.hpp>
#include <data/stylesheet.hpp>
#include <data/settings.hpp>
#include <render/value/viewer.hpp>
#include <gfx/gfx.hpp>
#include <wx/dcbuffer.h>
#include <util/window_id.hpp>

// ----------------------------------------------------------------------------- : Events

DEFINE_EVENT_TYPE(EVENT_SIZE_CHANGE);

// ----------------------------------------------------------------------------- : CardViewer

CardViewer::CardViewer(Window* parent, int id, long style)
  : wxControl(parent, id, wxDefaultPosition, wxDefaultSize, style)
  , up_to_date(false), is_focused(true), redraw_pending(false), full_repaint(false)
{
  redraw_timer.SetOwner(this, ID_REDRAW_TIMER);
  SetBackgroundStyle(wxBG_STYLE_PAINT);
}

wxSize CardViewer::DoGetBestSize() const {
  wxSize ws = GetSize(), cs = GetClientSize();
  if (set) {
    if (!stylesheet) stylesheet = set->stylesheet;
    return cardSize(getZoom()) + ws - cs;
  }
  return cs;
}

/// The size of cards doesn't depend on the resolution of their images
static double dpi_factor(const StyleSheet& stylesheet) {
  return stylesheet.card_dpi <= 150.0 ? 1.0 : 150.0 / stylesheet.card_dpi;
}

/// Linked cards are shown smaller, height is that of the selected card
static double link_factor(int id, double height) {
  const double title_height = 41.0;
  return id == ID_CARD_LINK_VIEWER ? (height * 0.5  - title_height) / height
       : id == ID_CARD_LINK_EDITOR ? (height * 0.96 - title_height) / height
       :                             1.0;
}

wxSize CardViewer::cardSize(double zoom) const {
  if (!set) return wxSize(0, 0);
  if (!stylesheet) stylesheet = set->stylesheet;
  const double scale = dpi_factor(*stylesheet) * zoom;
  const double link = link_factor(GetId(), stylesheet->card_height * scale);
  wxSize size(int(link * stylesheet->card_width * scale), int(link * stylesheet->card_height * scale));
  if (is_sideways(deg_to_rad(settings.stylesheetSettingsFor(*stylesheet).card_angle()))) swap(size.x, size.y);
  return size;
}

double fit_zoom(const CardViewer& viewer, const wxSize& room) {
  const double min_zoom = 0.5, max_zoom = 1.6;
  const double step = 0.05; // drawing a card in a new size is slow, so don't do that for each pixel
  const wxSize size = viewer.cardSize(1.0);
  if (size.x <= 0 || size.y <= 0) return 1.0;
  const double zoom = min(room.x / (double)size.x, room.y / (double)size.y);
  return max(min_zoom, min(max_zoom, floor(zoom / step) * step));
}

double CardViewer::getZoom() const {
  return own_zoom > 0 ? own_zoom : settings.stylesheetSettingsFor(*stylesheet).card_zoom();
}

void CardViewer::setZoom(double zoom) {
  if (almost_equal(zoom, own_zoom)) return;
  own_zoom = zoom;
  InvalidateBestSize();
  redraw(true);
}

void CardViewer::redraw(const ValueViewer& v, bool force) {
  // Don't refresh if we OR ANOTHER CardViewer is drawing
  // drawing another viewer causes styles to be updated for its active card, which may be different,
  // causing the two viewers to continously refresh.
  if (drawing_card()) return;
  up_to_date = false;
  // Don't refresh if we are out of focus. We will be refreshed in the next onIdle call.
  if (!force && !is_focused) {
    redraw_pending = true;
    return;
  }
  RefreshRect(getRotation().trRectToBB(v.boundingBoxBorder()), false);
}

void CardViewer::onChange(bool force) {
  redraw(force);
}

void CardViewer::redraw(bool force) {
  if (drawing_card()) return;
  up_to_date = false;
  if (!force && !is_focused) {
    redraw_pending = true;
    return;
  }
  Refresh(false);
}

void CardViewer::onChangeSize() {
  InvalidateBestSize();
  wxSize ws = GetSize(), cs = GetClientSize();
  wxSize desired_cs = (wxSize)getRotation().getExternalSize() + ws - cs;
  if (desired_cs != cs) {
    wxCommandEvent ev(EVENT_SIZE_CHANGE, GetId());
    ProcessEvent(ev);
  }
}

#ifdef _DEBUG
  DECLARE_DYNAMIC_ARG(bool, inOnPaint);
  IMPLEMENT_DYNAMIC_ARG(bool, inOnPaint, false);
#endif

void CardViewer::onPaint(wxPaintEvent&) {
  #ifdef _DEBUG
    // we don't want recursion
    if (inOnPaint()) {
      wxTrap();
    }
    WITH_DYNAMIC_ARG(inOnPaint, true);
  #endif
  wxSize cs = GetClientSize();
  if (cs.GetWidth() == 0 || cs.GetHeight() == 0) {
    return; // empty bitmaps are not allowed because some idiots think that 0 is not a number
  }
  if (!buffer.Ok() || buffer.GetWidth() != cs.GetWidth() || buffer.GetHeight() != cs.GetHeight()) {
    buffer = Bitmap(cs.GetWidth(), cs.GetHeight());
    up_to_date = false;
  }
  wxBufferedPaintDC dc(this, buffer);
  wxRegion clip = GetUpdateRegion();
  if (!up_to_date) {
    // The buffer may contain regions that were never actually painted
    clip = wxRegion(0, 0, cs.GetWidth(), cs.GetHeight());
  }
  dc.SetDeviceClippingRegion(clip);
  // draw
  if (!up_to_date) {
    up_to_date = true;
    full_repaint = true;
    try {
      const Color window_color = window_background_color();
      if (nativeLook() || getCard()) {
        draw(dc);
      } else {
        // there is no card, a white box would be out of place in a dark theme
        clearDC(dc, window_color);
      }
      if (!nativeLook()) {
        color_rounded_corners(dc, wxRect(cs), &window_color);
      }
    } CATCH_ALL_ERRORS(false); // don't show message boxes in onPaint!
    full_repaint = false;
  }
}

void CardViewer::onClick(wxMouseEvent& ev) {
  if (GetId() == ID_CARD_LINK_VIEWER) {
    // walk up to the owning CardsPanel -- can't assume it's the immediate parent, since
    // link viewers may be nested inside e.g. a scrolled window
    CardsPanel* panel = nullptr;
    for (wxWindow* w = GetParent(); w && !panel; w = w->GetParent()) {
      panel = dynamic_cast<CardsPanel*>(w);
    }
    if (panel) {
      panel->setCard(getCard(), true);
    }
  }
  else {
    ev.Skip(); // allow DataEditor::onLeftDown to process this event
  }
}

void CardViewer::drawViewer(RotatedDC& dc, ValueViewer& v) {
  if (shouldDraw(v)) v.draw(dc);
}

bool CardViewer::shouldDraw(const ValueViewer& v) const {
  if (full_repaint) return true;
  return GetUpdateRegion().Contains(getRotation().trRectToBB(v.boundingBoxBorder().toRect()).toRect()) != wxOutRegion;
}

void CardViewer::onIdle(wxIdleEvent&) {
  if (is_focused) return;
  if (redraw_pending) {
    redraw_pending = false;
    if (!redraw_timer.IsRunning()) redraw_timer.Start(1500, wxTIMER_ONE_SHOT);
  }
}

void CardViewer::onTimer(wxTimerEvent& ev) {
  Refresh(false);
}

// helper class for overdrawDC()
class CardViewer::OverdrawDC_aux : private wxClientDC {
protected:
  wxBufferedDC bufferedDC;
  
  OverdrawDC_aux(CardViewer* window)
    : wxClientDC(window)
  {
    bufferedDC.Init((wxClientDC*)this, window->buffer);
  }
};
class CardViewer::OverdrawDC : private OverdrawDC_aux, public RotatedDC {
public:
  OverdrawDC(CardViewer* window)
    : OverdrawDC_aux(window)
    , RotatedDC(bufferedDC, window->getRotation(), QUALITY_LOW)
  {}
};

shared_ptr<RotatedDC> CardViewer::overdrawDC() {
  #ifdef _DEBUG
    // don't call from onPaint
    if (inOnPaint()) {
      wxTrap();
    }
  #endif
  return shared_ptr<RotatedDC>(new OverdrawDC(this));
}

Rotation CardViewer::getRotation() const {
  // Same as DataViewer::getRotation, only taking into account scrolling
  if (!stylesheet) stylesheet = set->stylesheet;
  StyleSheetSettings& ss = settings.stylesheetSettingsFor(*stylesheet);
  int dx = CanScroll(wxHORIZONTAL) ? GetScrollPos(wxHORIZONTAL) : 0;
  int dy = CanScroll(wxVERTICAL) ? GetScrollPos(wxVERTICAL) : 0;
  const double scale = dpi_factor(*stylesheet) * getZoom();
  return Rotation(deg_to_rad(ss.card_angle()), stylesheet->getCardRect().move(-dx,-dy,0,0), link_factor(GetId(), stylesheet->card_height * scale) * scale, 1.0, ROTATION_ATTACH_TOP_LEFT);
}

// ----------------------------------------------------------------------------- : Event table

BEGIN_EVENT_TABLE(CardViewer, wxControl)
  EVT_PAINT(CardViewer::onPaint)
  EVT_LEFT_DOWN(CardViewer::onClick)
  EVT_IDLE(CardViewer::onIdle)
  EVT_TIMER(ID_REDRAW_TIMER, CardViewer::onTimer)
END_EVENT_TABLE  ()

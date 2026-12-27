//+----------------------------------------------------------------------------+
//| Description:  Magic Set Editor - Program to make card games                |
//| Copyright:    (C) Twan van Laarhoven and the other MSE developers          |
//| License:      GNU General Public License 2 or later (see file COPYING)     |
//+----------------------------------------------------------------------------+

// ----------------------------------------------------------------------------- : Includes

#include <util/prec.hpp>
#include <gui/loading_picture.hpp>
#include <wx/activityindicator.h>
#include <wx/dcbuffer.h>
#include <wx/settings.h>

const int TIME_BEFORE_LOADING = 150; // milliseconds, otherwise it flickers when pictures load fast

// ----------------------------------------------------------------------------- : LoadingPicture

LoadingPicture::LoadingPicture(Window* parent, const wxSize& size)
  : spinner(nullptr) {
  Hide(); // before it is created, so it is never visible
  Create(parent, wxID_ANY, wxDefaultPosition, size, wxBORDER_NONE);
  SetMinSize(size);
  SetBackgroundStyle(wxBG_STYLE_PAINT);
  spinner = new wxActivityIndicator(this, wxID_ANY, wxDefaultPosition, wxSize(24, 24));
  wxSizer* s = new wxBoxSizer(wxVERTICAL);
  s->AddStretchSpacer();
  s->Add(spinner, 0, wxALIGN_CENTER);
  s->AddStretchSpacer();
  SetSizer(s);
  Bind(wxEVT_PAINT, &LoadingPicture::onPaint, this);
  timer.Bind(wxEVT_TIMER, [this](wxTimerEvent&) {
    Show();
    Layout();
    spinner->Start();
  });
}

void LoadingPicture::start() {
  if (!IsShown() && !timer.IsRunning()) timer.StartOnce(TIME_BEFORE_LOADING);
}

void LoadingPicture::stop() {
  timer.Stop();
  spinner->Stop();
  Hide();
}

void LoadingPicture::onPaint(wxPaintEvent&) {
  wxAutoBufferedPaintDC dc(this);
  const Color background = GetParent()->GetBackgroundColour();
  const Color text = wxSystemSettings::GetColour(wxSYS_COLOUR_WINDOWTEXT);
  const wxSize cs = GetClientSize();
  dc.SetPen(*wxTRANSPARENT_PEN);
  dc.SetBrush(background);
  dc.DrawRectangle(cs);
  dc.SetPen(lerp(background, text, 0.25));
  dc.SetBrush(lerp(background, text, 0.06));
  dc.DrawRoundedRectangle(0, 0, cs.x, cs.y, cs.x * 0.05);
}

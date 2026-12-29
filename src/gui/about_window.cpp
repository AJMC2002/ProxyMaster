//+----------------------------------------------------------------------------+
//| Description:  Magic Set Editor - Program to make card games                |
//| Copyright:    (C) Twan van Laarhoven and the other MSE developers          |
//| License:      GNU General Public License 2 or later (see file COPYING)     |
//+----------------------------------------------------------------------------+

// ----------------------------------------------------------------------------- : Includes

#include <util/prec.hpp>
#include <gui/about_window.hpp>
#include <gui/util.hpp>
#include <util/version.hpp>
#include <wx/dcbuffer.h>

// ----------------------------------------------------------------------------- : About window

AboutWindow::AboutWindow(Window* parent)
  : wxDialog(parent, wxID_ANY, _TITLE_("about"), wxDefaultPosition, wxSize(510,460), wxCLIP_CHILDREN | wxDEFAULT_DIALOG_STYLE | wxTAB_TRAVERSAL)
  , logo(load_resource_image(settings.darkModePrefix() + _("about")))
{
  // init controls
  wxControl* ok_button = new wxButton(this, wxID_OK);
  wxSize bs = ok_button->GetSize(), ws = GetClientSize();
  ok_button->Move(ws.GetWidth() - bs.GetWidth() - 10,  ws.GetHeight() - bs.GetHeight() - 10); // align bottom right
}

bool AboutWindow::Layout() {
  return false;
}

void AboutWindow::onPaint(wxPaintEvent& ev) {
  wxBufferedPaintDC dc(this);
  draw(dc);
}

const char* MSE_AUTHORS[] = {
  "Twan van Laarhoven (twanvl)",
  "Sean Hunt (coppro)",
  "Alissa Rao (Lymia)",
  "Olivier Bocksberger (G-e-n-e-v-e-n-s-i-S)",
  "Brendan Hagan (haganbmj)",
  "Thomas Tkacz (TomTkacz)",
  "CaiCai (247321453)"
};

void AboutWindow::draw(DC& dc) {
  wxSize ws = GetClientSize();
  // draw background
  dc.SetPen  (*wxTRANSPARENT_PEN);
  dc.SetBrush(settings.darkModeColor());
  dc.DrawRectangle(0, 0, ws.GetWidth(), ws.GetHeight());
  // draw logo
  dc.DrawBitmap(logo,  (ws.GetWidth() -  logo.GetWidth()) / 2, 14, true);
  // draw version info
  dc.SetFont(GetFont());
  dc.SetTextForeground(wxSystemSettings::GetColour(wxSYS_COLOUR_WINDOWTEXT));
  int x = 34, y = 110;
  dc.DrawText(_("Version: ") + app_version.toString() + version_suffix, x, y);
  y += 30;
  // license
  dc.DrawText(_("This program is free software, released under the\nGNU General Public License version 2 or later."), x, y);
  y += 30+18;
  // draw author info
  dc.DrawText(_("ProxyMaster is a fork of Magic Set Editor, developed by"), x, y);
  for (auto name : MSE_AUTHORS) {
    y += 18;
    dc.DrawText(name, x + 20, y);
  }
}

BEGIN_EVENT_TABLE(AboutWindow, wxDialog)
  EVT_PAINT      (AboutWindow::onPaint)
END_EVENT_TABLE  ()


// ----------------------------------------------------------------------------- : Button hover effect

HoverButtonBase::HoverButtonBase(Window* parent, int id, bool accepts_focus)
  : wxControl(parent, id, wxDefaultPosition, wxDefaultSize, wxNO_BORDER )
  , accepts_focus(accepts_focus)
  , hover(false), focus(false), mouse_down(false), key_down(false)
{
  SetBackgroundStyle(wxBG_STYLE_PAINT);
}

void HoverButtonBase::onMouseEnter(wxMouseEvent&) {
  hover = true;
  refreshIfNeeded();
  if (!help_text.empty()) set_status_text(this,help_text);
}
void HoverButtonBase::onMouseLeave(wxMouseEvent&) {
  hover = false;
  refreshIfNeeded();
  if (!help_text.empty()) set_status_text(this,_(""));
}
void HoverButtonBase::onFocus(wxFocusEvent&) {
  focus = true;
  refreshIfNeeded();
}
void HoverButtonBase::onKillFocus(wxFocusEvent&) {
  focus = false;
  refreshIfNeeded();
}
void HoverButtonBase::onLeftDown(wxMouseEvent&) {
  mouse_down = true;
  SetFocus();
  CaptureMouse();
  refreshIfNeeded();
}
void HoverButtonBase::onLeftUp(wxMouseEvent&) {
  if (HasCapture()) ReleaseMouse();
  mouse_down = false;
  refreshIfNeeded();
  if (hover) {
    onClick();
  }
}
void HoverButtonBase::onLoseCapture(wxMouseCaptureLostEvent&) {
  // We already test for wrong release with HasCapture()
  // but stupid wxWidget people decided to throw assertion failures
}
void HoverButtonBase::onKeyDown(wxKeyEvent& ev) {
  int code = ev.GetKeyCode();
  if (code == WXK_RETURN || code == WXK_SPACE) {
    key_down = true;
    refreshIfNeeded();
  } else {
    ev.Skip();
  }
}
void HoverButtonBase::onKeyUp(wxKeyEvent& ev) {
  int code = ev.GetKeyCode();
  if (code == WXK_RETURN || code == WXK_SPACE) {
    key_down = false;
    refreshIfNeeded();
    onClick();
  }
}

void HoverButtonBase::onClick() {
  wxCommandEvent evt(wxEVT_COMMAND_BUTTON_CLICKED, GetId());
  evt.SetEventObject(this);
  ProcessEvent(evt);
}

bool HoverButtonBase::AcceptsFocus() const {
  return wxControl::AcceptsFocus() && accepts_focus;
}

void HoverButtonBase::refreshIfNeeded() {
  Refresh(false);
}

void HoverButtonBase::onPaint(wxPaintEvent&) {
  wxPaintDC dc(this);
  draw(dc);
}

BEGIN_EVENT_TABLE(HoverButtonBase, wxControl)
  EVT_ENTER_WINDOW   (HoverButtonBase::onMouseEnter)
  EVT_LEAVE_WINDOW   (HoverButtonBase::onMouseLeave)
  EVT_PAINT          (HoverButtonBase::onPaint)
  EVT_SET_FOCUS      (HoverButtonBase::onFocus)
  EVT_KILL_FOCUS     (HoverButtonBase::onKillFocus)
  EVT_LEFT_DOWN      (HoverButtonBase::onLeftDown)
  EVT_LEFT_UP        (HoverButtonBase::onLeftUp)
  EVT_KEY_DOWN       (HoverButtonBase::onKeyDown)
  EVT_KEY_UP         (HoverButtonBase::onKeyUp)
  EVT_MOUSE_CAPTURE_LOST(HoverButtonBase::onLoseCapture)
END_EVENT_TABLE  ()

// ----------------------------------------------------------------------------- : Button with image and hover effect


HoverButton::HoverButton(Window* parent, int id, const String& name, const Color& background, bool accepts_focus)
  : HoverButtonBase(parent, id, accepts_focus)
  , background(background)
  , last_drawn(0)
{
  loadIcon(name);
  SetSize(DoGetBestSize());
}

void HoverButton::loadIcon(const String& name, const wxSize& size) {
  if (icon_name == name && !size.IsFullySpecified()) return;
  icon_name = name;
  icon = Bitmap(size.IsFullySpecified() ? load_resource_image(name, size) : load_resource_image(name));
  Refresh(false);
}

wxSize HoverButton::DoGetBestSize() const {
  return wxSize(20, 20);
}

HoverButton* make_card_button(Window* parent, int id, const String& icon, const String& tooltip, const String& help) {
  HoverButton* button = new HoverButton(parent, id, icon, Color());
  button->loadIcon(icon, wxSize(24, 24));
  button->SetMinSize(wxSize(34, 34));
  button->SetToolTip(tooltip);
  button->SetHelpText(help);
  return button;
}

int HoverButton::highlight() const {
  return (mouse_down && hover) || key_down ? 20 : hover || focus ? 10 : 0;
}
void HoverButton::refreshIfNeeded() {
  if (last_drawn != highlight()) Refresh(false);
}

void HoverButton::draw(DC& dc) {
  const wxSize ws = GetClientSize();
  const Color normal = background.Alpha() > 0 ? background : Color(window_background_color());
  last_drawn = highlight();
  dc.SetPen(*wxTRANSPARENT_PEN);
  dc.SetBrush(normal);
  dc.DrawRectangle(0, 0, ws.GetWidth(), ws.GetHeight());
  if (last_drawn) {
    dc.SetBrush(lerp(normal, Color(wxSystemSettings::GetColour(wxSYS_COLOUR_WINDOWTEXT)), last_drawn / 100.));
    dc.DrawRoundedRectangle(0, 0, ws.GetWidth(), ws.GetHeight(), 4);
  }
  dc.DrawBitmap(icon, (ws.GetWidth() - icon.GetWidth()) / 2, (ws.GetHeight() - icon.GetHeight()) / 2, true);
}

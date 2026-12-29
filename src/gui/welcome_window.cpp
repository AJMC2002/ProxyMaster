//+----------------------------------------------------------------------------+
//| Description:  Magic Set Editor - Program to make card games                |
//| Copyright:    (C) Twan van Laarhoven and the other MSE developers          |
//| License:      GNU General Public License 2 or later (see file COPYING)     |
//+----------------------------------------------------------------------------+

// ----------------------------------------------------------------------------- : Includes

#include <util/prec.hpp>
#include <gui/welcome_window.hpp>
#include <gui/util.hpp>
#include <gui/downloads_window.hpp>
#include <gui/new_window.hpp>
#include <gui/package_install.hpp>
#include <gui/set/window.hpp>
#include <util/window_id.hpp>
#include <data/settings.hpp>
#include <data/format/formats.hpp>
#include <wx/dcbuffer.h>
#include <wx/filename.h>
#include <util/io/package_manager.hpp>
#include <data/locale.hpp>

// 2007-02-06: New HoverButton, hopefully this on works on GTK
#define USE_HOVERBUTTON

// ----------------------------------------------------------------------------- : WelcomeWindow

bool __compare_package_name(const PackagedP& a, const PackagedP& b) {
    return a->name() < b->name();
}
WelcomeWindow::WelcomeWindow()
  : wxFrame(nullptr, wxID_ANY, _TITLE_("magic set editor"), wxDefaultPosition, wxSize(520,380), wxDEFAULT_DIALOG_STYLE | wxTAB_TRAVERSAL | wxCLIP_CHILDREN )
  , logo (load_resource_image(settings.darkModePrefix() + _("about")))
{
  SetIcon(load_resource_icon(_("app")));

  SetBackgroundStyle(wxBG_STYLE_PAINT);

  // init controls
  wxControl* new_set   = new HoverButtonExt(this, ID_FILE_NEW,           load_resource_image(_("welcome_new"), wxSize(28, 28)),     _BUTTON_("new set"),       _HELP_("new set"));
  wxControl* open_set  = new HoverButtonExt(this, ID_FILE_OPEN,          load_resource_image(_("welcome_open"), wxSize(28, 28)),    _BUTTON_("open set"),      _HELP_("open set"));
  wxControl* updates   = new HoverButtonExt(this, ID_FILE_CHECK_UPDATES, load_resource_image(_("welcome_updates"), wxSize(28, 28)), _BUTTON_("check updates"), _HELP_("check updates"));
  wxControl* open_last = nullptr;
  if (!settings.recent_sets.empty()) {
    const String& filename = settings.recent_sets.front();
    if (wxFileName::FileExists(filename) || wxFileName::DirExists(filename + _("/"))) {
      wxFileName n(filename);
      open_last = new HoverButtonExt(this, ID_FILE_RECENT, load_resource_image(_("welcome_last"), wxSize(28, 28)), _BUTTON_("last opened set"), _HELP_1_("last opened set", n.GetName()));
    }
  }

  select_language = new wxComboBox(this, ID_SELECT_LANGUAGE, _(""), wxDefaultPosition, wxDefaultSize, 0, nullptr, wxCB_READONLY);
  // set values
  package_manager.findMatching(_("*.mse-locale"), locales);
  sort(locales.begin(), locales.end(), __compare_package_name);
  int n = 0;
  FOR_EACH(package, locales) {
    select_language->Append(package->full_name, package.get());
    if (settings.locale == package->name()) {
      select_language->SetSelection(n);
    }
    n++;
  }
  wxStaticText* version = new wxStaticText(this, wxID_ANY, _("version ") + app_version.toString() + version_suffix);
  version->SetForegroundColour(wxSystemSettings::GetColour(wxSYS_COLOUR_GRAYTEXT));

  wxSizer* s1 = new wxBoxSizer(wxVERTICAL);
    s1->AddSpacer(logo.GetHeight() + 28);
    wxSizer* s2 = new wxBoxSizer(wxVERTICAL);
      s2->Add(new_set,   0, wxEXPAND | wxBOTTOM, 6);
      s2->Add(open_set,  0, wxEXPAND | wxBOTTOM, 6);
      if (open_last) s2->Add(open_last, 0, wxEXPAND | wxBOTTOM, 6);
      s2->Add(updates,   0, wxEXPAND);
      s2->SetMinSize(380, -1);
    s1->Add(s2, 0, wxALIGN_CENTER_HORIZONTAL | wxLEFT | wxRIGHT, 24);
    s1->AddSpacer(16);
    s1->AddStretchSpacer();
    wxSizer* s3 = new wxBoxSizer(wxHORIZONTAL);
      s3->Add(version, 0, wxALIGN_CENTER_VERTICAL);
      s3->AddSpacer(16);
      s3->AddStretchSpacer();
      s3->Add(select_language, 0, wxALIGN_CENTER_VERTICAL);
    s1->Add(s3, 0, wxEXPAND | wxALL, 10);
  SetSizer(s1);
  // Make sure everything fits. Also, GTK ignores the size given to a window that can't be resized,
  // and makes it as small as possible.
  s1->SetMinSize(500, 380);
  s1->SetSizeHints(this);
  // The first time there is nothing to make cards with, so start by asking what to install
  static bool asked = false; // this window is created again when changing the language
  if (!asked && !any_games_installed()) {
    asked = true;
    CallAfter([this] {
      wxCommandEvent ev;
      onNewSet(ev);
    });
  }
}

void WelcomeWindow::onPaint(wxPaintEvent&) {
  wxBufferedPaintDC dc(this);
  draw(dc);
}

void WelcomeWindow::draw(DC& dc) {
  wxSize ws = GetClientSize();
  // draw background
  dc.SetPen  (*wxTRANSPARENT_PEN);
  dc.SetBrush(settings.darkModeColor());
  dc.DrawRectangle(0, 0, ws.GetWidth(), ws.GetHeight());
  // draw logo
  dc.DrawBitmap(logo,  (ws.GetWidth() -  logo.GetWidth()) / 2, 14, true);
  #if USE_BETA_LOGO
    dc.DrawBitmap(logo2,  ws.GetWidth() - logo2.GetWidth(),      ws.GetHeight() - logo2.GetHeight());
  #endif
}

void WelcomeWindow::onSelectLanguage(wxCommandEvent&) {
    // locale
    int n = select_language->GetSelection();
    if (n == wxNOT_FOUND) return;
    Packaged* p = (Packaged*)select_language->GetClientData(n);
    settings.locale = p->name();
    the_locale = Locale::byName(settings.locale);

    //close app
    (new WelcomeWindow())->Show();
    Close();
}

void WelcomeWindow::onOpenSet(wxCommandEvent&) {
  wxFileDialog* dlg = new wxFileDialog(this, _TITLE_("open set"), settings.default_set_dir, _(""), import_formats(), wxFD_OPEN);
  if (dlg->ShowModal() == wxID_OK) {
    settings.default_set_dir = dlg->GetDirectory();
    wxBusyCursor wait;
    try {
      close(import_set(dlg->GetPath()));
    } catch (Error& e) {
      wxMessageDialog dial = wxMessageDialog(this, _ERROR_("error loading set") + _("\n\n") + e.what(), _(""), wxOK|wxCENTRE|wxICON_ERROR);
      dial.ShowModal();
    }
  }
}

void WelcomeWindow::onNewSet(wxCommandEvent&) {
  // Without any games it is not possible to make a set
  if (!any_games_installed() && !choose_first_game(this)) return;
  close(new_set_window(this));
}

void WelcomeWindow::onCheckUpdates(wxCommandEvent&) {
  DownloadsWindow wnd(this);
  wnd.ShowModal();
}

void WelcomeWindow::onOpenLast(wxCommandEvent&) {
  wxBusyCursor wait;
  assert(!settings.recent_sets.empty());
  try {
    close( open_package<Set>(settings.recent_sets.front()) );
  } catch (PackageNotFoundError& e) {
    wxMessageDialog dial = wxMessageDialog(this, _ERROR_("error loading set") + _("\n\n") + e.what(), _(""), wxOK | wxCENTRE | wxICON_ERROR);
    dial.ShowModal();
    // remove this package from the recent sets, so we don't get this error again
    settings.recent_sets.erase(settings.recent_sets.begin());
  }
}

void WelcomeWindow::close(const SetP& set) {
  if (!set) return;
  (new SetWindow(nullptr, set))->Show();
  Close();
}


BEGIN_EVENT_TABLE(WelcomeWindow, wxFrame)
  EVT_BUTTON         (ID_FILE_NEW,           WelcomeWindow::onNewSet)
  EVT_BUTTON         (ID_FILE_OPEN,          WelcomeWindow::onOpenSet)
  EVT_BUTTON         (ID_FILE_RECENT,        WelcomeWindow::onOpenLast)
  EVT_BUTTON         (ID_FILE_CHECK_UPDATES, WelcomeWindow::onCheckUpdates)
  EVT_COMBOBOX       (ID_SELECT_LANGUAGE,     WelcomeWindow::onSelectLanguage)
  EVT_PAINT          (                       WelcomeWindow::onPaint)
//  EVT_IDLE           (                     WelcomeWindow::onIdle)
END_EVENT_TABLE  ()


// ----------------------------------------------------------------------------- : Hover button with label

HoverButtonExt::HoverButtonExt(Window* parent, int id, const wxImage& icon, const String& label, const String& sub_label)
  : HoverButtonBase(parent, id)
  , label(label), sub_label(sub_label)
  , font_large(GetFont().Scaled(1.2f))
  , font_small(GetFont())
{
  if (icon.Ok()) this->icon = Bitmap(icon);
  SetInitialSize(DoGetBestSize());
}

void HoverButtonExt::setIcon(const wxImage& image) {
  icon = Bitmap(image);
  Refresh(false);
}

wxSize HoverButtonExt::DoGetBestSize() const {
  int w1, h1, w2, h2;
  GetTextExtent(label,     &w1, &h1, nullptr, nullptr, &font_large);
  wxClientDC dc(const_cast<HoverButtonExt*>(this));
  dc.SetFont(font_small);
  dc.GetMultiLineTextExtent(sub_label, &w2, &h2);
  int text_height = h1 + 1 + h2;
  int icon_height = icon.Ok() ? icon.GetHeight() : 0;
  return wxSize(textLeft() + max(w1, w2) + PADDING_X, max(text_height, icon_height) + 2 * PADDING_Y);
}

int HoverButtonExt::textLeft() const {
  return PADDING_X + (icon.Ok() ? icon.GetWidth() + 10 : 0);
}

/// Mix two colors, amount = 1 gives only the first one
static wxColour mix(const wxColour& a, const wxColour& b, double amount) {
  return wxColour(wxColour::AlphaBlend(a.Red(),   b.Red(),   amount),
                  wxColour::AlphaBlend(a.Green(), b.Green(), amount),
                  wxColour::AlphaBlend(a.Blue(),  b.Blue(),  amount));
}

void HoverButtonExt::draw(DC& dc) {
  // Use the colors of the system, so this looks right with both light and dark themes
  wxSize   ws        = GetClientSize();
  wxColour around    = GetParent()->GetBackgroundColour();
  wxColour face      = wxSystemSettings::GetColour(wxSYS_COLOUR_WINDOW);
  wxColour text      = wxSystemSettings::GetColour(wxSYS_COLOUR_WINDOWTEXT);
  wxColour highlight = wxSystemSettings::GetColour(wxSYS_COLOUR_HIGHLIGHT);
  bool     down      = (mouse_down && hover) || key_down;
  // background
  dc.SetPen(*wxTRANSPARENT_PEN);
  dc.SetBrush(around);
  dc.DrawRectangle(0, 0, ws.x, ws.y);
  dc.SetPen(hover || focus ? mix(highlight, text, 0.7) : mix(text, face, 0.3)); // the highlight color alone can be hard to see
  dc.SetBrush(mix(highlight, face, down ? 0.3 : hover ? 0.12 : 0.0));
  dc.DrawRoundedRectangle(0, 0, ws.x, ws.y, 3);
  // icon
  if (icon.Ok()) dc.DrawBitmap(icon, PADDING_X, (ws.y - icon.GetHeight()) / 2, true);
  // text
  int w1, h1, w2, h2, x = textLeft();
  dc.SetFont(font_large);
  dc.GetTextExtent(label, &w1, &h1);
  dc.SetFont(font_small);
  dc.GetMultiLineTextExtent(sub_label, &w2, &h2);
  int y = (ws.y - h1 - 1 - h2) / 2;
  dc.SetFont(font_large);
  dc.SetTextForeground(text);
  dc.DrawText(label, x, y);
  dc.SetFont(font_small);
  dc.SetTextForeground(mix(text, face, 0.7));
  dc.DrawText(sub_label, x, y + h1 + 1);
}

//+----------------------------------------------------------------------------+
//| Description:  Magic Set Editor - Program to make card games                |
//| Copyright:    (C) Twan van Laarhoven and the other MSE developers          |
//| License:      GNU General Public License 2 or later (see file COPYING)     |
//+----------------------------------------------------------------------------+

#pragma once

// ----------------------------------------------------------------------------- : Includes

#include <util/prec.hpp>
#include <data/settings.hpp>

// ----------------------------------------------------------------------------- : About window

/// Nice about dialog
class AboutWindow : public wxDialog {
public:
  AboutWindow(Window* parent);

  // Note: for some stupid reason, wxWindow::Layout makes the child of a window with a single child the same size as the whole window,
  // we do not want that.
  bool Layout() override;
  
private:
  DECLARE_EVENT_TABLE();
  
  // MSE logos
  Bitmap logo;
  #if USE_BETA_LOGO
    Bitmap logo2;
  #endif
  
  void onPaint(wxPaintEvent&);
  void draw(DC& dc);
};

// ----------------------------------------------------------------------------- : Button with hover effect

/// A button that changes images on mouseenter/leave
class HoverButtonBase : public wxControl {
public:
  HoverButtonBase(Window* parent, int id, bool accepts_focus = true);
  
  bool AcceptsFocus() const override;
  
  virtual void SetHelpText(const String& s) { help_text = s; }
  
private:
  DECLARE_EVENT_TABLE();
  
  const bool accepts_focus;
  
  void onMouseEnter(wxMouseEvent&);
  void onMouseLeave(wxMouseEvent&);
  void onFocus     (wxFocusEvent& ev);
  void onKillFocus (wxFocusEvent& ev);
  void onLeftUp    (wxMouseEvent&);
  void onLeftDown  (wxMouseEvent&);
  void onLoseCapture(wxMouseCaptureLostEvent&);
  void onKeyDown   (wxKeyEvent&);
  void onKeyUp     (wxKeyEvent&);
  void onPaint     (wxPaintEvent&);
  
protected:
  bool hover, focus, mouse_down, key_down;
  String help_text;
  
  virtual void draw(DC& dc) = 0;
  virtual void refreshIfNeeded();
  virtual void onClick();
};

// ----------------------------------------------------------------------------- : Button with image and hover effect

/// A button with only an icon, that gets a background when the mouse is over it
class HoverButton : public HoverButtonBase {
public:
  /// Create a HoverButton, name is the resource name of the icon
  HoverButton(Window* parent, int id, const String& name, const Color& background = settings.darkModeColor(), bool accepts_focus = true);
  
  /// Use a different icon for this button, the size is only needed if it is not the normal one
  void loadIcon(const String& name, const wxSize& size = wxDefaultSize);
  
private:
  String icon_name; ///< Name of the loaded icon
  Bitmap icon;
  Color background;
  int last_drawn; ///< The state when it was last drawn
  
  wxSize DoGetBestSize() const override;
  /// How much should this button stand out? In percent of the text color
  int highlight() const;
protected:
  void refreshIfNeeded() override;
  void draw(DC& dc) override;
};

/// A button with an icon, to put next to a card
HoverButton* make_card_button(Window* parent, int id, const String& icon, const String& tooltip, const String& help);



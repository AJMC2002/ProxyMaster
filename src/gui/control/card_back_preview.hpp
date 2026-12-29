//+----------------------------------------------------------------------------+
//| Description:  Magic Set Editor - Program to make card games                |
//| Copyright:    (C) Twan van Laarhoven and the other MSE developers          |
//| License:      GNU General Public License 2 or later (see file COPYING)     |
//+----------------------------------------------------------------------------+

#pragma once

// ----------------------------------------------------------------------------- : Includes

#include <util/prec.hpp>
#include <core/card_back.hpp>
#include <wx/panel.h>
#include <wx/textctrl.h>
#include <wx/timer.h>
#include <functional>

// ----------------------------------------------------------------------------- : CardBackPreview

/// What a CardBackPreview tells its owner
struct CardBackPreviewEvents {
  std::function<void()> moved;                 ///< Text of the current back was moved
  std::function<void(const String&)> picture;  ///< Use a picture. This is a filename, or empty to let the user choose one
  std::function<void()> menu;                  ///< Show a menu with more actions
};

typedef std::array<wxTextCtrl*, BACK_LINE_COUNT> CardBackTextFields;

/// Shows the selected back of a library, and lets the user edit it with the mouse
/** Text fields next to it do the typing. The cursor and the selection of the field that has the focus are also drawn on the card */
class CardBackPreview : public wxPanel {
public:
  CardBackPreview(Window* parent, CardBackLibrary& library, CardBackPictures& pictures, LetterPainter& letters, const CardBackPreviewEvents& events);

  /// The fields for the lines of text. Lines of disabled fields can't be edited
  void setTextFields(const CardBackTextFields& fields);
  /// The back was changed, or another one is selected
  void update();

private:
  enum { NOTHING = -1,
         PICTURE = BACK_LINE_COUNT }; // other parts are a CardBackLineId

  CardBackLibrary& library;
  CardBackRenderer renderer;
  CardBackPreviewEvents events;
  CardBackTextFields fields = {};
  wxBitmap bitmap;
  CardBackPlaces drawn = {}; ///< Text that was drawn, in pixels of the bitmap
  int hovered = NOTHING;
  bool mouse_inside = false;
  // moving text
  int pressed = NOTHING; ///< The line of text that the mouse button was pressed on
  bool moving = false;
  wxPoint press_pos;
  int start_x = 0, start_y = 0;
  // the cursor
  int typing = NOTHING;                 ///< The line of which the field has the focus
  long select_from = 0, select_to = 0;  ///< Selection of that field, equal if there is only a cursor
  std::vector<double> edges;            ///< Positions between the letters of that line
  bool cursor_visible = false;
  wxTimer cursor_timer;

  /// Where the card is drawn
  wxRect cardRect() const;
  /// Where a part of the card is drawn
  wxRect partRect(int part) const;
  /// The part of the card at a position
  int findPart(const wxPoint& pos) const;
  bool canType(int part) const;
  /// The letter that is the closest to a position
  long findLetter(int line, int x);
  void setHovered(int part);

  void paint();
  void drawOutlines(wxDC& dc);
  void drawCursor(wxDC& dc);
  void onIdle(wxIdleEvent& ev);
  void onLeftDown(wxMouseEvent& ev);
  void onLeftUp(wxMouseEvent& ev);
  void onLeftDClick(wxMouseEvent& ev);
  void onRightUp(wxMouseEvent& ev);
  void onMotion(wxMouseEvent& ev);
};

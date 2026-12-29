//+----------------------------------------------------------------------------+
//| Description:  Magic Set Editor - Program to make card games                |
//| Copyright:    (C) Twan van Laarhoven and the other MSE developers          |
//| License:      GNU General Public License 2 or later (see file COPYING)     |
//+----------------------------------------------------------------------------+

#pragma once

// ----------------------------------------------------------------------------- : Includes

#include <util/prec.hpp>
#include <data/symbol_font.hpp>
#include <gui/util.hpp>
#include <wx/popupwin.h>
#include <functional>

// ----------------------------------------------------------------------------- : SymbolPicker

/// A popup window with the symbols of a symbol font, to insert them in a text
/** The parent keeps the keyboard focus, so the user can keep typing while the window is open.
 *  The window stays open after picking a symbol, so it is easy to insert several.
 */
class SymbolPicker : public wxPopupWindow {
public:
  /// Create a symbol picker, calls insert with the code of each symbol that is picked
  SymbolPicker(Window* parent, function<void(const String&)> insert);
  ~SymbolPicker();

  /// Show the symbols from a font next to a rectangle in the parent window
  /** If select_first is set, the arrow keys can be used right away. Otherwise only after pressing down */
  void show(SymbolFont& font, Context& ctx, const wxRect& next_to, bool select_first);
  void hide();

  /// Handle a key press in the parent window, returns true if the key was used
  bool onCharInParent(wxKeyEvent&);

private:
  static const size_t NO_SELECTION = (size_t)-1;

  /// A symbol in the window
  struct Item {
    wxRect rect;
    String text;   ///< Shown if there is no image
    String code;   ///< Empty if the user should be asked for a code
    String name;
    String prompt;
    Bitmap bitmap; ///< Can be invalid
    bool light_background = false; ///< Draw a light square behind the bitmap? For dark symbols in dark mode
  };
  /// The name of a row of symbols
  struct Label {
    wxPoint pos;
    String text;
  };
  wxWindow* top; ///< The window this one belongs to
  vector<Item> items;
  vector<Label> labels;
  int description_top; ///< Where the description of the selected symbol starts
  size_t selected;        ///< Index in items, or NO_SELECTION
  bool mouse_down;      ///< Was the mouse pressed in this window?
  TooltipBlocker tooltips; ///< No tooltips while this window is open
  function<void(const String&)> insert;

  /// Determine the position of all symbols, returns the size of the window
  wxSize layout(const vector<InsertableSymbolGroup>& groups);
  /// Determine where to show this window (in screen coordinates), without covering next_to
  wxPoint findPosition(const wxSize& size, const wxRect& next_to) const;

  void select(size_t item);
  /// Select the closest item in the row above (dir = -1) or below (dir = 1), returns false if there is none
  bool selectRow(int dir);
  size_t itemAt(const wxPoint& pos) const;
  void pick(size_t item);

  void onPaint(wxPaintEvent&);
  void onMotion(wxMouseEvent&);
  void onLeave(wxMouseEvent&);
  void onLeftDown(wxMouseEvent&);
  void onLeftUp(wxMouseEvent&);
  /// Something happened in another window that should close this one
  void onCloseEvent(wxEvent&);
};

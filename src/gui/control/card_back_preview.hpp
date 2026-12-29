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
#include <functional>

// ----------------------------------------------------------------------------- : CardBackPreview

/// Shows the selected back of a library, the text can be dragged
class CardBackPreview : public wxPanel {
public:
  /// on_move is called after text was moved
  CardBackPreview(Window* parent, CardBackLibrary& library, CardBackPictures& pictures, LetterPainter& letters, const std::function<void()>& on_move);

  /// The back was changed, or another one is selected
  void update();

private:
  CardBackLibrary& library;
  CardBackRenderer renderer;
  std::function<void()> on_move;
  wxBitmap bitmap;
  CardBackPlaces places = {};   ///< In pixels of the bitmap
  int dragging = -1; ///< The line of text that is being moved
  wxPoint drag_start;
  int start_x = 0, start_y = 0;

  /// Where the card is drawn
  wxRect cardRect() const;
  void paint();
  /// The line of text at a position, -1 if there is none that can be moved
  int findLine(const wxPoint& pos) const;
  void onLeftDown(wxMouseEvent& ev);
  void onMotion(wxMouseEvent& ev);
  void stopDragging();
};

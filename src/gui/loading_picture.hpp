//+----------------------------------------------------------------------------+
//| Description:  Magic Set Editor - Program to make card games                |
//| Copyright:    (C) Twan van Laarhoven and the other MSE developers          |
//| License:      GNU General Public License 2 or later (see file COPYING)     |
//+----------------------------------------------------------------------------+

#pragma once

// ----------------------------------------------------------------------------- : Includes

#include <util/prec.hpp>
#include <gfx/gfx.hpp>

class wxActivityIndicator;

// ----------------------------------------------------------------------------- : LoadingPicture

/// The outline of a card with a spinner, shown in the place of a picture while that is being downloaded
class LoadingPicture : public wxPanel {
public:
  /// It is not visible until start is called
  LoadingPicture(Window* parent, const wxSize& size);

  /// Show it, unless the picture arrives very soon
  void start();
  void stop();

private:
  wxActivityIndicator* spinner;
  wxTimer timer;

  void onPaint(wxPaintEvent&);
};

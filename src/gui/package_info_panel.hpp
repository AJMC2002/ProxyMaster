//+----------------------------------------------------------------------------+
//| Description:  Magic Set Editor - Program to make card games                |
//| Copyright:    (C) Twan van Laarhoven and the other MSE developers          |
//| License:      GNU General Public License 2 or later (see file COPYING)     |
//+----------------------------------------------------------------------------+

#pragma once

// ----------------------------------------------------------------------------- : Includes

#include <util/prec.hpp>
#include <gfx/gfx.hpp>

class LoadingPicture;

// ----------------------------------------------------------------------------- : PackageInfoPanel

/// Information on a package or a group of packages
class PackageInfoPanel : public wxPanel {
public:
  /// Is the image above the text (wxVERTICAL), or to the left of it (wxHORIZONTAL)?
  PackageInfoPanel(Window* parent, int direction);

  /// loading: is the image still being downloaded?
  void setInfo(const Image& image, const String& title, const vector<String>& lines, bool loading = false);

  wxSize DoGetBestSize() const override;
private:
  int direction;
  Bitmap image;
  LoadingPicture* loading_image;
  bool loading = false;
  String title;
  vector<String> lines;

  DECLARE_EVENT_TABLE();

  void onPaint(wxPaintEvent&);
  void onSize(wxSizeEvent&);
  void draw(DC&);
};

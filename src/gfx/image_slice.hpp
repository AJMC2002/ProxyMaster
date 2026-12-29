//+----------------------------------------------------------------------------+
//| Description:  Magic Set Editor - Program to make card games                |
//| Copyright:    (C) Twan van Laarhoven and the other MSE developers          |
//| License:      GNU General Public License 2 or later (see file COPYING)     |
//+----------------------------------------------------------------------------+

#pragma once

// ----------------------------------------------------------------------------- : Includes

#include <util/prec.hpp>
#include <core/picture_fit.hpp>
#include <gfx/color.hpp>

// ----------------------------------------------------------------------------- : ImageSlice

/// A slice of an image, i.e. a selected rectangle
class ImageSlice {
public:
  ImageSlice(const Image& source, const wxSize& target_size);

  Image  source;               ///< The source image
  wxSize target_size;          ///< Size of the resulting image (set by the card field the image is for)
  bool   adaptive_target_size; ///< If this is not for a card field, target_size will just be selection size
  wxRect selection;            ///< Area to slice from source
  Color  background;           ///< Color for areas outside the source image
  bool   allow_outside;        ///< Allow the slice to extend outside the source image?
  bool   aspect_fixed;         ///< Aspect ratio lock?

  // Filters
  bool   sharpen;
  int    sharpen_amount;

  /// Enforce relations between values
  void constrain(PreferedProperty prefer = PREFER_NONE);
  /// Select a part of the source in one of the predefined ways
  void fit(ImageFit fit);
  /// In which way does the current selection fit?
  ImageFit currentFit() const;
  /// Attempt to center the current constraints
  void centerSelection();
  void centerSelectionHorizontally();
  void centerSelectionVertically();
  /// Get the sliced image
  Image getSlice() const;

  /// The choices of the user, to use them again later
  PictureCrop getCrop() const;
  void setCrop(const PictureCrop& crop);

  // Zoom factor
  inline double zoomX() const { return target_size.GetWidth()  / (double)selection.width;  }
  inline double zoomY() const { return target_size.GetHeight() / (double)selection.height; }
  inline void zoomX(double zoom) { selection.width  = int(target_size.GetWidth()  / zoom); }
  inline void zoomY(double zoom) { selection.height = int(target_size.GetHeight() / zoom); }

private:
  ImageFit last_fit = FIT_CUSTOM; ///< Last argument to fit()
  wxSize   last_fit_size;         ///< Size of the selection after that
  bool     last_fit_aspect_fixed = true;

  // The calculations are done by PictureFit
  PictureFit getFit() const;
  void setFit(const PictureFit& fit);
};

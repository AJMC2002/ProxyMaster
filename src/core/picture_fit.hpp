//+----------------------------------------------------------------------------+
//| Description:  Magic Set Editor - Program to make card games                |
//| Copyright:    (C) Twan van Laarhoven and the other MSE developers          |
//| License:      GNU General Public License 2 or later (see file COPYING)     |
//+----------------------------------------------------------------------------+

#pragma once

// The files in this directory don't depend on wxWidgets or on the rest of the program

// ----------------------------------------------------------------------------- : PictureFit

/// Which option is just changed, and therefore more important?
enum PreferedProperty
{  PREFER_NONE
,  PREFER_WIDTH
,  PREFER_HEIGHT
};

/// Ways to fit an image in the available space
enum ImageFit
{  FIT_FILL     ///< Fill all of the space, the image is cut off
,  FIT_WHOLE    ///< Show the whole image, with space around it
,  FIT_STRETCH  ///< Show the whole image and fill all of the space, this changes the proportions
,  FIT_ORIGINAL ///< Don't scale
,  FIT_CUSTOM   ///< Something else
};

struct PixelSize {
  int width = 0, height = 0;
};

struct PixelRect {
  int x = 0, y = 0, width = 0, height = 0;
};

struct PixelColor {
  unsigned char r = 0, g = 0, b = 0, a = 255;
};

inline bool operator==(const PixelColor& a, const PixelColor& b) {
  return a.r == b.r && a.g == b.g && a.b == b.b && a.a == b.a;
}

/// The part of a picture that is used, in a form that can be stored
struct PictureCrop {
  PixelRect  selection;              ///< In pixels of the original picture. If it is empty, then nothing was chosen yet
  int        sharpen_amount = 0;
  bool       aspect_fixed = true;
  bool       allow_outside = false;
  PixelColor background;             ///< For the parts of the selection that are outside the picture
};

/// Calculates which part of a picture to use
struct PictureFit {
  PixelSize source;                 ///< Size of the picture
  PixelSize target;                 ///< Size of the space for it
  bool      adaptive_target = false; ///< Does the target always have the size of the selection?
  PixelRect selection;
  bool      allow_outside = false;  ///< Can the selection extend outside the picture?
  bool      aspect_fixed = true;

  /// Enforce relations between values
  void constrain(PreferedProperty prefer = PREFER_NONE);
  /// Select a part of the picture in one of the predefined ways, does nothing for FIT_CUSTOM
  void apply(ImageFit fit);
};

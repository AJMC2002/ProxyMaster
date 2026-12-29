//+----------------------------------------------------------------------------+
//| Description:  Magic Set Editor - Program to make card games                |
//| Copyright:    (C) Twan van Laarhoven and the other MSE developers          |
//| License:      GNU General Public License 2 or later (see file COPYING)     |
//+----------------------------------------------------------------------------+

// ----------------------------------------------------------------------------- : Includes

#include <core/picture_fit.hpp>
#include <algorithm>

using std::max;
using std::min;

// ----------------------------------------------------------------------------- : PictureFit

void PictureFit::constrain(PreferedProperty prefer) {
  // minimum size
  selection.width  = max(1, selection.width);
  selection.height = max(1, selection.height);
  // inside source
  if (!allow_outside) {
    selection.width  = min(selection.width,  source.width);
    selection.height = min(selection.height, source.height);
    selection.x      = max(selection.x, 0);
    selection.y      = max(selection.y, 0);
    selection.x      = min(selection.x, source.width  - selection.width);
    selection.y      = min(selection.y, source.height - selection.height);
  }
  // fix aspect ratio
  if (aspect_fixed && target.width > 0 && target.height > 0) {
    const long long diff = (long long)selection.width * target.height - (long long)selection.height * target.width;
    if ((diff > 0 && prefer != PREFER_WIDTH) || prefer == PREFER_HEIGHT) {
      // too wide
      selection.width = max(1, selection.width - int(diff / target.height));
    } else {
      // too high
      selection.height = max(1, selection.height - int(-diff / target.width));
    }
  }
  if (!allow_outside) {
    // following the preferred side can make the other one too large
    if (selection.width > source.width) {
      selection.width  = source.width;
      selection.height = max(1, int((long long)source.width * target.height / target.width));
    }
    if (selection.height > source.height) {
      selection.height = source.height;
      selection.width  = max(1, int((long long)source.height * target.width / target.height));
    }
    selection.x = min(selection.x, source.width  - selection.width);
    selection.y = min(selection.y, source.height - selection.height);
  } else {
    // some of the source must be visible
    selection.x = min(max(selection.x, 1 - selection.width),  source.width  - 1);
    selection.y = min(max(selection.y, 1 - selection.height), source.height - 1);
  }
  if (adaptive_target) target = {selection.width, selection.height};
}

void PictureFit::apply(ImageFit fit) {
  if (fit == FIT_CUSTOM) return;
  selection = {0, 0, source.width, source.height};
  aspect_fixed = fit != FIT_STRETCH;
  allow_outside = false;
  if (fit == FIT_WHOLE) {
    allow_outside = true;
    const long long wide = (long long)source.width * target.height, high = (long long)source.height * target.width;
    if (wide > high) selection.height = max(1, int((wide + target.width  - 1) / target.width)); // round up, nothing can be cut off
    else             selection.width  = max(1, int((high + target.height - 1) / target.height));
  } else if (fit == FIT_ORIGINAL) {
    allow_outside = target.width > source.width || target.height > source.height;
    selection.width  = target.width;
    selection.height = target.height;
  }
  constrain();
  selection.x = (source.width  - selection.width)  / 2;
  selection.y = (source.height - selection.height) / 2;
}

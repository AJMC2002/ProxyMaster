//+----------------------------------------------------------------------------+
//| Description:  Magic Set Editor - Program to make card games                |
//| Copyright:    (C) Twan van Laarhoven and the other MSE developers          |
//| License:      GNU General Public License 2 or later (see file COPYING)     |
//+----------------------------------------------------------------------------+

#pragma once

// ----------------------------------------------------------------------------- : Includes

#include <util/prec.hpp>

// ----------------------------------------------------------------------------- : Measuring text

/// Measures text with the current font of a dc, in pixels.
/** Remembers the sizes, because measuring is slow and the same text is measured many times:
 *  every time a card is drawn, and for each scale that is tried to make the text fit.
 */
class TextMeasurer {
public:
  /// The font and settings of the dc should not change while this is used
  TextMeasurer(const wxDC& dc);

  /// The size of a text
  wxSize size(const String& text);
  /// Call fun(i, size of text[0..i]) for all characters in the text
  template <typename F>
  void forPrefixes(const String& text, F fun) {
    start();
    for (size_t i = 0; i < text.size(); ++i) {
      next(text.GetChar(i));
      fun(i, currentSize(text, i + 1));
    }
  }

private:
  const wxDC& dc;
  bool remember;
  uint32_t font = 0;    ///< Node for the empty text in this font
  uint32_t node = 0;    ///< Node for the current text
  void* known = nullptr; ///< What is known about the current text
  int char_height = -1;

  void start();
  void next(Char c);
  wxSize currentSize(const String& text, size_t length);
  wxSize measure(const String& text);
};

/// Forget all sizes, for when there are other fonts
void clear_text_extents();

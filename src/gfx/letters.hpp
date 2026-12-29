//+----------------------------------------------------------------------------+
//| Description:  Magic Set Editor - Program to make card games                |
//| Copyright:    (C) Twan van Laarhoven and the other MSE developers          |
//| License:      GNU General Public License 2 or later (see file COPYING)     |
//+----------------------------------------------------------------------------+

#pragma once

// ----------------------------------------------------------------------------- : Includes

#include <util/prec.hpp>
#include <core/card_back.hpp>

// ----------------------------------------------------------------------------- : FontLetterPainter

/// Draws letters with the fonts that are installed, and those that were downloaded
class FontLetterPainter : public LetterPainter {
public:
  LetterShape paint(const std::string& text, const std::string& font, int capital_height) override;

private:
  map<std::string, double> font_scales; ///< Size of a font divided by the height of its capitals
  double fontScale(const std::string& font);
};

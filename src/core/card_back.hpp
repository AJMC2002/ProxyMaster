//+----------------------------------------------------------------------------+
//| Description:  Magic Set Editor - Program to make card games                |
//| Copyright:    (C) Twan van Laarhoven and the other MSE developers          |
//| License:      GNU General Public License 2 or later (see file COPYING)     |
//+----------------------------------------------------------------------------+

#pragma once

// ----------------------------------------------------------------------------- : Includes

#include <core/picture_fit.hpp>
#include <core/raster.hpp>
#include <array>
#include <string>
#include <vector>

// ----------------------------------------------------------------------------- : CardBack

/// The places for text on a card back
enum CardBackLineId
{  BACK_TITLE
,  BACK_SUBTITLE
,  BACK_FOOTER
,  BACK_LINE_COUNT
};

/// A line of text on a card back
struct CardBackLine {
  std::string text;       ///< Text in utf-8
  std::string font;       ///< Name of the font, this can be one that is not installed
  PixelColor  color;
  int         size = 100; ///< As a percentage of the normal size
  int         move_x = 0, move_y = 0; ///< Distance from the normal place, in units of 1/1000 of the width of the card
};

/// The design of the back of a card
struct CardBack {
  std::string id;             ///< Identifies this back, empty if it was not saved yet
  std::string name;           ///< Name to show to the user
  bool        classic = true; ///< Is this based on the classic Magic back? Otherwise it is a picture of the user
  std::string picture;        ///< Filename of the original picture
  PictureCrop crop;           ///< The part of the picture that is used
  bool        large_first_letter = true;
  std::array<CardBackLine, BACK_LINE_COUNT> lines;

  /// Does this line have the text that is already in the classic picture?
  bool isOriginal(CardBackLineId line) const;
};

bool operator==(const CardBackLine& a, const CardBackLine& b);

/// The id of the classic back without changes. It always exists and can't be changed
extern const char* const CLASSIC_BACK_ID;

CardBack classic_card_back();
/// A back with a picture of the user, without text
CardBack picture_card_back();

// ----------------------------------------------------------------------------- : Ports

// These are the things that the card backs need from the rest of the program

/// Text that was drawn, without any empty space on the sides
struct LetterShape {
  Mask mask;
  int  baseline = 0; ///< Row of the mask that the letters stand on
};

/// Draws text
class LetterPainter {
public:
  virtual ~LetterPainter() = default;
  /// Draw text such that capitals have the given height in pixels
  virtual LetterShape paint(const std::string& text, const std::string& font, int capital_height) = 0;
};

/// Finds the pictures for backs
class CardBackPictures {
public:
  virtual ~CardBackPictures() = default;
  /// The classic back. The result is empty if it is not available
  virtual Raster classic(const PixelSize& size) = 0;
  /// The part of the user's picture that was chosen. The result is empty if it is not available
  virtual Raster picture(const CardBack& back, const PixelSize& size) = 0;
};

/// Stores backs
class CardBackStore {
public:
  virtual ~CardBackStore() = default;
  virtual std::vector<CardBack> load() = 0;
  /// Save a back, gives it an id if it doesn't have one
  virtual void save(CardBack& back) = 0;
  /// Use a file of the user as the picture of a back. This makes a copy of it, and saves the back
  virtual void setPicture(CardBack& back, const std::string& filename) = 0;
  virtual void remove(const CardBack& back) = 0;
};

// ----------------------------------------------------------------------------- : Using card backs

/// The backs that the user can choose from: the classic one, and then those of the user in the order of their names
std::vector<CardBack> all_card_backs(CardBackStore& store);
/// Find a back, the result is the classic one if it doesn't exist
CardBack find_card_back(CardBackStore& store, const std::string& id);
/// A name that is not used yet, for example "New back 2"
std::string unused_card_back_name(const std::vector<CardBack>& backs, const std::string& name);

/// Where the lines of a card back are, in pixels
typedef std::array<PixelRect, BACK_LINE_COUNT> CardBackPlaces;

/// Draws card backs
class CardBackRenderer {
public:
  CardBackRenderer(CardBackPictures& pictures, LetterPainter& letters) : pictures(pictures), letters(letters) {}

  /// Draw a back. The result is empty if the picture for it is not available
  /** If places is given, then it is set to where the text was drawn, without the text that was already in the picture */
  Raster render(const CardBack& back, const PixelSize& size, CardBackPlaces* places = nullptr);

private:
  CardBackPictures& pictures;
  LetterPainter&    letters;
};

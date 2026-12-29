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

/// How a picture is mixed with what is behind it
enum PictureBlend {
  BLEND_NORMAL,
  BLEND_OVERLAY,  ///< Keeps the light and dark spots of both
  BLEND_MULTIPLY, ///< Like ink on paper, always darker
  BLEND_COUNT
};

/// The design of the back of a card
struct CardBack {
  std::string id;             ///< Identifies this back, empty if it was not saved yet
  std::string name;           ///< Name to show to the user
  bool        classic = true; ///< Is this based on the classic Magic back? Otherwise it is a picture of the user
  std::string picture;        ///< Filename of the original picture. For the classic back this is a picture in the oval, or empty
  PictureCrop crop;           ///< The part of the picture that is used
  int opacity = 100; ///< Of a picture in the oval, as a percentage
  PictureBlend blend = BLEND_NORMAL; ///< For a picture in the oval
  bool gems_on_top = true;   ///< Draw the gems on top of a picture in the oval?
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

/// Size of the picture for a back that is drawn at the given size: that of the whole card, or that of the oval of the classic back
PixelSize card_back_picture_size(const CardBack& back, const PixelSize& card);
/// Where that picture is on the card
PixelRect card_back_picture_place(const CardBack& back, const PixelSize& card);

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
  /** opacity is set to the opacity of the pixels, or to an empty mask if there is nothing transparent */
  virtual Raster picture(const CardBack& back, const PixelSize& size, Mask& opacity) = 0;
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
  /// Remove the picture of a back, and save the back
  virtual void removePicture(CardBack& back) = 0;
  virtual void remove(const CardBack& back) = 0;
};

// ----------------------------------------------------------------------------- : Using card backs

/// The backs that the user can choose from: the classic one, and then those of the user in the order of their names
std::vector<CardBack> all_card_backs(CardBackStore& store);
/// Find a back, the result is the classic one if it doesn't exist
CardBack find_card_back(CardBackStore& store, const std::string& id);
/// A name that is not used yet, for example "New back 2"
std::string unused_card_back_name(const std::vector<CardBack>& backs, const std::string& name);

/// The backs that the user can choose from, one of them is selected and can be changed
/** Errors of the store are passed on. If saving fails then the changes are kept, so it can be tried again */
class CardBackLibrary {
public:
  explicit CardBackLibrary(CardBackStore& store)
    : store(store) { load(CLASSIC_BACK_ID); }

  /// Read all backs again and select one, this forgets changes that are not saved
  void load(const std::string& id);

  const std::vector<CardBack>& all() const { return backs; }
  size_t selectedIndex() const { return selected; }
  const CardBack& current() const { return backs[selected]; }
  CardBack& current() { return backs[selected]; }
  /// The classic back itself can't be changed
  bool canChange() const { return current().id != CLASSIC_BACK_ID; }

  /// Save the current back, and select another one
  void select(size_t index);
  /// The current back was changed, it has to be saved
  void change() { changed = true; }
  void save();

  /// Add a back and select it, the name is changed if there is already one like that. Can use a picture from a file of the user
  void add(CardBack back, const std::string& name, const std::string& picture_filename = std::string());
  /// Use another picture for the current back
  void setPicture(const std::string& filename, const PictureCrop& crop);
  void removePicture();
  /// Remove the current back, and select the one before it
  void remove();

private:
  CardBackStore& store;
  std::vector<CardBack> backs;
  size_t selected = 0;
  bool changed = false;
};

/// Where the lines of a card back are, in pixels
/** If nothing was drawn for a line then the width is 0. The x of an empty subtitle is the middle of where its text would be before it is moved, that depends on the title */
typedef std::array<PixelRect, BACK_LINE_COUNT> CardBackPlaces;

/// Where the lines of text are, also those that are in the classic picture, and where empty lines would be
/** drawn are the places from CardBackRenderer::render */
CardBackPlaces card_back_text_places(const CardBack& back, const PixelSize& card, const CardBackPlaces& drawn);

/// Draws card backs
class CardBackRenderer {
public:
  CardBackRenderer(CardBackPictures& pictures, LetterPainter& letters) : pictures(pictures), letters(letters) {}

  /// Draw a back. The result is empty if the picture for it is not available
  /** If places is given, then it is set to where the text was drawn, without the text that was already in the picture */
  Raster render(const CardBack& back, const PixelSize& size, CardBackPlaces* places = nullptr);

  /// Positions before, between and after the letters of a line. 0 is the left side of its text, and 1 the right side
  std::vector<double> letterEdges(const CardBack& back, CardBackLineId line);

private:
  CardBackPictures& pictures;
  LetterPainter&    letters;

  /// keep_subtitle: use the subtitle that is in the classic picture, if it was not changed
  Raster render(const CardBack& back, const PixelSize& size, CardBackPlaces& text_places, bool keep_subtitle);
};

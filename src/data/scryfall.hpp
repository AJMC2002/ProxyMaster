//+----------------------------------------------------------------------------+
//| Description:  Magic Set Editor - Program to make card games                |
//| Copyright:    (C) Twan van Laarhoven and the other MSE developers          |
//| License:      GNU General Public License 2 or later (see file COPYING)     |
//+----------------------------------------------------------------------------+

#pragma once

// ----------------------------------------------------------------------------- : Includes

#include <util/prec.hpp>
#include <util/string.hpp>
#include <data/card_list.hpp>
#include <data/installer.hpp> // for DownloadProgressCallback

// ----------------------------------------------------------------------------- : Symbols

/// Convert the names of official symbols in braces to those of the Magic templates, for example "{R/P}" to "{H/R}"
String convert_magic_symbols(const String& text);

// ----------------------------------------------------------------------------- : Looking up cards

/// The values for one card in the set editor
struct FoundCardFace {
  map<String,String> fields;     ///< Values for the card fields of the Magic game
  map<String,String> styling;    ///< Options for the stylesheet
  String             stylesheet; ///< Package name of a stylesheet that is needed for this card, or empty for normal cards
  String             image_url;
  double             second_image = 0; ///< Where the image for the second half starts, or 0 if there is only one. From 0 to 1
};

/// A Magic card
struct FoundCard {
  bool                  found = false;
  bool                  other_printing = false; ///< The printing that was asked for doesn't exist
  vector<FoundCardFace> faces; ///< Two for double faced cards
};

/// Look up Magic cards on scryfall.com. The result has one item for each entry.
/** Throws an Error on failure, returns false if the user cancelled */
bool find_magic_cards(const vector<CardListEntry>& entries, vector<FoundCard>& out, const DownloadProgressCallback& progress);

// ----------------------------------------------------------------------------- : Searching

/// A printing of a Magic card
struct CardPrinting {
  String name;
  String set_code;
  String number;    ///< Collector number
  String label;     ///< To show to the user, for example "Magic 2010 (M10) 146, 2009"
  String image_url; ///< Picture of the card, can be empty
  bool normal = false; ///< Is this from a normal set, without a special frame?
};

/// Url to get names of cards for something that the user is typing, use parse_card_names for the answer
String card_names_url(const String& text);
/// The same, but this also finds names where the words are not complete. It is slower
String card_search_url(const String& text);
/// Url to get all printings of a card, use parse_card_printings for the answer
String card_printings_url(const String& name);

/// Read an answer from scryfall. Throws an Error if it is not valid
vector<String> parse_card_names(const std::string& answer);
/// Put the names with words that start with the words in the text first
void sort_card_names(vector<String>& names, const String& text);
/** next_url becomes the url for more printings, or empty if this is everything */
vector<CardPrinting> parse_card_printings(const std::string& answer, String& next_url);

//+----------------------------------------------------------------------------+
//| Description:  Magic Set Editor - Program to make card games                |
//| Copyright:    (C) Twan van Laarhoven and the other MSE developers          |
//| License:      GNU General Public License 2 or later (see file COPYING)     |
//+----------------------------------------------------------------------------+

#pragma once

// ----------------------------------------------------------------------------- : Includes

#include <util/prec.hpp>
#include <util/string.hpp>
#include <data/installer.hpp> // for DownloadProgressCallback

// ----------------------------------------------------------------------------- : Card lists

/// A line in a list of cards, for example "4 Lightning Bolt (M10) 146"
struct CardListEntry {
  int    count = 1;
  String name;
  String set_code; ///< Can be empty
  String number;   ///< Collector number, can be empty
  String line;     ///< The original line
};

/// Read a list of cards, in the formats that are used by the common deck building sites and games
vector<CardListEntry> parse_card_list(const String& text);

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

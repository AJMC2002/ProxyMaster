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

/// An official Magic set
struct MagicSet {
  String name;
  String code;       ///< In upper case
  String year;
  String symbol_url; ///< An svg image
};

/// Url to get all sets, use parse_magic_sets for the answer
String magic_sets_url();
/// Read an answer from scryfall, the newest sets are first. Throws an Error if it is not valid.
/** Sets that only have the extras of another set with the same symbol, for example its tokens, are left out */
vector<MagicSet> parse_magic_sets(const std::string& answer);
/// The indices of the sets that match what the user typed: words from the name, a code or a year
vector<size_t> find_magic_sets(const vector<MagicSet>& sets, const String& text);

// ----------------------------------------------------------------------------- : Looking up cards

/// The values for one card in the set editor
struct FoundCardFace {
  map<String,String> fields;     ///< Values for the card fields of the Magic game
  map<String,String> styling;    ///< Options for the stylesheet
  String             stylesheet; ///< Package name of a stylesheet that is needed for this card, or empty for normal cards
  String             image_url;
  double             second_image = 0; ///< Where the image for the second half starts, or 0 if there is only one. From 0 to 1
};

/// A token or emblem that is made by a card
struct FoundToken {
  String id;
  bool emblem = false;
};

/// A Magic card
struct FoundCard {
  bool                  found = false;
  bool                  other_printing = false; ///< The printing that was asked for doesn't exist
  vector<FoundCardFace> faces; ///< Two for double faced cards
  String same_as; ///< The same for all printings of a card
  vector<FoundToken> tokens; ///< The tokens and emblems that this card makes
};

/// Look up Magic cards on scryfall.com. The result has one item for each entry.
/** If exact_names is not set, then this also finds names with small mistakes.
 *  Throws an Error on failure, returns false if the user cancelled */
bool find_magic_cards(const vector<CardListEntry>& entries, vector<FoundCard>& out, const DownloadProgressCallback& progress, bool exact_names = false);

/// Look up the tokens that these cards make, the result is by id.
/** Throws an Error on failure, returns false if the user cancelled */
bool find_magic_tokens(const vector<FoundCard>& cards, map<String, FoundCard>& out, const DownloadProgressCallback& progress);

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

/// A card in the answer to a search
struct CardName {
  String name;
  String label;         ///< To show to the user. Many tokens have the same name, so for those this tells more
  String printings_url; ///< Url to get all printings, use parse_card_printings for the answer
};

/// Url to get names of cards for something that the user is typing, use parse_card_names for the answer
String card_names_url(const String& text);
/// The same, but this also finds names where the words are not complete. It is slower
String card_search_url(const String& text);
/// Url to search for tokens and emblems
String token_search_url(const String& text);

/// Read an answer from scryfall. Throws an Error if it is not valid
vector<CardName> parse_card_names(const std::string& answer);
/// Put the names with words that start with the words in the text first
void sort_card_names(vector<CardName>& names, const String& text);
/** next_url becomes the url for more printings, or empty if this is everything */
vector<CardPrinting> parse_card_printings(const std::string& answer, String& next_url);

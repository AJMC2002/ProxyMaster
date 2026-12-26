//+----------------------------------------------------------------------------+
//| Description:  Magic Set Editor - Program to make card games                |
//| Copyright:    (C) Twan van Laarhoven and the other MSE developers          |
//| License:      GNU General Public License 2 or later (see file COPYING)     |
//+----------------------------------------------------------------------------+

#pragma once

// ----------------------------------------------------------------------------- : Includes

#include <util/prec.hpp>

// ----------------------------------------------------------------------------- : Card lists

/// A line in a list of cards, for example "4 Lightning Bolt (M10) 146"
struct CardListEntry {
  int count = 1;
  String name;
  String set_code; ///< Can be empty
  String number;   ///< Collector number, can be empty
  String line;     ///< The original line

  /// Is this the same printing of the same card?
  bool sameCard(const CardListEntry& that) const;
};

/// Read a list of cards, in the formats that are used by the common deck building sites and games.
/** These are:
 *   - text, as exported by Moxfield, Archidekt, MTG Arena, MTGO, MTGGoldfish, TappedOut, Deckstats and XMage
 *   - tables with the names of the columns on the first line (CSV), as exported by Moxfield, Archidekt, Deckbox, ManaBox and MTGO
 *   - XML files from MTGO (.dek) and Cockatrice (.cod)
 */
vector<CardListEntry> parse_card_list(const String& text);

/// Convert a table or xml file to a list with a card on each line, does nothing if it already is one
String to_plain_card_list(const String& text);

/// Write a card in the way that most sites and games use, for example "4 Lightning Bolt (M10) 146"
String format_card_line(const CardListEntry& entry);

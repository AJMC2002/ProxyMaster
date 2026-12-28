//+----------------------------------------------------------------------------+
//| Description:  Magic Set Editor - Program to make card games                |
//| Copyright:    (C) Twan van Laarhoven and the other MSE developers          |
//| License:      GNU General Public License 2 or later (see file COPYING)     |
//+----------------------------------------------------------------------------+

// Lists of cards in the formats of different sites and games

#include <util/prec.hpp>
#include <data/card_list.hpp>
#include <iostream>

static int failures = 0;

static void check(const char* format, const char* text, const vector<const char*>& expected) {
  vector<CardListEntry> entries = parse_card_list(String::FromUTF8(text));
  bool ok = entries.size() == expected.size();
  for (size_t i = 0; ok && i < entries.size(); ++i) ok = format_card_line(entries[i]) == String::FromUTF8(expected[i]);
  if (ok) return;
  ++failures;
  std::cerr << "FAILED: " << format << '\n';
  for (auto const& entry : entries) std::cerr << "  found:    " << format_card_line(entry).utf8_string() << '\n';
  for (auto const& line : expected) std::cerr << "  expected: " << line << '\n';
}

int main() {
  check("plain text", "Sol Ring\n4 Counterspell\n2x Opt\n\n3X Duress", {"1 Sol Ring", "4 Counterspell", "2 Opt", "3 Duress"});
  check("arena", "About\nName My Deck\n\nCommander\n1 Atraxa, Praetors' Voice (2X2) 190\n\nDeck\n4 Lightning Bolt (STA) 42\n1 A-Luminarch Aspirant (ZNR) 24\n\nSideboard\n2 Fire // Ice (MH2) 290",
    {"1 Atraxa, Praetors' Voice (2X2) 190", "4 Lightning Bolt (STA) 42", "1 Luminarch Aspirant (ZNR) 24", "2 Fire (MH2) 290"});
  check("windows line endings", "About\r\nName Example\r\n\r\nDeck\r\n1 Opt\r\n2 Duress\r\n", {"1 Opt", "2 Duress"});
  check("moxfield", "1 Sol Ring (C21) 263 *F*\n1 Lim-D\xC3\xBBl's Vault (ALL) 107 *E* #Tutor #Draw\n1 Arcane Signet (PLST) ELD-331\nSIDEBOARD:\n1 Opt (XLN) 65",
    {"1 Sol Ring (C21) 263", "1 Lim-D\xC3\xBBl's Vault (ALL) 107", "1 Arcane Signet (PLST) ELD-331", "1 Opt (XLN) 65"});
  check("tokens", "1 Soldier (TM14) 5\n1 Cat Soldier (PLST) TBNG-2\n2 Bird (WC02) G4", {"1 Soldier (TM14) 5", "1 Cat Soldier (PLST) TBNG-2", "2 Bird (WC02) G4"});
  check("moxfield collection", "\"Count\",\"Tradelist Count\",\"Name\",\"Edition\",\"Condition\",\"Language\",\"Foil\",\"Tags\",\"Last Modified\",\"Collector Number\"\r\n"
                               "\"2\",\"0\",\"Atraxa, Praetors' Voice\",\"2x2\",\"Near Mint\",\"English\",\"foil\",\"\",\"2024-01-01\",\"190\"\r\n"
                               "\"1\",\"1\",\"Kongming, \"\"Sleeping Dragon\"\"\",\"cma\",\"Near Mint\",\"English\",\"\",\"\",\"2024-01-01\",\"16\"\r\n",
    {"2 Atraxa, Praetors' Voice (2X2) 190", "1 Kongming, \"Sleeping Dragon\" (CMA) 16"});
  check("table with set names", "Count;Name;Edition;Card Number\n3;Lightning Bolt;Magic 2010;146", {"3 Lightning Bolt"});
  check("mtgo csv", "Card Name,Quantity,ID #,Rarity,Set,Collector #,Premium\n\"Lightning Bolt\",4,12345,Common,M10,146/249,No", {"4 Lightning Bolt (M10) 146"});
  check("mtgo dek", "<?xml version=\"1.0\"?>\n<Deck>\n<NetDeckID>0</NetDeckID>\n<Cards CatID=\"1\" Quantity=\"4\" Sideboard=\"false\" Name=\"Fire/Ice\" Annotation=\"0\" />\n"
                    "<Cards CatID=\"2\" Quantity=\"1\" Sideboard=\"true\" Name=\"Urza&apos;s Saga\" />\n</Deck>",
    {"4 Fire", "1 Urza's Saga"});
  check("cockatrice", "<cockatrice_deck version=\"1\"><deckname>Test</deckname><zone name=\"main\"><card number=\"2\" name=\"Opt\"/>"
                      "<card number=\"1\" name=\"Sol Ring\" setShortName=\"C21\" collectorNumber=\"263\" uuid=\"x\"/></zone></cockatrice_deck>",
    {"2 Opt", "1 Sol Ring (C21) 263"});
  check("xmage", "NAME:Test\n4 [M10:146] Lightning Bolt\nSB: 1 [XLN:65] Opt", {"4 Lightning Bolt (M10) 146", "1 Opt (XLN) 65"});
  check("mtggoldfish", "4 Lightning Bolt <146> [M10]\n2 Opt [XLN]", {"4 Lightning Bolt (M10) 146", "2 Opt (XLN)"});
  check("archidekt", "1x Sol Ring (c21) 263 [Ramp] ^Have,#37d67a^\n1x Opt (xln) 65 *F* [Draw{noDeck}]", {"1 Sol Ring (C21) 263", "1 Opt (XLN) 65"});
  check("tappedout", "1x Atraxa, Praetors' Voice *CMDR*\n1x Sol Ring (C21) *F*", {"1 Atraxa, Praetors' Voice", "1 Sol Ring (C21)"});
  check("deckstats", "//Main\n1 [C21] Sol Ring # !Commander\n4 Opt\n\n//Sideboard\nSB: 1 Duress", {"1 Sol Ring (C21)", "4 Opt", "1 Duress"});
  // To add something to a list it has to be plain text
  String table = _("Count,Name\n1,Opt\n");
  check("table as text", (to_plain_card_list(table) + _("1 Duress\n")).utf8_string().c_str(), {"1 Opt", "1 Duress"});
  check("text stays the same", to_plain_card_list(_("1x Opt\n")).utf8_string().c_str(), {"1 Opt"});
  if (!failures) std::cout << "All card lists are read correctly" << '\n';
  return failures ? 1 : 0;
}

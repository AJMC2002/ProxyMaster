//+----------------------------------------------------------------------------+
//| Description:  Magic Set Editor - Program to make card games                |
//| Copyright:    (C) Twan van Laarhoven and the other MSE developers          |
//| License:      GNU General Public License 2 or later (see file COPYING)     |
//+----------------------------------------------------------------------------+

#pragma once

// ----------------------------------------------------------------------------- : Includes

#include <util/prec.hpp>
#include <data/scryfall.hpp>

DECLARE_POINTER_TYPE(Set);
DECLARE_POINTER_TYPE(Card);
class CardSearchPanel;
class PackagesProgressDialog;

// ----------------------------------------------------------------------------- : CardLookupWindow

/// A window for adding existing Magic cards to a set, by name or from a list
class CardLookupWindow : public wxDialog {
public:
  CardLookupWindow(Window* parent, const SetP& set);

  /// Can we look up cards for this set?
  static bool supports(const SetP& set);

private:
  SetP        set;
  CardSearchPanel* search;
  wxTextCtrl* list;
  wxCheckBox* with_images;
  wxCheckBox* all_copies;

  /// Look up the cards and add them to the set. Returns false if the user cancelled
  /** Changes entries to the ones that were not found */
  bool addCards(vector<CardListEntry>& entries, vector<String>& other_printings);
  /// Install the card frames that are needed, if the user wants that. Returns false if the user cancelled
  bool installFrames(const vector<FoundCard>& found);
  /// Create the cards for something we found, two for cards with two sides
  vector<CardP> makeCards(const FoundCard& found, const map<String,String>& images);
  /// Store an image in the set, and use it for a field of the card
  void setImage(Card& card, String field, const Image& img);

  /// Add a card to the list, or one more of it if it is already there
  void addToList(const CardListEntry& entry);

  void onOk(wxCommandEvent&);
  void onOpenFile(wxCommandEvent&);
  void onText(wxCommandEvent&);
  DECLARE_EVENT_TABLE();
};

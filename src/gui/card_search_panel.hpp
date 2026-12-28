//+----------------------------------------------------------------------------+
//| Description:  Magic Set Editor - Program to make card games                |
//| Copyright:    (C) Twan van Laarhoven and the other MSE developers          |
//| License:      GNU General Public License 2 or later (see file COPYING)     |
//+----------------------------------------------------------------------------+

#pragma once

// ----------------------------------------------------------------------------- : Includes

#include <util/prec.hpp>
#include <data/scryfall.hpp>
#include <functional>

class CardSearchRequests;
class LoadingPicture;
class wxStaticBitmap;

// ----------------------------------------------------------------------------- : CardSearchPanel

/// Search for a Magic card: type a part of the name of a card or token, choose one of the suggestions and see what it looks like
class CardSearchPanel : public wxPanel {
public:
  /// on_add is called when the user wants to add a card, for the printing that is shown
  CardSearchPanel(Window* parent, const std::function<void(const CardListEntry&)>& on_add);
  ~CardSearchPanel();

  void focus();

private:
  std::function<void(const CardListEntry&)> on_add;
  CardSearchRequests* requests;
  wxRadioButton *search_cards, *search_tokens;
  wxTextCtrl* text;
  wxListBox* names;
  vector<CardName> found_names; ///< Of the items in names
  wxStaticBitmap* picture;
  LoadingPicture* loading; ///< Shown while waiting for the picture
  wxChoice* printing;
  wxStaticText* status;
  wxButton* add_button;
  wxTimer search_timer, printings_timer;
  bool add_when_loaded = false; ///< Add the selected token as soon as we have its printings
  vector<CardPrinting> printings; ///< Of the selected card
  map<String, vector<CardPrinting>> known_printings; ///< By url, only complete lists
  map<String, wxBitmap> pictures; ///< By url
  String searched;                ///< The text that was last searched for
  String names_for;               ///< The text that the names are for, different from searched while waiting for an answer

  /// What the user has typed
  String query() const;
  void search();
  void setNames(const vector<CardName>& found);
  /// Search again, after changing what to look for
  void searchAgain();
  void loadPrintings();
  void loadMorePrintings(const String& first_url, const String& url);
  void setPrintings(const vector<CardPrinting>& found);
  void showPicture();
  void addCard();
  void moveSelection(int by);

  void onText(wxCommandEvent&);
  void onTextKey(wxKeyEvent&);
  void onSelectName(wxCommandEvent&);
};

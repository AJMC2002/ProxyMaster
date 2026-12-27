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

/// Search for a Magic card: type a part of the name, choose one of the suggestions and see what it looks like
class CardSearchPanel : public wxPanel {
public:
  /// on_add is called when the user wants to add a card, for the printing that is shown
  CardSearchPanel(Window* parent, const std::function<void(const CardListEntry&)>& on_add);
  ~CardSearchPanel();

  void focus();

private:
  std::function<void(const CardListEntry&)> on_add;
  CardSearchRequests* requests;
  wxTextCtrl* text;
  wxListBox* names;
  wxStaticBitmap* picture;
  LoadingPicture* loading; ///< Shown while waiting for the picture
  wxChoice* printing;
  wxStaticText* status;
  wxButton* add_button;
  wxTimer search_timer, printings_timer;
  vector<CardPrinting> printings; ///< Of the selected card
  map<String, vector<CardPrinting>> known_printings; ///< By card name, only complete lists
  map<String, wxBitmap> pictures; ///< By url
  String searched;                ///< The text that was last searched for
  String names_for;               ///< The text that the names are for, different from searched while waiting for an answer

  /// What the user has typed
  String query() const;
  void search();
  void setNames(const vector<String>& found);
  void loadPrintings();
  void loadMorePrintings(const String& name, const String& url);
  void setPrintings(const vector<CardPrinting>& found);
  void showPicture();
  void addCard();
  void moveSelection(int by);

  void onText(wxCommandEvent&);
  void onTextKey(wxKeyEvent&);
  void onSelectName(wxCommandEvent&);
};

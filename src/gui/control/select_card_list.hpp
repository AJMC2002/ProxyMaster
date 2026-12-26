//+----------------------------------------------------------------------------+
//| Description:  Magic Set Editor - Program to make card games                |
//| Copyright:    (C) Twan van Laarhoven and the other MSE developers          |
//| License:      GNU General Public License 2 or later (see file COPYING)     |
//+----------------------------------------------------------------------------+

#pragma once

// ----------------------------------------------------------------------------- : Includes

#include <util/prec.hpp>
#include <gui/control/card_list.hpp>
#include <functional>
#include <map>

// ----------------------------------------------------------------------------- : SelectCardList

/// A card list with check boxes
class SelectCardList : public CardListBase {
public:
  SelectCardList(Window* parent, int id, long additional_style = 0);
  ~SelectCardList();
  /// Select all cards
  void selectAll();
  /// Deselect all cards
  void selectNone();
  /// Is the given card selected?
  bool isSelected(const CardP& card) const;
  /// Get a list of all selected cards, a card with multiple copies is in the list multiple times
  void getSelection(vector<CardP>& out) const;
  /// Change which cards are selected
  void setSelection(const vector<CardP>& cards);
  /// How many copies of the given card are selected? 0 if it is not selected
  int getCopies(const CardP& card) const;
  /// Change the number of copies of all highlighted cards
  void setCopies(int copies);
  /// Add copies to all highlighted cards, or remove copies if the number is negative
  void addCopies(int number);
  
  bool allow_copies = false;           ///< Can there be more than one copy of a card?
  std::function<void()> on_change;     ///< Called when the user selects or deselects cards
  static constexpr int MAX_COPIES = 99;
  
protected:
  String OnGetItemText(long pos, long col) const override;
  int OnGetItemImage(long pos) const override;
  void onChangeSet() override;
private:
  DECLARE_EVENT_TABLE();
  
  std::map<CardP,int> selected; ///< which cards are selected, and how many copies of them?

  void toggle(const CardP& card);
  void toggleSelected(bool select);
  /// Change the number of copies of a card. If there can be more than one, then also of its other face
  void setCopies(const CardP& card, int copies);
  void changed() { if (on_change) on_change(); }
  
  void onKeyDown(wxKeyEvent&);
  void onLeftDown(wxMouseEvent&);
};



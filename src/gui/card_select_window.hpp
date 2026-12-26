//+----------------------------------------------------------------------------+
//| Description:  Magic Set Editor - Program to make card games                |
//| Copyright:    (C) Twan van Laarhoven and the other MSE developers          |
//| License:      GNU General Public License 2 or later (see file COPYING)     |
//+----------------------------------------------------------------------------+

#pragma once

// ----------------------------------------------------------------------------- : Includes

#include <util/prec.hpp>

DECLARE_POINTER_TYPE(Set);
DECLARE_POINTER_TYPE(Card);
DECLARE_POINTER_TYPE(ExportCardSelectionChoice);
class SelectCardList;
class wxSpinCtrl;
struct CardSelectEvent;

// ----------------------------------------------------------------------------- : ExportWindowBase

enum ExportCardSelectionType
{  EXPORT_SEL_ENTIRE_SET
,  EXPORT_SEL_SUBSET
,  EXPORT_SEL_CUSTOM
};

class ExportCardSelectionChoice : public IntrusivePtrBase<ExportCardSelectionChoice> {
public:
  ExportCardSelectionChoice();
  ExportCardSelectionChoice(const Set& set);
  ExportCardSelectionChoice(const String& label, const vector<CardP>& cards);
  ExportCardSelectionChoice(const String& label, const vector<CardP>* cards);
  
  const String                  label;
  const ExportCardSelectionType type;
  const vector<CardP>*          the_cards; ///< The cards
  vector<CardP>                 own_cards; ///< Maybe we own the cards, in that case the_cards = &own_cards
  bool                          active = false; ///< Was this the last choice made by the user? If so, start with it next time
  bool                          chosen = false; ///< Has the user picked the cards? If so, an empty selection is intended
};

typedef vector<ExportCardSelectionChoiceP> ExportCardSelectionChoices;

/// Base class for export windows, deals with card selection
class ExportWindowBase : public wxDialog {
public:
  ExportWindowBase(Window* parent, const String& window_title,
                   const SetP& set, const ExportCardSelectionChoices& cards_choices, long style = wxDEFAULT_DIALOG_STYLE);
  /// Create the controls, return a sizer containing them
  wxSizer* Create();
  wxSizer* Create(const String& title);
  
  /// Get the selected cards
  const vector<CardP>& getSelection() const { return *cards; }
  
protected:
  DECLARE_EVENT_TABLE();
  
  SetP                 set;     ///< Set to export
  const vector<CardP>* cards = nullptr;   ///< Cards to export
  bool allow_copies = false;              ///< Can the user select more than one copy of a card?
  wxStaticText* card_count = nullptr;
  
  /// The selected cards have changed
  virtual void update();
  
private:
  ExportCardSelectionChoices cards_choices; ///< Ways to select cards
  size_t active_choice;
  wxButton*     select_cards;
  
  void onChangeSelectionChoice(wxCommandEvent&);
  void onSelectCards(wxCommandEvent&);
};

// ----------------------------------------------------------------------------- : CardSelectWindow

/// A window for selecting a subset of the cards from a set.
/** this is used when printing or exporting
 */
class CardSelectWindow : public wxDialog {
public:
  CardSelectWindow(Window* parent, const SetP& set, const String& label, const String& title, bool sizer=true, bool allow_copies=false);
  
  /// Is the given card selected?
  bool isSelected(const CardP& card) const;
  /// Get a list of all selected cards
  void getSelection(vector<CardP>& out) const;
  /// Change which cards are selected
  void setSelection(const vector<CardP>& cards);
  
protected:
  DECLARE_EVENT_TABLE();
  
  SelectCardList* list;
  SetP            set;
  wxButton*       sel_all, *sel_none;
  wxSpinCtrl*     copies = nullptr; ///< Number of copies of the highlighted cards
  
  void updateCopies();
  void onCardSelect(CardSelectEvent&);
  void onSelectAll (wxCommandEvent&);
  void onSelectNone(wxCommandEvent&);
};


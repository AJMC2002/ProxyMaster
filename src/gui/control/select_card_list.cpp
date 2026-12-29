//+----------------------------------------------------------------------------+
//| Description:  Magic Set Editor - Program to make card games                |
//| Copyright:    (C) Twan van Laarhoven and the other MSE developers          |
//| License:      GNU General Public License 2 or later (see file COPYING)     |
//+----------------------------------------------------------------------------+

// ----------------------------------------------------------------------------- : Includes

#include <util/prec.hpp>
#include <gui/control/select_card_list.hpp>
#include <gui/util.hpp>
#include <data/card.hpp>
#include <wx/imaglist.h>

// ----------------------------------------------------------------------------- : SelectCardList

SelectCardList::SelectCardList(Window* parent, int id, long additional_style)
  : CardListBase(parent, id, additional_style)
{
  // create image list
  wxImageList* il = new wxImageList(16,16);
  for (auto name : {_("sort_asc"), _("sort_desc")}) {
    il->Add(load_resource_image(name, wxSize(14, 14)).Size(il->GetSize(), wxPoint((il->GetSize().x - 14) / 2, (il->GetSize().y - 14) / 2)));
  }
  il->Add(load_resource_image(_("deselected")));
  il->Add(load_resource_image(_("selected")));
  AssignImageList(il, wxIMAGE_LIST_SMALL);
}
SelectCardList::~SelectCardList() {}

void SelectCardList::selectAll() {
  FOR_EACH_CONST(c, set->cards) {
    selected.emplace(c, 1); // keeps the number of copies of cards that are already selected
  }
  Refresh(false);
  changed();
}
void SelectCardList::selectNone() {
  selected.clear();
  Refresh(false);
  changed();
}
bool SelectCardList::isSelected(const CardP& card) const {
  return selected.find(card) != selected.end();
}

void SelectCardList::getSelection(vector<CardP>& out) const {
  FOR_EACH_CONST(card, set->cards) {
    out.insert(out.end(), getCopies(card), card);
  }
}

void SelectCardList::setSelection(const vector<CardP>& cards) {
  selected.clear();
  FOR_EACH_CONST(card, cards) {
    int& copies = selected[card];
    copies = allow_copies ? min(copies + 1, MAX_COPIES) : 1;
  }
}

int SelectCardList::getCopies(const CardP& card) const {
  auto it = selected.find(card);
  return it == selected.end() ? 0 : it->second;
}

void SelectCardList::setCopies(const CardP& card, int copies) {
  vector<CardP> cards{card};
  if (allow_copies) {
    // The two faces of a card are printed together. The other one may be hidden from the list
    pair<CardP, CardP> faces = card->getFrontFaceBackFacePair(*set);
    if (faces.first && faces.second) cards = {faces.first, faces.second};
  }
  FOR_EACH(c, cards) {
    if (copies <= 0) {
      selected.erase(c);
    } else {
      selected[c] = min(copies, MAX_COPIES);
    }
  }
  Refresh(false);
}

void SelectCardList::setCopies(int copies) {
  for (long i = GetFirstSelected(); i != -1; i = GetNextSelected(i)) {
    setCopies(getCard(i), copies);
  }
  changed();
}


void SelectCardList::onChangeSet() {
  CardListBase::onChangeSet();
  // init selected list: select all
  selected.clear();
  selectAll();
}

void SelectCardList::addCopies(int number) {
  // look up all numbers first, because both faces of a card can be highlighted
  vector<pair<CardP, int>> copies;
  for (long i = GetFirstSelected(); i != -1; i = GetNextSelected(i)) {
    copies.emplace_back(getCard(i), getCopies(getCard(i)) + number);
  }
  FOR_EACH(c, copies) setCopies(c.first, c.second);
  changed();
}

String SelectCardList::OnGetItemText(long pos, long col) const {
  String text = CardListBase::OnGetItemText(pos, col);
  int copies = col == 0 ? getCopies(getCard(pos)) : 0;
  return copies > 1 ? String::Format(_("%d \u00D7 "), copies) + text : text;
}

int SelectCardList::OnGetItemImage(long pos) const {
  return isSelected(getCard(pos)) ? 3 : 2;
}

// ----------------------------------------------------------------------------- : Events

void SelectCardList::toggle(const CardP& card) {
  setCopies(card, isSelected(card) ? 0 : 1);
  changed();
}

void SelectCardList::toggleSelected(bool select) {
  for (long i = GetFirstSelected(); i != -1; i = GetNextSelected(i)) {
    setCopies(getCard(i), select ? max(1, getCopies(getCard(i))) : 0);
  }
  changed();
}

void SelectCardList::onKeyDown(wxKeyEvent& ev) {
  if (selected_item_pos == -1 || !selected_item) {
    // no selection
    ev.Skip();
    return;
  }
  switch (ev.GetKeyCode()) {
    case WXK_SPACE: {
      toggleSelected(!isSelected(getCard()));
      break;
    }
    case WXK_NUMPAD_ADD: case '+': {
      if (allow_copies) addCopies(1);
      else              toggleSelected(true);
      break;
    }
    case WXK_NUMPAD_SUBTRACT: case '-': {
      if (allow_copies) addCopies(-1);
      else              toggleSelected(false);
      break;
    }
    default:
      ev.Skip();
  }
}

void SelectCardList::onLeftDown(wxMouseEvent& ev) {
  int flags;
  long item = HitTest(wxPoint(ev.GetX(), ev.GetY()), flags);
  if (flags == wxLIST_HITTEST_ONITEMICON) {
    // only clicking the icon toggles
    if (IsSelected(item)) {
      // if multiple items are selected in the view (regardless of checkbox status), check/uncheck them all
      toggleSelected(!isSelected(getCard(item)));
      return; // don't change selection
    } else {
      toggle(getCard(item));
    }
  }
  ev.Skip();
}

BEGIN_EVENT_TABLE(SelectCardList, CardListBase)
  EVT_KEY_DOWN       (SelectCardList::onKeyDown)
  EVT_LEFT_DOWN      (SelectCardList::onLeftDown)
END_EVENT_TABLE  ()

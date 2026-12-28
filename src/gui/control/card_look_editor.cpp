//+----------------------------------------------------------------------------+
//| Description:  Magic Set Editor - Program to make card games                |
//| Copyright:    (C) Twan van Laarhoven and the other MSE developers          |
//| License:      GNU General Public License 2 or later (see file COPYING)     |
//+----------------------------------------------------------------------------+

// ----------------------------------------------------------------------------- : Includes

#include <util/prec.hpp>
#include <gui/control/card_look_editor.hpp>
#include <gui/value/editor.hpp>
#include <data/set.hpp>
#include <data/game.hpp>
#include <data/card.hpp>
#include <data/stylesheet.hpp>
#include <data/action/set.hpp>
#include <data/action/value.hpp>
#include <data/field/choice.hpp>
#include <data/field/color.hpp>

// ----------------------------------------------------------------------------- : CardLookEditor

static const int GAP = 8;                                          // between the menus
static const int PADDING = ValueViewer::NATIVE_BOX_PADDING + 1;    // around a value, includes the border

CardLookEditor::CardLookEditor(Window* parent, int id)
  : NativeLookEditor(parent, id, wxBORDER_NONE | wxVSCROLL)
{}

vector<FieldP> CardLookEditor::chooseFields() {
  vector<FieldP> main, colors, others;
  set->updateStyles(card, false); // to know which fields are visible
  FOR_EACH(style, stylesheet->card_style) {
    const FieldP& field = style->fieldP;
    const bool is_color = dynamic_cast<const ColorField*>(field.get());
    auto choice = dynamic_cast<const ChoiceStyle*>(style.get());
    if (!field->editable || !(is_color || choice)) continue;
    if (!style->visible || style->width <= 0 || style->height <= 0) continue;
    if (choice && (choice->render_style & RENDER_HIDDEN)) continue;
    // what is worth a column in the card list is important
    (field->card_list_visible ? main : is_color ? colors : others).push_back(field);
  }
  // the first one is the color of the card, keep the colors together
  main.insert(main.begin() + min<size_t>(1, main.size()), colors.begin(), colors.end());
  const size_t main_count = main.empty() ? COLUMNS : main.size();
  main.insert(main.end(), others.begin(), others.end());
  has_more = main.size() > main_count;
  if (has_more && !all) main.resize(main_count);
  return main;
}

void CardLookEditor::showCard(const CardP& new_card) {
  if (!set) return;
  if (!new_card) {
    clear();
    return;
  }
  const StyleSheetP new_stylesheet = set->stylesheetForP(new_card);
  const bool same_stylesheet = stylesheet == new_stylesheet;
  card = new_card;
  stylesheet = new_stylesheet;
  vector<FieldP> new_fields = chooseFields();
  if (!same_stylesheet || fields != new_fields || viewers.empty()) {
    // the viewers have to be gone before their styles are
    viewers.clear();
    styles.clear();
    fields = new_fields;
    styles.init(set->game->card_fields);
    FOR_EACH(style, styles) {
      auto it = find(fields.begin(), fields.end(), style->fieldP);
      style->visible = it != fields.end();
      style->z_index = int(it - fields.begin()); // viewers are sorted by this
      if (!style->visible) continue;
      // the icons for the choices
      auto to   = dynamic_cast<ChoiceStyle*>(style.get());
      auto from = dynamic_cast<ChoiceStyle*>(stylesheet->card_style.tryGet(style->fieldP).get());
      if (to && from) {
        to->image         = from->image;
        to->choice_images = from->choice_images;
        if (!to->choice_images.empty()) to->render_style = RENDER_BOTH;
      }
    }
    setStyles(stylesheet, styles);
  }
  setData(card->data);
}

void CardLookEditor::showAll(bool new_all) {
  all = new_all;
  showCard(card);
}

void CardLookEditor::updateFields() {
  update_pending = false;
  if (!set || !card || chooseFields() == fields) return;
  const FieldP selected = current_viewer ? current_viewer->getField() : FieldP();
  showCard(card);
  // the viewers are new, but the user can still be using the same field
  FOR_EACH(v, viewers) {
    if (v->getField() == selected) select(v.get());
  }
  GetParent()->Layout();
}

void CardLookEditor::onChangeSet() {
  clear();
}

void CardLookEditor::clear() {
  card = CardP();
  stylesheet = StyleSheetP();
  viewers.clear();
  fields.clear();
  has_more = false;
  NativeLookEditor::onInit();
  onChange(true);
}

void CardLookEditor::onAction(const Action& action, bool undone) {
  TYPE_CASE_(action, DisplayChangeAction) {
    showCard(card);
    return;
  }
  NativeLookEditor::onAction(action, undone);
  TYPE_CASE(action, ValueAction) {
    // not now, because the action can come from one of our own editors
    if (action.card == card.get() && !update_pending) {
      update_pending = true;
      CallAfter(&CardLookEditor::updateFields);
    }
  }
}

// ----------------------------------------------------------------------------- : Layout

double CardLookEditor::boxHeight() const {
  return max(20, GetCharHeight() + 4);
}
double CardLookEditor::rowHeight() const {
  return GetCharHeight() + 2 + boxHeight() + 2 * PADDING + GAP;
}

RealPoint CardLookEditor::labelPosition(const ValueViewer&) const {
  return RealPoint(-PADDING, -PADDING - GetCharHeight() - 2);
}

double CardLookEditor::labelWidth(const ValueViewer& v) const {
  return v.bounding_box.width + 2 * PADDING;
}

int CardLookEditor::rowCount() const {
  return max(1, (int)(viewers.size() + COLUMNS - 1) / COLUMNS);
}

wxSize CardLookEditor::DoGetBestSize() const {
  return wxSize(400, int(min(rowCount(), MAX_VISIBLE_ROWS) * rowHeight() - GAP + 1));
}

void CardLookEditor::resizeViewers() {
  const double column_width = (GetClientSize().x + GAP) / (double)COLUMNS;
  int i = 0;
  FOR_EACH(v, viewers) {
    const int row = i / COLUMNS;
    v->bounding_box = RealRect(
      (i % COLUMNS) * column_width + PADDING,
      (row + 1) * rowHeight() - GAP - PADDING - boxHeight(),
      column_width - GAP - 2 * PADDING,
      boxHeight());
    if (ValueEditor* e = v->getEditor()) e->determineSize();
    v->bounding_box.height = boxHeight();
    ++i;
  }
  updateScrollbar(int(rowCount() * rowHeight() - GAP + 1));
  InvalidateBestSize();
}

//+----------------------------------------------------------------------------+
//| Description:  Magic Set Editor - Program to make card games                |
//| Copyright:    (C) Twan van Laarhoven and the other MSE developers          |
//| License:      GNU General Public License 2 or later (see file COPYING)     |
//+----------------------------------------------------------------------------+

// ----------------------------------------------------------------------------- : Includes

#include <util/prec.hpp>
#include <gui/set/style_panel.hpp>
#include <gui/set/window.hpp>
#include <gui/control/package_list.hpp>
#include <gui/control/card_viewer.hpp>
#include <gui/control/native_look_editor.hpp>
#include <gui/util.hpp>
#include <util/window_id.hpp>
#include <data/set.hpp>
#include <data/settings.hpp>
#include <data/game.hpp>
#include <data/card.hpp>
#include <data/stylesheet.hpp>
#include <data/action/set.hpp>
#include <data/action/value.hpp>

// ----------------------------------------------------------------------------- : StylePanel : initialization

StylePanel::StylePanel(Window* parent, int id)
  : SetWindowPanel(parent, id)
{
  // delayed initialization by initControls()
}

void StylePanel::initControls() {
  // init controls
  preview       = new CardViewer   (this, wxID_ANY);
  list          = new PackageList  (this, wxID_ANY);
  use_for_all   = new wxButton     (this, ID_STYLE_USE_FOR_ALL, _BUTTON_("use for all cards"));

  stylesheet_filter = new FilterCtrl(this, ID_STYLESHEET_FILTER, _LABEL_("search stylesheet list"), _HELP_("search stylesheet list control"));
  stylesheet_filter->setFilter(stylesheet_filter_value);

  // init sizer
  wxSizer* s = new wxBoxSizer(wxHORIZONTAL);
  s->Add(preview, 0, wxRIGHT, 6);
  wxSizer* s2 = new wxBoxSizer(wxVERTICAL);
  frame_of = new wxStaticText(this, wxID_ANY, _(" "), wxDefaultPosition, wxDefaultSize, wxST_ELLIPSIZE_END);
  s2->Add(frame_of, 0, wxEXPAND | wxBOTTOM, 4);
  s2->Add(list, 0, wxEXPAND | wxBOTTOM, 4);
  wxSizer* s3 = new wxBoxSizer(wxHORIZONTAL);
  s3->Add(stylesheet_filter, 0, wxALIGN_CENTER_VERTICAL);
  s3->AddStretchSpacer();
  s3->Add(use_for_all, 0, wxALIGN_CENTER_VERTICAL);
  s2->Add(s3, wxSizerFlags().Expand().Border(wxTOP | wxBOTTOM, 4));
  wxStaticBoxSizer* s4 = new wxStaticBoxSizer(wxVERTICAL, this, _LABEL_("styling options"));
  wxStaticBox* styling_box = s4->GetStaticBox();
  // use_custom_options and editor are created as children of the wxStaticBoxSizer otherwise they may be drawn underneath it
  use_custom_options = new wxCheckBox(styling_box, ID_STYLE_USE_CUSTOM, _BUTTON_("use custom styling options"));
  editor = new StylingEditor(styling_box, ID_EDITOR, wxNO_BORDER);
  option_filter = new FilterCtrl(styling_box, ID_STYLE_OPTION_FILTER, _LABEL_("search styling options"), _HELP_("search styling options"));
  option_filter->clearFilter();
  wxSizer* s5 = new wxBoxSizer(wxHORIZONTAL);
  s5->Add(option_filter, 0, wxALIGN_CENTER_VERTICAL);
  s5->Add(use_custom_options, 0, wxALIGN_CENTER_VERTICAL | wxLEFT, 12);
  s4->Add(s5, 0, wxEXPAND | wxALL, 4);
  s4->Add(editor, 2, wxEXPAND, 0);
  s2->Add(s4, 1, wxEXPAND);
  options_sizer = s4;
  s->Add(s2, 1, wxEXPAND, 8);
  SetSizer(s);
  s->SetSizeHints(this);
}

void StylePanel::initUI(wxToolBar* tb, wxMenuBar* mb) {
  if (!isInitialized()) {
    wxBusyCursor busy;
    initControls();
    CardP cur_card = card;
    onChangeSet();
    selectCard(cur_card);
  }
}

void StylePanel::updateListSize() {
  if (!isInitialized() || list_size_already_initialized) return;
  // how many columns fit?
  size_t fit_columns = (size_t)((GetSize().y - 400) / 152);
  // we only need enough columns to show all items
  int x_room = GetSize().x - editor->GetBestSize().x - 6;
  size_t need_columns = (size_t)ceil(list->requiredWidth() / (double)x_room);
  size_t column_count = max((size_t)1, min(fit_columns, need_columns));
  // change count
  if (column_count != list->column_count) {
    list->column_count = column_count;
    static_cast<SetWindow*>(GetParent())->fixMinWindowSize();
  }

  list_size_already_initialized = true;
}

wxSize StylePanel::minimumSize() const {
  wxSize size = SetWindowPanel::minimumSize();
  if (isInitialized() && settings.card_fit_window) {
    // the card gets smaller when there is less room
    const wxSize card_size = preview->GetBestSize();
    size.x -= max(0, card_size.x - 300);
    size.y  = max(min(size.y, 400), GetSizer()->GetItem(1)->GetMinSize().y);
  }
  return size;
}

bool StylePanel::Layout() {
  updateListSize();
  if (isInitialized() && set) preview->setZoom(settings.card_fit_window ? fit_zoom(*preview, wxSize(GetClientSize().x * 2 / 5, GetClientSize().y)) : 0);
  return SetWindowPanel::Layout();
}

// ----------------------------------------------------------------------------- : StylePanel

void StylePanel::onChangeSet() {
  if (!isInitialized()) return;
  list->showData<StyleSheet>(set->game->name() + _("*"));
  list->select(set->stylesheet->name(), false);
  editor->setSet(set);
  preview->setSet(set);
  card = CardP();
  use_for_all->Enable(false);
}

void StylePanel::onPackageListChange() {
  if (!isInitialized()) return;
  if (!list) return;
  list->showData<StyleSheet>(set->game->name() + _("*"));
  onFilterChange();
}

void StylePanel::onFilterChange() {
  if (list->hasSelection()) {
    StyleSheetP existingStylesheetSelection = list->getSelection<StyleSheet>(false);
    list->setFilter(stylesheet_filter->getFilter<PackageData>());
    list->select(existingStylesheetSelection->name());
  }
  else {
    list->setFilter(stylesheet_filter->getFilter<PackageData>());
  }
}

void StylePanel::onAction(const Action& action, bool undone) {
  if (!isInitialized()) return;
  TYPE_CASE_(action, ChangeSetStyleAction) {
    list->select(set->stylesheetFor(card).name(), false);
    editor->showCard(card);
  }
  TYPE_CASE(action, ChangeCardStyleAction) {
    if (action.card == card) {
      list->select(set->stylesheetFor(card).name(), false);
      editor->showCard(card);
    }
  }
  TYPE_CASE(action, ChangeCardHasStylingAction) {
    if (action.card == card) {
      editor->showCard(card);
    }
  }
  TYPE_CASE(action, ValueAction) {
    // is it a styling action?
    if (!action.card) {
      const StyleSheet& s = set->stylesheetFor(card);
      FOR_EACH_CONST(f, s.styling_fields) {
        if (action.valueP->fieldP == f) {
          // refresh the viewer
          preview->redraw();
          return;
        }
      }
    }
  }
  updateOptions();
}

void StylePanel::onStylesheetFilterUpdate(wxCommandEvent&) {
  onFilterChange();
}

void StylePanel::onOptionFilterUpdate(wxCommandEvent&) {
  editor->setOptionFilter(option_filter->getFilterString());
}

// ----------------------------------------------------------------------------- : Selection

CardP StylePanel::selectedCard() const {
  if (!isInitialized()) return CardP();
  return card;
}

void StylePanel::selectCard(const CardP& card) {
  this->card = card;
  if (!isInitialized()) return;
  preview->setCard(card);
  editor->showStylesheet(set->stylesheetForP(card));
  editor->showCard(card);
  list->select(set->stylesheetFor(card).name(), false);
  updateOptions();
}

void StylePanel::updateOptions() {
  use_for_all->Enable(card && card->stylesheet);
  use_custom_options->Enable((bool)card);
  use_custom_options->SetValue(card ? card->has_styling : false);
  // choosing a frame is only for this card, but the options are usually shared
  frame_of->SetLabelText(card ? _LABEL_1_("frame of card", card->identification()) : _LABEL_("no card for frame"));
  options_sizer->GetStaticBox()->SetLabel(card && card->has_styling ? _LABEL_("styling options of card") : _LABEL_("styling options"));
  // not all frames have options
  const bool has_options = !set->stylesheetFor(card).styling_fields.empty();
  if (options_sizer->AreAnyItemsShown() != has_options) {
    GetSizer()->Show(options_sizer, has_options, true);
    Layout();
  }
}

// ----------------------------------------------------------------------------- : Clipboard

// determine what control to use for clipboard actions
#define CUT_COPY_PASTE(op,return) \
  if (!isInitialized()) return false; \
  int id = focused_control(this); \
  if (id == ID_EDITOR) { return editor->op(); } \
  else                 { return false; }

bool StylePanel::canCopy()  const { CUT_COPY_PASTE(canCopy,  return) }
bool StylePanel::canCut()   const { CUT_COPY_PASTE(canCut,   return) }
bool StylePanel::canPaste() const { CUT_COPY_PASTE(canPaste, return) }
void StylePanel::doCopy()         { CUT_COPY_PASTE(doCopy,   return (void)) }
void StylePanel::doCut()          { CUT_COPY_PASTE(doCut,    return (void)) }
void StylePanel::doPaste()        { CUT_COPY_PASTE(doPaste,  return (void)) }
bool StylePanel::canSelectAll() const { CUT_COPY_PASTE(canSelectAll, return) }
void StylePanel::doSelectAll()        { CUT_COPY_PASTE(doSelectAll,  return (void)) }

// ----------------------------------------------------------------------------- : Events

void StylePanel::onStyleSelect(wxCommandEvent&) {
  if (!list->hasSelection() || !card) return;
  StyleSheetP stylesheet = list->getSelection<StyleSheet>();
  if (stylesheet->game != set->game) {
    throw PackageError(_("Stylesheet made for the wrong game"));
  }
  if (stylesheet == card->stylesheet) return;
  if (stylesheet == set->stylesheet) {
    // select no special style when selecting the same style as the set default
    stylesheet = StyleSheetP();
  }
  if (stylesheet == card->stylesheet) return;
  set->actions.addAction(make_unique<ChangeCardStyleAction>(card, stylesheet));
  Layout();
}

void StylePanel::onUseForAll(wxCommandEvent&) {
  set->actions.addAction(make_unique<ChangeSetStyleAction>(*set, card));
  Layout();
}

void StylePanel::onUseCustom(wxCommandEvent&) {
  set->actions.addAction(make_unique<ChangeCardHasStylingAction>(*set, card));
}

BEGIN_EVENT_TABLE(StylePanel, wxPanel)
  EVT_GALLERY_SELECT(wxID_ANY,             StylePanel::onStyleSelect)
  EVT_COMMAND_RANGE(ID_STYLESHEET_FILTER, ID_STYLESHEET_FILTER, wxEVT_COMMAND_TEXT_UPDATED, StylePanel::onStylesheetFilterUpdate)
  EVT_COMMAND_RANGE(ID_STYLE_OPTION_FILTER, ID_STYLE_OPTION_FILTER, wxEVT_COMMAND_TEXT_UPDATED, StylePanel::onOptionFilterUpdate)
  EVT_BUTTON        (ID_STYLE_USE_FOR_ALL, StylePanel::onUseForAll)
  EVT_CHECKBOX      (ID_STYLE_USE_CUSTOM,  StylePanel::onUseCustom)
END_EVENT_TABLE()

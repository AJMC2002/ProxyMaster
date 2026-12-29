//+----------------------------------------------------------------------------+
//| Description:  Magic Set Editor - Program to make card games                |
//| Copyright:    (C) Twan van Laarhoven and the other MSE developers          |
//| License:      GNU General Public License 2 or later (see file COPYING)     |
//+----------------------------------------------------------------------------+

// ----------------------------------------------------------------------------- : Includes

#include <util/prec.hpp>
#include <gui/control/card_back_panel.hpp>
#include <gui/control/card_back_preview.hpp>
#include <gui/card_backs_window.hpp>
#include <data/settings.hpp>
#include <util/error.hpp>
#include <util/window_id.hpp>

const int SAVE_DELAY = 800; // milliseconds

// ----------------------------------------------------------------------------- : CardBackPanel

CardBackPanel::CardBackPanel(Window* parent)
  : wxPanel(parent, wxID_ANY) {
  preview = new CardBackPreview(this, library, pictures, letters, [this] { onChange(); });
  choice = new wxChoice(this, wxID_ANY);
  wxButton* edit = new wxButton(this, wxID_ANY, _BUTTON_("edit card back"));
  edit->SetToolTip(_HELP_("card backs"));
  wxButton* flip = new wxButton(this, ID_CARD_FLIP, _BUTTON_("flip card"));
  flip->SetToolTip(_HELP_("flip card"));
  // init sizer
  wxSizer* s = new wxBoxSizer(wxVERTICAL);
  s->Add(preview);
  controls = new wxBoxSizer(wxVERTICAL);
  wxFlexGridSizer* grid = new wxFlexGridSizer(2, 4, 8);
  grid->AddGrowableCol(1);
  grid->Add(new wxStaticText(this, wxID_ANY, _LABEL_("card back of all cards")), 0, wxALIGN_CENTER_VERTICAL);
  wxSizer* s2 = new wxBoxSizer(wxHORIZONTAL);
  s2->Add(choice, 1, wxALIGN_CENTER_VERTICAL | wxRIGHT, 4);
  s2->Add(edit, 0, wxALIGN_CENTER_VERTICAL);
  grid->Add(s2, 1, wxEXPAND);
  const String labels[] = {_LABEL_("card back title"), _LABEL_("card back subtitle"), _LABEL_("card back footer")};
  for (int i = 0; i < BACK_LINE_COUNT; ++i) {
    text[i] = new wxTextCtrl(this, wxID_ANY);
    text[i]->Bind(wxEVT_TEXT, [this, i](wxCommandEvent&) { onText(i); });
    grid->Add(new wxStaticText(this, wxID_ANY, labels[i]), 0, wxALIGN_CENTER_VERTICAL);
    grid->Add(text[i], 1, wxEXPAND);
  }
  controls->Add(grid, 0, wxEXPAND | wxTOP, 8);
  controls->Add(flip, 0, wxTOP, 8);
  s->Add(controls, 0, wxEXPAND);
  SetSizer(s);
  // events
  choice->Bind(wxEVT_CHOICE, [this](wxCommandEvent&) { onSelect(); });
  edit->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { onEdit(); });
  save_timer.Bind(wxEVT_TIMER, [this](wxTimerEvent&) { save(); });
}

CardBackPanel::~CardBackPanel() {
  save();
}

void CardBackPanel::open() {
  reload();
  prepare_card_back(wxGetTopLevelParent(this), library.current());
  preview->update();
}

void CardBackPanel::reload() {
  save_timer.Stop();
  library.load(settings.card_back.utf8_string());
  updateChoice();
  updateText();
}

bool CardBackPanel::save() {
  save_timer.Stop();
  try {
    library.save();
    return true;
  } catch (const Error& e) {
    handle_error(e);
    return false;
  }
}

void CardBackPanel::setCardSize(const wxSize& card, int available_height) {
  const int height = max(100, min(card.y, available_height - controls->CalcMin().y));
  const wxSize size(height * CARD_BACK_WIDTH / CARD_BACK_HEIGHT, height);
  if (preview->GetMinSize() != size) {
    preview->SetMinSize(size);
    preview->SetMaxSize(size);
  }
}

void CardBackPanel::updateChoice() {
  choice->Clear();
  FOR_EACH_CONST(back, library.all()) choice->Append(card_back_label(back));
  choice->SetSelection((int)library.selectedIndex());
}

void CardBackPanel::updateText() {
  for (int i = 0; i < BACK_LINE_COUNT; ++i) text[i]->ChangeValue(String::FromUTF8(library.current().lines[i].text));
  preview->update();
}

void CardBackPanel::storeSelected() {
  settings.card_back = String::FromUTF8(library.current().id);
  // also print this one, but only if the other side of the paper is used
  if (!settings.print_card_back.empty()) settings.print_card_back = settings.card_back;
}

void CardBackPanel::onSelect() {
  if (save()) library.select(choice->GetSelection());
  choice->SetSelection((int)library.selectedIndex());
  prepare_card_back(wxGetTopLevelParent(this), library.current());
  storeSelected();
  updateText();
}

void CardBackPanel::onText(int line) {
  if (!library.canChange()) {
    // the default one stays the same, make another one based on it
    try {
      library.add(classic_card_back(), _LABEL_("new card back").utf8_string());
    } catch (const Error& e) {
      handle_error(e);
      updateText();
      return;
    }
    updateChoice();
    storeSelected();
  }
  library.current().lines[line].text = text[line]->GetValue().utf8_string();
  onChange();
}

void CardBackPanel::onChange() {
  library.change();
  save_timer.StartOnce(SAVE_DELAY);
  preview->update();
}

void CardBackPanel::onEdit() {
  if (!save()) return;
  settings.card_back = show_card_backs_window(wxGetTopLevelParent(this), settings.card_back);
  reload();
  storeSelected();
}

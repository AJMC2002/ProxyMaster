//+----------------------------------------------------------------------------+
//| Description:  Magic Set Editor - Program to make card games                |
//| Copyright:    (C) Twan van Laarhoven and the other MSE developers          |
//| License:      GNU General Public License 2 or later (see file COPYING)     |
//+----------------------------------------------------------------------------+

// ----------------------------------------------------------------------------- : Includes

#include <util/prec.hpp>
#include <gui/card_lookup_window.hpp>
#include <gui/card_search_panel.hpp>
#include <gui/add_cards.hpp>
#include <data/action/set.hpp>
#include <data/card.hpp>
#include <data/game.hpp>
#include <data/field/image.hpp>
#include <data/field/text.hpp>
#include <data/set.hpp>
#include <data/settings.hpp>
#include <util/download.hpp>
#include <util/uid.hpp>
#include <wx/filedlg.h>
#include <wx/tokenzr.h>

// ----------------------------------------------------------------------------- : CardLookupWindow

CardLookupWindow::CardLookupWindow(Window* parent, const SetP& set)
  : wxDialog(parent, wxID_ANY, _TITLE_("look up cards"), wxDefaultPosition, wxDefaultSize, wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER)
  , set(set)
{
  search = new CardSearchPanel(this, [this](const CardListEntry& entry) { addToList(entry); });
  list = new wxTextCtrl(this, wxID_ANY, String(), wxDefaultPosition, wxSize(340, 220), wxTE_MULTILINE);
  wxButton* open_file = new wxButton(this, wxID_OPEN, _BUTTON_("open card list"));
  with_images = new wxCheckBox(this, wxID_ANY, _BUTTON_("look up images"));
  with_images->SetValue(settings.allow_image_download);
  with_images->Enable(settings.allow_image_download);
  all_copies = new wxCheckBox(this, wxID_ANY, _BUTTON_("look up copies"));
  all_copies->SetValue(true);
  with_tokens = new wxCheckBox(this, wxID_ANY, _BUTTON_("look up tokens"));
  with_images->SetToolTip(_HELP_("look up images"));
  all_copies->SetToolTip(_HELP_("look up copies"));
  with_tokens->SetToolTip(_HELP_("look up tokens"));
  wxSizer* s = new wxBoxSizer(wxVERTICAL);
  wxSizer* s2 = new wxBoxSizer(wxHORIZONTAL);
  s2->Add(search, 1, wxEXPAND | wxRIGHT, 16);
  wxSizer* s3 = new wxBoxSizer(wxVERTICAL);
  s3->Add(new wxStaticText(this, wxID_ANY, _LABEL_("look up cards")), 0, wxBOTTOM, 4);
  s3->Add(list, 1, wxEXPAND | wxBOTTOM, 8);
  s3->Add(new wxStaticText(this, wxID_ANY, _LABEL_("look up cards example")), 0, wxBOTTOM, 8);
  s3->Add(open_file, 0, wxBOTTOM, 12);
  s3->Add(with_images, 0, wxBOTTOM, 8);
  s3->Add(all_copies, 0, wxBOTTOM, 8);
  s3->Add(with_tokens, 0);
  s2->Add(s3, 1, wxEXPAND);
  s->Add(s2, 1, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, 12);
  s->Add(new wxStaticText(this, wxID_ANY, _LABEL_("look up cards source")), 0, wxLEFT | wxRIGHT | wxTOP, 12);
  s->Add(CreateButtonSizer(wxOK | wxCANCEL), 0, wxEXPAND | wxALL, 12);
  if (wxWindow* ok = FindWindow(wxID_OK)) {
    ok->SetLabel(_BUTTON_("look up cards"));
    ok->Disable();
  }
  SetSizerAndFit(s);
  CentreOnParent();
  search->focus();
}

void CardLookupWindow::addToList(const CardListEntry& entry) {
  vector<CardListEntry> added = parse_card_list(format_card_line(entry)); // to write the name in the same way
  if (added.empty()) return;
  String text;
  bool found = false;
  wxStringTokenizer lines(to_plain_card_list(list->GetValue()), _("\n"), wxTOKEN_RET_EMPTY);
  while (lines.HasMoreTokens()) {
    String line = lines.GetNextToken();
    vector<CardListEntry> cards = parse_card_list(line);
    if (!found && cards.size() == 1 && cards[0].sameCard(added[0])) {
      found = true;
      ++cards[0].count;
      line = format_card_line(cards[0]);
    }
    text += line + _("\n");
  }
  if (!found) text += format_card_line(entry) + _("\n");
  list->SetValue(text);
  list->ShowPosition(list->GetLastPosition());
}

void CardLookupWindow::onOpenFile(wxCommandEvent&) {
  String filename = wxFileSelector(_TITLE_("open card list"), settings.default_set_dir, String(), String(), _LABEL_("card list files") + _("|*.txt;*.csv;*.tsv;*.dek;*.dck;*.cod;*.dec|") + _LABEL_("all files") + _("|*"), wxFD_OPEN | wxFD_FILE_MUST_EXIST, this);
  if (filename.empty()) return;
  try {
    const std::string contents = read_whole_file(filename);
    String text = String::FromUTF8(contents.data(), contents.size());
    if (text.empty()) text = String(contents.data(), wxConvISO8859_1, contents.size());
    if (text.StartsWith(String(wxUniChar(0xFEFF)))) text = text.substr(1);
    vector<CardListEntry> entries = parse_card_list(text);
    if (entries.empty()) throw Error(_ERROR_("no cards in file"));
    String lines = to_plain_card_list(list->GetValue());
    if (!lines.empty() && !lines.EndsWith(_("\n"))) lines += _("\n");
    for (auto const& entry : entries) lines += format_card_line(entry) + _("\n");
    list->SetValue(lines);
  } catch (const Error& e) {
    wxMessageBox(e.what(), GetTitle(), wxOK | wxICON_ERROR, this);
  }
}

/// Did the user not change anything on this card?
static bool is_unused(const Card& card) {
  if (!card.notes.empty() || card.has_styling) return false;
  FOR_EACH_CONST(value, card.data) {
    if (auto text = dynamic_cast<const TextValue*>(value.get())) {
      if (value->fieldP->editable && value->fieldP->save_value && !text->value.isDefault() && !text->value().empty()) return false;
    } else if (auto image = dynamic_cast<const ImageValue*>(value.get())) {
      if (!image->filename.empty()) return false;
    }
  }
  return true;
}

bool CardLookupWindow::addCards(vector<CardListEntry>& entries, vector<String>& other_printings) {
  FoundCardMaker maker(this, set);
  if (!maker.findCards(entries)) return false;
  if (with_tokens->GetValue() && !maker.findTokens()) return false;
  if (!maker.prepare(with_images->GetValue())) return false;
  // Add them to the set
  wxBusyCursor wait;
  vector<CardP> cards, tokens;
  vector<CardListEntry> not_found;
  for (size_t i = 0 ; i < entries.size() ; ++i) {
    const FoundCard& found = maker.found[i];
    if (!found.found) {
      not_found.push_back(entries[i]);
      continue;
    }
    if (found.other_printing) other_printings.push_back(entries[i].line);
    vector<CardP> originals = maker.makeCards(found);
    const size_t first = cards.size();
    cards.insert(cards.end(), originals.begin(), originals.end());
    int count = all_copies->GetValue() ? entries[i].count : 1;
    for (int copy = 1; copy < count; ++copy) {
      vector<CardP> copies;
      FOR_EACH(card, originals) {
        // The copies use the same image file
        copies.push_back(make_intrusive<Card>(set.get(), card));
        copies.back()->uid = generate_uid();
      }
      if (copies.size() == 2) {
        // these were linked to the original
        for (auto const& card : copies) card->getLinkedUID(0).clear();
        link_faces(*set, copies[0], copies[1]);
      }
      cards.insert(cards.end(), copies.begin(), copies.end());
    }
    maker.makeTokens(found, cards.at(first), tokens);
  }
  cards.insert(cards.end(), tokens.begin(), tokens.end());
  if (!cards.empty()) {
    // A new set has a single empty card, that would be printed as well
    vector<CardP> empty_cards;
    if (set->cards.size() == 1 && is_unused(*set->cards[0])) empty_cards = set->cards;
    set->actions.addAction(make_unique<AddCardAction>(ADD, *set, cards));
    if (!empty_cards.empty()) set->actions.addAction(make_unique<AddCardAction>(REMOVE, *set, empty_cards));
  }
  entries = not_found;
  return true;
}

void CardLookupWindow::onOk(wxCommandEvent&) {
  vector<CardListEntry> entries = parse_card_list(list->GetValue());
  if (entries.empty()) return;
  vector<String> other_printings;
  try {
    if (!addCards(entries, other_printings)) {
      list->SetFocus(); // the progress window took the focus
      return;
    }
  } catch (const Error& e) {
    wxMessageBox(_ERROR_1_("can't look up cards", e.what()), _TITLE_("look up cards"), wxOK | wxICON_ERROR, this);
    list->SetFocus();
    return;
  }
  // Tell what is different from what was asked for
  auto join = [](const vector<String>& lines) {
    const size_t MAX_LINES = 10;
    String out;
    for (size_t i = 0 ; i < lines.size() && i < MAX_LINES ; ++i) out += _("\n    ") + lines[i];
    if (lines.size() > MAX_LINES) out += _("\n    ...");
    return out;
  };
  vector<String> not_found;
  for (auto const& entry : entries) not_found.push_back(entry.line);
  String message;
  if (!other_printings.empty()) message += _LABEL_1_("look up other printing", join(other_printings));
  if (!not_found.empty()) {
    if (!message.empty()) message += _("\n\n");
    message += _LABEL_1_("look up not found", join(not_found));
  }
  if (!message.empty()) wxMessageBox(message, _TITLE_("look up cards"), wxOK | wxICON_INFORMATION, this);
  if (not_found.empty()) {
    EndModal(wxID_OK);
  } else {
    // Keep these, so mistakes can be corrected
    String text;
    for (auto const& line : not_found) text += line + _("\n");
    list->SetValue(text);
    list->SetFocus();
  }
}

void CardLookupWindow::onText(wxCommandEvent&) {
  if (wxWindow* ok = FindWindow(wxID_OK)) ok->Enable(!trim(list->GetValue()).empty());
}

BEGIN_EVENT_TABLE(CardLookupWindow, wxDialog)
  EVT_BUTTON(wxID_OK, CardLookupWindow::onOk)
  EVT_BUTTON(wxID_OPEN, CardLookupWindow::onOpenFile)
  EVT_TEXT(wxID_ANY, CardLookupWindow::onText)
END_EVENT_TABLE()

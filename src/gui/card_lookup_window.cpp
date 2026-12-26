//+----------------------------------------------------------------------------+
//| Description:  Magic Set Editor - Program to make card games                |
//| Copyright:    (C) Twan van Laarhoven and the other MSE developers          |
//| License:      GNU General Public License 2 or later (see file COPYING)     |
//+----------------------------------------------------------------------------+

// ----------------------------------------------------------------------------- : Includes

#include <util/prec.hpp>
#include <gui/card_lookup_window.hpp>
#include <gui/card_search_panel.hpp>
#include <gui/package_install.hpp>
#include <gui/packages_window.hpp>
#include <data/action/set.hpp>
#include <data/card.hpp>
#include <data/game.hpp>
#include <data/set.hpp>
#include <data/settings.hpp>
#include <data/stylesheet.hpp>
#include <script/functions/construction_helper.hpp>
#include <util/download.hpp>
#include <util/io/package_manager.hpp>
#include <util/uid.hpp>
#include <wx/filedlg.h>
#include <wx/tokenzr.h>

// ----------------------------------------------------------------------------- : CardLookupWindow

bool CardLookupWindow::supports(const SetP& set) {
  return set && set->game && set->game->name() == _("magic");
}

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
  wxSizer* s = new wxBoxSizer(wxVERTICAL);
  wxSizer* s2 = new wxBoxSizer(wxHORIZONTAL);
  s2->Add(search, 1, wxEXPAND | wxRIGHT, 16);
  wxSizer* s3 = new wxBoxSizer(wxVERTICAL);
  s3->Add(new wxStaticText(this, wxID_ANY, _LABEL_("look up cards")), 0, wxBOTTOM, 4);
  s3->Add(list, 1, wxEXPAND | wxBOTTOM, 8);
  s3->Add(new wxStaticText(this, wxID_ANY, _LABEL_("look up cards example")), 0, wxBOTTOM, 8);
  s3->Add(open_file, 0, wxBOTTOM, 12);
  s3->Add(with_images, 0, wxBOTTOM, 8);
  s3->Add(all_copies, 0);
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

bool CardLookupWindow::installFrames(const vector<FoundCard>& found) {
  vector<String> missing;
  int count = 0;
  for (auto const& card : found) {
    for (auto const& face : card.faces) {
      Version version;
      if (face.stylesheet.empty() || package_manager.installedVersion(face.stylesheet, version)) continue;
      ++count;
      if (find(missing.begin(), missing.end(), face.stylesheet) == missing.end()) missing.push_back(face.stylesheet);
    }
  }
  if (missing.empty()) return true;
  int answer = wxMessageBox(_LABEL_1_("look up missing frames", String() << count), _TITLE_("look up cards"),
                            wxYES_NO | wxCANCEL | wxICON_QUESTION, this);
  if (answer == wxCANCEL) return false;
  return answer != wxYES || install_packages(this, missing);
}

void CardLookupWindow::setImage(Card& card, String field, const Image& img) {
  ImageValue* value = dynamic_cast<ImageValue*>(get_card_field_container(*set->game, card.data, field, true));
  if (!value) return;
  LocalFileName filename = set->newFileName(_("image"), _(".png"));
  if (!img.SaveFile(set->nameOut(filename), wxBITMAP_TYPE_PNG)) {
    throw Error(_ERROR_1_("can't write image to set", filename.toStringForKey()));
  }
  value->filename = filename;
}

vector<CardP> CardLookupWindow::makeCards(const FoundCard& found, const map<String,String>& images) {
  vector<CardP> cards;
  for (auto const& face : found.faces) {
    CardP card = make_intrusive<Card>(*set->game);
    Version version;
    if (!face.stylesheet.empty() && package_manager.installedVersion(face.stylesheet, version)) {
      ScriptValueP stylesheet = to_script(face.stylesheet);
      set_stylesheet_container(*set->game, card, stylesheet, _("stylesheet"), true);
      if (card->stylesheet) {
        for (auto const& option : face.styling) {
          Value* value = get_container(card->styling_data, _("styling"), canonical_name_form(option.first), true);
          if (!value) continue;
          ScriptValueP script_value = to_script(option.second);
          set_container(set.get(), value, _("styling"), script_value, option.first);
          card->has_styling = true;
        }
      }
    }
    for (auto const& field : face.fields) {
      String name = field.first;
      Value* value = get_card_field_container(*set->game, card->data, name, true);
      if (!value) continue; // this can be a different version of the template
      ScriptValueP script_value = to_script(field.second);
      set_container(set.get(), value, _("card"), script_value, name);
    }
    auto image = images.find(face.image_url);
    if (image != images.end()) {
      Image img;
      if (image_load_file(img, image->second) && img.IsOk()) {
        int split = lround(img.GetWidth() * face.second_image);
        if (split > 0 && split < img.GetWidth()) {
          setImage(*card, _("image"),   img.GetSubImage(wxRect(0, 0, split, img.GetHeight())));
          setImage(*card, _("image 2"), img.GetSubImage(wxRect(split, 0, img.GetWidth() - split, img.GetHeight())));
        } else {
          setImage(*card, _("image"), img);
        }
      }
    }
    cards.push_back(card);
  }
  return cards;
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

/// Link the front and back of a card
static void link_faces(vector<CardP>& cards) {
  if (cards.size() != 2) return;
  cards[0]->linked_card_1 = cards[1]->uid;
  cards[1]->linked_card_1 = cards[0]->uid;
  cards[0]->linked_relation_1 = "Back Face";
  cards[1]->linked_relation_1 = "Front Face";
}

bool CardLookupWindow::addCards(vector<CardListEntry>& entries, vector<String>& other_printings) {
  vector<FoundCard> found;
  unique_ptr<DownloadDirectory> temp;
  map<String,String> images;
  {
    PackagesProgressDialog progress(this, 0, 1);
    progress.SetTitle(_TITLE_("look up cards"));
    progress.setOverall(0, _LABEL_1_("looking up cards", String() << entries.size()));
    bool ok = find_magic_cards(entries, found, [&](long long, long long) {
      return progress.setDetail(0, -1, _LABEL_("connecting updates"));
    });
    progress.finish();
    if (!ok) return false;
  }
  if (!installFrames(found)) return false;
  if (with_images->GetValue()) {
    temp = make_unique<DownloadDirectory>();
    vector<Download> files;
    for (auto const& card : found) {
      for (auto const& face : card.faces) {
        if (face.image_url.empty() || images.count(face.image_url)) continue;
        String target = temp->path + _("/") + (String() << files.size()) + _(".jpg");
        images[face.image_url] = target;
        files.push_back({face.image_url, target});
      }
    }
    PackagesProgressDialog progress(this, 0, 1);
    progress.SetTitle(_TITLE_("look up cards"));
    progress.setOverall(0, _LABEL_1_("downloading card images", String() << files.size()));
    bool ok = download_files(files, [&](long long, long long) {
      return progress.setDetail(0, -1, _LABEL_("connecting updates"));
    });
    progress.finish();
    if (!ok) return false;
  }
  // Add them to the set
  wxBusyCursor wait;
  vector<CardP> cards;
  vector<CardListEntry> not_found;
  for (size_t i = 0 ; i < entries.size() ; ++i) {
    if (!found[i].found) {
      not_found.push_back(entries[i]);
      continue;
    }
    if (found[i].other_printing) other_printings.push_back(entries[i].line);
    vector<CardP> originals = makeCards(found[i], images);
    int count = all_copies->GetValue() ? entries[i].count : 1;
    for (int copy = 0 ; copy < count ; ++copy) {
      vector<CardP> copies;
      FOR_EACH(card, originals) {
        // The copies use the same image file
        CardP new_card = copy == 0 ? card : make_intrusive<Card>(set.get(), card);
        if (copy > 0) new_card->uid = generate_uid();
        copies.push_back(new_card);
      }
      link_faces(copies);
      cards.insert(cards.end(), copies.begin(), copies.end());
    }
  }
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

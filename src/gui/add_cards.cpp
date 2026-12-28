//+----------------------------------------------------------------------------+
//| Description:  Magic Set Editor - Program to make card games                |
//| Copyright:    (C) Twan van Laarhoven and the other MSE developers          |
//| License:      GNU General Public License 2 or later (see file COPYING)     |
//+----------------------------------------------------------------------------+

// ----------------------------------------------------------------------------- : Includes

#include <util/prec.hpp>
#include <gui/add_cards.hpp>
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
#include <util/tagged_string.hpp>

// ----------------------------------------------------------------------------- : New cards

void link_faces(const Set& set, CardP front, CardP back) {
  front->addLink(set, back, _("Front Face"), _("Back Face"));
}

/// The token frame to download if there is none for Magic
static const Char* MAGIC_TOKEN_STYLESHEET = _("magic-m15-mainframe-tokens.mse-style");

/// The installed token frame that looks most like the other cards in the set, or an empty string if there is none
static String find_token_stylesheet(const Set& set) {
  vector<PackagedP> found;
  package_manager.findMatching(set.game->name() + _("-*token*.mse-style"), found);
  const String card_style = set.stylesheet->name();
  String best;
  size_t best_match = 0;
  FOR_EACH(package, found) {
    const String name = package->relativeFilename();
    // names start with the kind of frame, for example "magic-old-token" is for "magic-old"
    size_t match = 0;
    while (match < name.size() && match < card_style.size() && name[match] == card_style[match]) ++match;
    if (best.empty() || match > best_match || (match == best_match && best != MAGIC_TOKEN_STYLESHEET && (name == MAGIC_TOKEN_STYLESHEET || name.size() < best.size()))) {
      best = name;
      best_match = match;
    }
  }
  return best;
}

bool can_add_tokens(const SetP& set) {
  return set && set->game && (set->game->isMagic() || !find_token_stylesheet(*set).empty());
}

CardP make_token(Window* parent, const SetP& set) {
  String stylesheet = find_token_stylesheet(*set);
  if (stylesheet.empty()) {
    if (wxMessageBox(_LABEL_("token frame missing"), _TITLE_("add token"), wxYES_NO | wxICON_QUESTION, parent) != wxYES) return CardP();
    stylesheet = MAGIC_TOKEN_STYLESHEET;
    if (!install_packages(parent, {stylesheet})) return CardP();
  }
  CardP card = make_intrusive<Card>(*set->game);
  card->stylesheet = package_manager.open<StyleSheet>(stylesheet);
  if (set->game->isMagic()) {
    String field = _("super type");
    if (Value* value = get_card_field_container(*set->game, card->data, field, true)) {
      ScriptValueP type = to_script(String(_("Token Creature")));
      set_container(set.get(), value, _("card"), type, field);
    }
  }
  return card;
}

// ----------------------------------------------------------------------------- : FoundCardMaker

bool can_look_up_cards(const SetP& set) {
  return set && set->game && set->game->isMagic();
}

FoundCardMaker::FoundCardMaker(Window* parent, const SetP& set, bool only_tokens)
  : parent(parent)
  , set(set)
  , only_tokens(only_tokens) {}

FoundCardMaker::~FoundCardMaker() {}

bool FoundCardMaker::withProgress(const String& text, const std::function<bool(const DownloadProgressCallback&)>& action) {
  PackagesProgressDialog progress(parent, 0, 1);
  progress.SetTitle(_TITLE_("look up cards"));
  progress.setOverall(0, text);
  bool ok = action([&](long long, long long) {
    return progress.setDetail(0, -1, _LABEL_("connecting updates"));
  });
  progress.finish();
  return ok;
}

bool FoundCardMaker::findCards(const vector<CardListEntry>& entries, bool exact_names) {
  return withProgress(_LABEL_1_("looking up cards", String() << entries.size()), [&](const DownloadProgressCallback& progress) {
    return find_magic_cards(entries, found, progress, exact_names);
  });
}

bool FoundCardMaker::findTokens() {
  bool any = any_of(found.begin(), found.end(), [](const FoundCard& card) { return !card.tokens.empty(); });
  return !any || withProgress(_LABEL_("looking up tokens"), [&](const DownloadProgressCallback& progress) {
    return find_magic_tokens(found, tokens, progress);
  });
}

vector<const FoundCard*> FoundCardMaker::cardsToMake() const {
  vector<const FoundCard*> out;
  if (!only_tokens) {
    for (auto const& card : found) out.push_back(&card);
  }
  for (auto const& token : tokens) out.push_back(&token.second);
  return out;
}

bool FoundCardMaker::prepare(bool with_images) {
  if (!installFrames()) return false;
  if (!with_images) return true;
  temp = make_unique<DownloadDirectory>();
  vector<Download> files;
  for (const FoundCard* card : cardsToMake()) {
    for (auto const& face : card->faces) {
      if (face.image_url.empty() || images.count(face.image_url)) continue;
      String target = temp->path + _("/") + (String() << files.size()) + _(".jpg");
      images[face.image_url] = target;
      files.push_back({face.image_url, target});
    }
  }
  return files.empty() || withProgress(_LABEL_1_("downloading card images", String() << files.size()), [&](const DownloadProgressCallback& progress) {
    return download_files(files, progress);
  });
}

bool FoundCardMaker::installFrames() {
  vector<String> missing;
  int count = 0;
  for (const FoundCard* card : cardsToMake()) {
    for (auto const& face : card->faces) {
      Version version;
      if (face.stylesheet.empty() || package_manager.installedVersion(face.stylesheet, version)) continue;
      ++count;
      if (find(missing.begin(), missing.end(), face.stylesheet) == missing.end()) missing.push_back(face.stylesheet);
    }
  }
  if (missing.empty()) return true;
  int answer = wxMessageBox(_LABEL_1_("look up missing frames", String() << count), _TITLE_("look up cards"),
    wxYES_NO | wxCANCEL | wxICON_QUESTION, parent);
  if (answer == wxCANCEL) return false;
  return answer != wxYES || install_packages(parent, missing);
}

void FoundCardMaker::setImage(Card& card, String field, const Image& img) {
  ImageValue* value = dynamic_cast<ImageValue*>(get_card_field_container(*set->game, card.data, field, true));
  if (!value) return;
  LocalFileName filename = set->newFileName(_("image"), _(".png"));
  if (!img.SaveFile(set->nameOut(filename), wxBITMAP_TYPE_PNG)) {
    throw Error(_ERROR_1_("can't write image to set", filename.toStringForKey()));
  }
  value->filename = filename;
}

vector<CardP> FoundCardMaker::makeCards(const FoundCard& found) {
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
          setImage(*card, _("image"), img.GetSubImage(wxRect(0, 0, split, img.GetHeight())));
          setImage(*card, _("image 2"), img.GetSubImage(wxRect(split, 0, img.GetWidth() - split, img.GetHeight())));
        } else {
          setImage(*card, _("image"), img);
        }
      }
    }
    cards.push_back(card);
  }
  if (cards.size() == 2) link_faces(*set, cards[0], cards[1]);
  return cards;
}

void FoundCardMaker::makeTokens(const FoundCard& found, const CardP& card, vector<CardP>& out, vector<ActionP>* links) {
  vector<CardP> made;
  vector<String> uids, relations;
  for (auto const& token : found.tokens) {
    auto it = tokens.find(token.id);
    if (it == tokens.end() || !it->second.found) continue;
    CardP& token_card = made_tokens[it->second.same_as.empty() ? token.id : it->second.same_as];
    if (!token_card) {
      vector<CardP> cards = makeCards(it->second);
      out.insert(out.end(), cards.begin(), cards.end());
      token_card = cards.front();
    }
    if (find(made.begin(), made.end(), token_card) != made.end()) continue;
    made.push_back(token_card);
    uids.push_back(token_card->uid);
    relations.push_back(token.emblem ? _("Emblem") : _("Token"));
  }
  // a card can only have a limited number of links, the ones that don't fit are left out
  vector<int> free_links = card->findFreeLinks(uids, set->card_uids);
  for (size_t i = 0; i < made.size() && i < free_links.size(); ++i) {
    int back = made[i]->findFreeLink(card->uid, set->card_uids);
    if (free_links[i] < 0 || back < 0) continue;
    // links to other new cards look like links to deleted cards, don't replace them
    if (!made[i]->getLinkedUID(back).empty()) continue;
    if (!links && !card->getLinkedUID(free_links[i]).empty()) continue;
    if (links) {
      CardP changed = card;
      links->push_back(make_intrusive<OneWayLinkCardsAction>(changed, uids[i], relations[i], free_links[i]));
    } else {
      card->getLinkedUID(free_links[i]) = uids[i];
      card->getLinkedRelation(free_links[i]) = relations[i];
    }
    made[i]->getLinkedUID(back) = card->uid;
    made[i]->getLinkedRelation(back) = _("Generator");
  }
}

// ----------------------------------------------------------------------------- : Tokens of cards

void add_tokens_of_cards(Window* parent, const SetP& set, const vector<CardP>& cards) {
  vector<CardP> generators;
  vector<CardListEntry> entries;
  FOR_EACH_CONST(card, cards) {
    CardListEntry entry;
    entry.name = trim(untag(card->identification()));
    if (entry.name.empty()) continue;
    entries.push_back(entry);
    generators.push_back(card);
  }
  try {
    FoundCardMaker maker(parent, set, true);
    vector<CardP> tokens;
    vector<ActionP> links;
    if (!entries.empty()) {
      if (!maker.findCards(entries, true) || !maker.findTokens() || !maker.prepare(settings.allow_image_download)) return;
      wxBusyCursor wait;
      for (size_t i = 0; i < generators.size(); ++i) {
        maker.makeTokens(maker.found[i], generators[i], tokens, &links);
      }
    }
    if (tokens.empty()) {
      wxMessageBox(_LABEL_("no tokens found"), _TITLE_("add token"), wxOK | wxICON_INFORMATION, parent);
      return;
    }
    auto action = make_unique<AddCardAction>(ADD, *set, tokens);
    action->card_link_actions.insert(action->card_link_actions.end(), links.begin(), links.end());
    set->actions.addAction(std::move(action));
  } catch (const Error& e) {
    wxMessageBox(_ERROR_1_("can't look up cards", e.what()), _TITLE_("add token"), wxOK | wxICON_ERROR, parent);
  }
}

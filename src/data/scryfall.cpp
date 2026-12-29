//+----------------------------------------------------------------------------+
//| Description:  Magic Set Editor - Program to make card games                |
//| Copyright:    (C) Twan van Laarhoven and the other MSE developers          |
//| License:      GNU General Public License 2 or later (see file COPYING)     |
//+----------------------------------------------------------------------------+

// ----------------------------------------------------------------------------- : Includes

#include <util/prec.hpp>
#include <data/scryfall.hpp>
#include <util/download.hpp>
#include <util/error.hpp>
#include <util/tagged_string.hpp>
#include <wx/tokenzr.h>
#include <boost/json.hpp>
#include <regex>

namespace json = boost::json;

// The rules for using this service are at https://scryfall.com/docs/api
const char*  SCRYFALL_API             = "https://api.scryfall.com";
const size_t MAX_CARDS_PER_REQUEST    = 75;
const int    TIME_BETWEEN_REQUESTS    = 500; // milliseconds

// ----------------------------------------------------------------------------- : Utility

static std::string to_utf8(const String& s) {
  const wxScopedCharBuffer utf8 = s.utf8_str();
  return std::string(utf8.data(), utf8.length());
}

static String from_utf8(const std::string& s) {
  return String::FromUTF8(s.data(), s.size());
}

// ----------------------------------------------------------------------------- : Converting cards

/// Get a string, the result is empty if there is none
static std::string get_string(const json::object& object, const char* key) {
  const json::value* value = object.if_contains(key);
  if (!value || !value->is_string()) return std::string();
  return std::string(value->as_string().data(), value->as_string().size());
}

static bool array_contains(const json::object& object, const char* key, const char* item) {
  const json::value* value = object.if_contains(key);
  if (!value || !value->is_array()) return false;
  for (auto const& v : value->as_array()) {
    if (v.is_string() && v.as_string() == item) return true;
  }
  return false;
}

static bool has_text(const std::string& text, const char* part) {
  return text.find(part) != std::string::npos;
}

/// Some symbols have a different name in the Magic templates
static std::string convert_symbol_names(std::string text) {
  static const std::regex phyrexian_hybrid("\\{(.)/(.)/P\\}"), phyrexian("\\{(.)/P\\}"), pawprint("\\{P\\}"), chaos("\\{CHAOS\\}"),
                          half("\\{H([WUBRGCS])\\}"), half_generic("\\{\xC2\xBD\\}");
  text = std::regex_replace(text, phyrexian_hybrid, "{H/$1/$2}");
  text = std::regex_replace(text, phyrexian,        "{H/$1}");
  text = std::regex_replace(text, pawprint,         "{J}");
  text = std::regex_replace(text, half,             "{|$1}");
  text = std::regex_replace(text, half_generic,     "{|1}");
  return std::regex_replace(text, chaos,            "{A}");
}

String convert_magic_symbols(const String& text) {
  return from_utf8(convert_symbol_names(to_utf8(text)));
}

/// Convert the text of a card to a tagged string
/** The text already has reminder texts, so the ones from the template are turned off with <kw-0> */
static String convert_text(const std::string& text) {
  static const std::regex symbol("\\{([A-Z0-9/|]+)\\}"), level("\\blevel (\\d)");
  // escape before adding tags
  std::string out = to_utf8(escape(from_utf8(convert_symbol_names(text))));
  out = std::regex_replace(out, symbol, "<sym>$1</sym>");
  out = std::regex_replace(out, level,  "level <nosym>$1</nosym>"); // the template thinks this is a mana cost
  String result = from_utf8(out);
  result.Replace(_("</sym><sym>"), _(""));
  return result.empty() ? result : _("<kw-0>") + result + _("</kw-0>");
}

static vector<std::string> split_lines(const std::string& text) {
  vector<std::string> lines;
  std::istringstream in(text);
  std::string line;
  while (std::getline(in, line)) {
    if (!line.empty()) lines.push_back(line);
  }
  return lines;
}

static String numbered(const char* before, int number, const char* after = "") {
  return String(before) << number << after;
}

/// The abilities of a planeswalker each have their own text box
static void convert_planeswalker(const std::string& text, FoundCardFace& out) {
  static const std::regex ability("(\\+|-|\xE2\x88\x92)?([0-9X]+): (.*)");
  int i = 0;
  for (auto const& line : split_lines(text)) {
    ++i;
    std::smatch m;
    if (std::regex_match(line, m, ability)) {
      String sign = m[1].str() == "+" ? _("+") : m[1].matched ? _("-") : _("");
      out.fields[numbered("loyalty cost ", i)]     = sign + from_utf8(m[2].str());
      out.fields[numbered("level ", i, " text")] = convert_text(m[3].str());
    } else {
      out.fields[numbered("level ", i, " text")] = convert_text(line);
    }
  }
}

static const char* const BOX_COUNTS[] = {"one", "two", "three", "four", "five", "six"};

/// The chapters of a saga each have their own text box, but some chapters share one
static void convert_saga(const std::string& text, FoundCardFace& out) {
  static const std::regex chapter("([IVX]+(?:, [IVX]+)*) \xE2\x80\x94 (.*)");
  int boxes = 0;
  String chapter_boxes, other;
  for (auto const& line : split_lines(text)) {
    std::smatch m;
    if (std::regex_match(line, m, chapter)) {
      ++boxes;
      out.fields[numbered("level ", boxes, " text")] = convert_text(m[2].str());
      std::string chapters = m[1].str();
      for (auto count = std::count(chapters.begin(), chapters.end(), ',') + 1 ; count > 0 ; --count) {
        chapter_boxes << boxes << _(",");
      }
    } else if (line[0] == '(') {
      // the template adds this reminder text
    } else if (boxes > 0 && other.empty() && line.compare(0, 3, "\xE2\x80\xA2") == 0) {
      // options of the previous chapter
      out.fields[numbered("level ", boxes, " text")] += _("\n") + convert_text(line);
    } else {
      if (!other.empty()) other += _("\n");
      other += convert_text(line);
    }
  }
  if (!other.empty()) out.fields[_("rule text 2")] = other;
  if (boxes > 0) out.styling[_("chapter textboxes")] = BOX_COUNTS[min(boxes, 6) - 1];
  out.styling[_("snap chapter to box")] = chapter_boxes;
}

/// The levels of a class are separated by the cost to get the next one
static void convert_class(const std::string& text, FoundCardFace& out) {
  static const std::regex next_level("(\\{.*\\}): Level \\d+");
  int level = 1;
  for (auto const& line : split_lines(text)) {
    std::smatch m;
    if (std::regex_match(line, m, next_level)) {
      ++level;
      out.fields[numbered("level ", level + 7, " text")] = convert_text(m[1].str() + ":");
    } else if (line[0] != '(') {
      String& value = out.fields[numbered("level ", level, " text")];
      if (!value.empty()) value += _("\n");
      value += convert_text(line);
    }
  }
  out.styling[_("other options")] = _("class");
}

/// A case has an ability, a way to solve it, and an ability after that
static void convert_case(const std::string& text, FoundCardFace& out) {
  int part = 1;
  for (auto const& line : split_lines(text)) {
    if (has_text(line, "To solve \xE2\x80\x94")) part = 2;
    if (has_text(line, "Solved \xE2\x80\x94"))   part = 3;
    String& value = out.fields[numbered("level ", part, " text")];
    if (!value.empty()) value += _("\n");
    value += convert_text(line);
  }
  out.styling[_("other options")] = _("case");
}

/// The value of the card color field for a card that has these colors, but no mana cost
static String convert_colors(const json::object& object, const char* key) {
  static const char* const COLORS[][2] = {{"W","white"}, {"U","blue"}, {"B","black"}, {"R","red"}, {"G","green"}};
  String out;
  int count = 0;
  for (auto const& color : COLORS) {
    if (!array_contains(object, key, color[0])) continue;
    if (count++) out += _(", ");
    out += color[1];
  }
  if (count > 1) out += _(", multicolor");
  return out;
}

/// Add the values for a face to a card
/** @param source  The face, or the whole card if there is only one
 *  @param suffix  What to add to the names of the fields, for example " 2"
 */
static void convert_face(const json::object& card, const json::object& source, const String& suffix, bool special_boxes, FoundCardFace& out) {
  std::string type = get_string(source, "type_line");
  std::string text = get_string(source, "oracle_text");
  std::string cost = get_string(source, "mana_cost");
  auto set = [&](const char* field, const String& value) {
    if (!value.empty()) out.fields[String(field) + suffix] = value;
  };
  set("name", escape(from_utf8(get_string(source, "name"))));
  set("casting cost", from_utf8(convert_symbol_names(cost)));
  static const std::string dash = " \xE2\x80\x94 ";
  size_t pos = type.find(dash);
  set("super type", escape(from_utf8(type.substr(0, pos))));
  if (pos != std::string::npos) set("sub type", escape(from_utf8(type.substr(pos + dash.size()))));
  set("power",     from_utf8(get_string(source, "power")));
  set("toughness", from_utf8(get_string(source, "toughness")));
  set("loyalty",   from_utf8(get_string(source, "loyalty")));
  set("loyalty",   from_utf8(get_string(source, "defense")));
  // Stars are used for words that are not in italics
  std::string flavor = get_string(source, "flavor_text");
  flavor.erase(std::remove(flavor.begin(), flavor.end(), '*'), flavor.end());
  std::string artist = get_string(source, "artist");
  set("illustrator", escape(from_utf8(artist.empty() ? get_string(card, "artist") : artist)));
  // Rarity
  std::string rarity = get_string(card, "rarity");
  bool basic = has_text(type, "Basic ") && has_text(type, "Land");
  if      (basic)             rarity = "basic land";
  else if (rarity == "mythic") rarity = "mythic rare";
  else if (rarity == "bonus")  rarity = "special";
  set("rarity", from_utf8(rarity));
  if (!basic) set("flavor text", escape(from_utf8(flavor))); // on basic lands it would be on top of the mana symbol
  // Color, the template only knows it for cards with a mana cost
  if (cost.empty() && !has_text(type, "Land")) {
    String colors = convert_colors(source, "color_indicator");
    if (colors.empty()) colors = convert_colors(source, "colors");
    if (!colors.empty() && has_text(type, "Artifact")) colors += _(", artifact");
    set("card color", colors);
  }
  // Text
  if (special_boxes && has_text(type, "Planeswalker")) {
    convert_planeswalker(text, out);
  } else if (special_boxes && has_text(type, "Saga")) {
    convert_saga(text, out);
  } else if (special_boxes && has_text(type, "Class") && has_text(type, "Enchantment")) {
    convert_class(text, out);
  } else if (special_boxes && has_text(type, "Case") && has_text(type, "Enchantment")) {
    convert_case(text, out);
  } else if (basic && text.size() > 2 && text[0] == '(') {
    // These have a large mana symbol instead of text
    static const char* const SYMBOLS[][2] = {{"{W}","white"}, {"{U}","blue"}, {"{B}","black"}, {"{R}","red"}, {"{G}","green"}, {"{C}","colorless"}};
    for (auto const& symbol : SYMBOLS) {
      if (has_text(text, symbol[0])) set("watermark", String("mana symbol ") + symbol[1]);
    }
  } else {
    set("rule text", convert_text(text));
  }
}

/// Which frame does this card need?
static String find_stylesheet(const std::string& layout, const std::string& type, bool aftermath) {
  if (layout == "adventure" || layout == "omen" || layout == "prepare") return _("magic-m15-adventure.mse-style");
  if (layout == "split") return aftermath ? _("magic-m15-aftermath.mse-style") : _("magic-m15-split-fusable.mse-style");
  if (layout == "flip")  return _("magic-m15-flip.mse-style");
  if (has_text(type, "Planeswalker"))   return _("magic-m15-mainframe-planeswalker.mse-style");
  if (has_text(type, "Battle"))         return _("magic-m15-mainframe-battles.mse-style");
  if (has_text(type, "Enchantment") && (has_text(type, "Saga") || has_text(type, "Class") || has_text(type, "Case"))) {
    return _("magic-m15-saga.mse-style");
  }
  if (has_text(type, "Emblem"))         return _("magic-m15-emblem.mse-style");
  if (has_text(type, "Token"))          return _("magic-m15-mainframe-tokens.mse-style");
  return String();
}

static String find_image(const json::object& object, const char* version = "art_crop") {
  const json::value* images = object.if_contains("image_uris");
  return images && images->is_object() ? from_utf8(get_string(images->as_object(), version)) : String();
}

static FoundCard convert_card(const json::object& card) {
  FoundCard out;
  out.found = true;
  out.same_as = from_utf8(get_string(card, "oracle_id"));
  const json::value* parts = card.if_contains("all_parts");
  // tokens list themselves, sometimes a different printing
  if (parts && parts->is_array() && !has_text(get_string(card, "type_line"), "Token")) {
    for (auto const& p : parts->as_array()) {
      const json::object& part = p.as_object();
      // this also lists the card itself, and for tokens the cards that make them
      bool emblem = has_text(get_string(part, "type_line"), "Emblem");
      if (!emblem && get_string(part, "component") != "token") continue;
      if (get_string(part, "id") != get_string(card, "id")) out.tokens.push_back({from_utf8(get_string(part, "id")), emblem});
    }
  }
  std::string layout = get_string(card, "layout");
  bool aftermath = array_contains(card, "keywords", "Aftermath");
  const json::value* faces = card.if_contains("card_faces");
  // Two sided cards have an image for each face instead of one for the card. But the image can also be missing
  bool one_sided = !find_image(card).empty() || layout == "split" || layout == "flip" ||
                   layout == "adventure" || layout == "omen" || layout == "prepare";
  if (!faces || !faces->is_array() || faces->as_array().empty()) {
    FoundCardFace face;
    face.stylesheet = find_stylesheet(layout, get_string(card, "type_line"), aftermath);
    face.image_url  = find_image(card);
    convert_face(card, card, String(), true, face);
    out.faces.push_back(face);
  } else if (!one_sided) {
    for (auto const& f : faces->as_array()) {
      const json::object& source = f.as_object();
      FoundCardFace face;
      face.stylesheet = find_stylesheet(std::string(), get_string(source, "type_line"), false);
      face.image_url  = find_image(source);
      convert_face(card, source, String(), true, face);
      out.faces.push_back(face);
    }
  } else {
    // Multiple cards on the same side
    FoundCardFace face;
    face.stylesheet = find_stylesheet(layout, get_string(card, "type_line"), aftermath);
    face.image_url  = find_image(card);
    // The art of both halves is next to each other in one image
    if (layout == "split") face.second_image = aftermath ? 0.613 : 0.5;
    int i = 0;
    for (auto const& f : faces->as_array()) {
      if (++i > 4) break;
      convert_face(card, f.as_object(), i == 1 ? String() : numbered(" ", i), false, face);
    }
    out.faces.push_back(face);
  }
  return out;
}

// ----------------------------------------------------------------------------- : Looking up cards

/// Wait before the next request, returns false if the user cancelled
static bool wait_for_next_request(const DownloadProgressCallback& progress) {
  for (int waited = 0 ; waited < TIME_BETWEEN_REQUESTS ; waited += 50) {
    if (progress && !progress(0, -1)) return false;
    wxMilliSleep(50);
  }
  return true;
}

/// To compare names, ignoring things that are often left out or written in a different way
static std::string simplify_name(const std::string& name) {
  std::string out;
  for (unsigned char c : name) {
    if (c < 128 && isalnum(c)) out += (char)tolower(c);
  }
  return out;
}

static bool is_name_of(const json::object& card, const String& name) {
  return has_text(simplify_name(get_string(card, "name")), simplify_name(to_utf8(name)).c_str());
}

/// Look up cards by their exact identifiers, many at the same time. Calls on_found with the position in the list and the card
static bool find_collection(const json::array& identifiers, const DownloadProgressCallback& progress, const function<void(size_t, const json::object&)>& on_found) {
  DownloadDirectory temp;
  const String filename = temp.path + _("/cards.json");
  const String url = String(SCRYFALL_API) + _("/cards/collection");
  for (size_t start = 0; start < identifiers.size(); start += MAX_CARDS_PER_REQUEST) {
    size_t end = min(identifiers.size(), start + MAX_CARDS_PER_REQUEST);
    if (start > 0 && !wait_for_next_request(progress)) return false;
    json::object request;
    request["identifiers"] = json::array(identifiers.begin() + start, identifiers.begin() + end);
    if (!download_files({{url, filename, -1, from_utf8(json::serialize(request))}}, progress)) return false;
    try {
      json::value answer = json::parse(read_whole_file(filename));
      const json::array& missing = answer.at("not_found").as_array();
      const json::array& cards   = answer.at("data").as_array();
      // The cards are in the same order as we asked for them
      size_t next = 0;
      for (size_t i = start ; i < end ; ++i) {
        if (std::find(missing.begin(), missing.end(), identifiers[i]) != missing.end()) continue;
        on_found(i, cards.at(next++).as_object());
      }
    } catch (const std::exception&) {
      throw Error(_("Unexpected answer from ") + url);
    }
  }
  return true;
}

bool find_magic_tokens(const vector<FoundCard>& cards, map<String, FoundCard>& out, const DownloadProgressCallback& progress) {
  json::array identifiers;
  vector<String> ids;
  for (auto const& card : cards) {
    for (auto const& token : card.tokens) {
      if (out.count(token.id)) continue;
      out[token.id] = FoundCard();
      ids.push_back(token.id);
      json::object identifier;
      identifier["id"] = to_utf8(token.id);
      identifiers.push_back(identifier);
    }
  }
  return find_collection(identifiers, progress, [&](size_t i, const json::object& card) { out[ids[i]] = convert_card(card); });
}

bool find_magic_cards(const vector<CardListEntry>& entries, vector<FoundCard>& out, const DownloadProgressCallback& progress, bool exact_names) {
  out.assign(entries.size(), FoundCard());
  json::array identifiers;
  for (auto const& entry : entries) {
    json::object identifier;
    if (!entry.set_code.empty() && !entry.number.empty()) {
      identifier["collector_number"] = to_utf8(entry.number);
    } else {
      identifier["name"] = to_utf8(entry.name);
    }
    if (!entry.set_code.empty()) identifier["set"] = to_utf8(entry.set_code);
    identifiers.push_back(identifier);
  }
  if (!find_collection(identifiers, progress, [&](size_t i, const json::object& card) {
        if (is_name_of(card, entries[i].name)) out[i] = convert_card(card);
      })) return false;
  if (exact_names) return true;
  DownloadDirectory temp;
  const String filename = temp.path + _("/card.json");
  // Look for the rest one by one, this also finds names with small mistakes
  for (size_t i = 0 ; i < entries.size() ; ++i) {
    if (out[i].found) continue;
    if (!wait_for_next_request(progress)) return false;
    if (wxFileExists(filename)) wxRemoveFile(filename);
    String url = String(SCRYFALL_API) + _("/cards/named?fuzzy=") + percent_encode(entries[i].name);
    if (!download_files({{url, filename, -1, String(), true}}, progress)) return false;
    if (!wxFileExists(filename)) continue;
    try {
      out[i] = convert_card(json::parse(read_whole_file(filename)).as_object());
      out[i].other_printing = !entries[i].set_code.empty();
    } catch (const std::exception&) {
      throw Error(_("Unexpected answer from ") + url);
    }
  }
  return true;
}

// ----------------------------------------------------------------------------- : Set symbols

String magic_sets_url() {
  return String(SCRYFALL_API) + _("/sets");
}

vector<MagicSet> parse_magic_sets(const std::string& answer) {
  vector<MagicSet> out;
  try {
    const json::value data = json::parse(answer);
    const json::array& sets = data.at("data").as_array();
    map<std::string, std::string> symbols; // by code
    for (auto const& set : sets) symbols[get_string(set.as_object(), "code")] = get_string(set.as_object(), "icon_svg_uri");
    for (auto const& value : sets) {
      const json::object& set = value.as_object();
      const std::string symbol = get_string(set, "icon_svg_uri");
      if (symbol.empty()) continue;
      auto parent = symbols.find(get_string(set, "parent_set_code"));
      if (parent != symbols.end() && parent->second == symbol) continue;
      out.push_back({from_utf8(get_string(set, "name")), from_utf8(get_string(set, "code")).Upper(), from_utf8(get_string(set, "released_at")).Left(4), from_utf8(symbol)});
    }
  } catch (const std::exception&) {
    throw Error(_("Unexpected answer from ") + magic_sets_url());
  }
  return out;
}

vector<size_t> find_magic_sets(const vector<MagicSet>& sets, const String& text) {
  const wxArrayString words = wxStringTokenize(text.Lower());
  vector<size_t> exact, start, other;
  for (size_t i = 0; i < sets.size(); ++i) {
    const String name = sets[i].name.Lower(), code = sets[i].code.Lower();
    const bool matches = all_of(words.begin(), words.end(), [&](const String& word) {
      return name.Contains(word) || code.StartsWith(word) || sets[i].year == word;
    });
    if (!matches) continue;
    if (words.size() == 1 && code == words[0]) exact.push_back(i);
    else if (!words.empty() && name.StartsWith(words[0])) start.push_back(i);
    else other.push_back(i);
  }
  exact.insert(exact.end(), start.begin(), start.end());
  exact.insert(exact.end(), other.begin(), other.end());
  return exact;
}

// ----------------------------------------------------------------------------- : Searching

static String query_encode(const String& text) {
  String out = percent_encode(text);
  out.Replace(_("/"), _("%2F"));
  return out;
}

String card_names_url(const String& text) {
  return String(SCRYFALL_API) + _("/cards/autocomplete?q=") + query_encode(text);
}

String card_search_url(const String& text) {
  return String(SCRYFALL_API) + _("/cards/search?unique=cards&q=") + query_encode(text);
}

String token_search_url(const String& text) {
  // tokens with something else on the back are only combinations of others
  return String(SCRYFALL_API) + _("/cards/search?unique=cards&include_extras=true&q=") + query_encode(text + _(" (t:token or t:emblem) -layout:double_faced_token"));
}

static String card_printings_url(const String& query) {
  return String(SCRYFALL_API) + _("/cards/search?unique=prints&order=released&include_extras=true&q=") + query_encode(query);
}

/// Describe a token, for example "Bird 1/1 blue, Flying"
static String describe_token(const json::object& card) {
  static const char* const COLORS[][2] = {{"W", "white"}, {"U", "blue"}, {"B", "black"}, {"R", "red"}, {"G", "green"}};
  std::string type = get_string(card, "type_line");
  String label = from_utf8(get_string(card, "name"));
  if (!has_text(type, "Creature")) return label;
  label += _(" ") + from_utf8(get_string(card, "power")) + _("/") + from_utf8(get_string(card, "toughness"));
  String colors;
  for (auto const& color : COLORS) {
    if (array_contains(card, "colors", color[0])) colors += (colors.empty() ? _(" ") : _("-")) + String(color[1]);
  }
  label += colors.empty() ? _(" colorless") : colors;
  if (has_text(type, "Artifact")) label += _(" artifact");
  if (has_text(type, "Enchantment")) label += _(" enchantment");
  if (const json::value* keywords = card.if_contains("keywords")) {
    for (auto const& keyword : keywords->as_array()) label += _(", ") + from_utf8(std::string(keyword.as_string()));
  }
  return label;
}

vector<CardName> parse_card_names(const std::string& answer) {
  vector<CardName> names;
  try {
    json::value value = json::parse(answer);
    // These are names or complete cards
    for (auto const& item : value.at("data").as_array()) {
      CardName card;
      card.name = card.label = from_utf8(item.is_string() ? std::string(item.as_string()) : get_string(item.as_object(), "name"));
      if (card.name.empty()) continue;
      std::string id = item.is_object() ? get_string(item.as_object(), "oracle_id") : std::string();
      if (item.is_object() && has_text(get_string(item.as_object(), "type_line"), "Token")) card.label = describe_token(item.as_object());
      card.printings_url = card_printings_url(id.empty() ? _("!\"") + card.name + _("\"") : _("oracleid:") + from_utf8(id));
      names.push_back(card);
    }
  } catch (const std::exception&) {
    throw Error(_("Unexpected answer from ") + String(SCRYFALL_API));
  }
  return names;
}

/// Is this a card with the frame that was normal at the time?
static bool is_normal_printing(const json::object& card) {
  static const char* const NORMAL_SETS[] = {"core", "expansion", "masters", "draft_innovation", "commander", "starter"};
  std::string set_type = get_string(card, "set_type");
  bool normal_set = any_of(std::begin(NORMAL_SETS), std::end(NORMAL_SETS), [&](const char* type) { return set_type == type; });
  auto is_true = [&](const char* key) {
    const json::value* value = card.if_contains(key);
    return value && value->is_bool() && value->as_bool();
  };
  std::string set_code = get_string(card, "set");
  if (set_code == "plst" || set_code == "mb1" || set_code == "mb2") return false; // copies of cards from other sets
  return normal_set && !is_true("promo") && !is_true("digital") && !is_true("full_art") && get_string(card, "border_color") != "borderless" &&
    !array_contains(card, "frame_effects", "showcase") && !array_contains(card, "frame_effects", "extendedart") && !array_contains(card, "frame_effects", "inverted");
}

void sort_card_names(vector<CardName>& names, const String& text) {
  auto words_match = [&](const String& name) {
    const String lower = _(" ") + name.Lower();
    wxStringTokenizer words(text.Lower(), _(" "));
    while (words.HasMoreTokens()) {
      if (lower.find(_(" ") + words.GetNextToken()) == String::npos) return false;
    }
    return true;
  };
  std::stable_partition(names.begin(), names.end(), [&](const CardName& card) { return words_match(card.name); });
  // the first name of cards with two names is the most important one
  std::stable_partition(names.begin(), names.end(), [&](const CardName& card) { return words_match(card.name.BeforeFirst(_('/'))); });
}

vector<CardPrinting> parse_card_printings(const std::string& answer, String& next_url) {
  vector<CardPrinting> printings;
  next_url.clear();
  try {
    json::value value = json::parse(answer);
    next_url = from_utf8(get_string(value.as_object(), "next_page"));
    if (!next_url.StartsWith(SCRYFALL_API)) next_url.clear();
    for (auto const& item : value.at("data").as_array()) {
      const json::object& card = item.as_object();
      CardPrinting printing;
      printing.name = from_utf8(get_string(card, "name"));
      printing.set_code = from_utf8(get_string(card, "set"));
      printing.number = from_utf8(get_string(card, "collector_number"));
      printing.label = from_utf8(get_string(card, "set_name")) + _(" (") + printing.set_code.Upper() + _(") ") + printing.number +
        _(", ") + from_utf8(get_string(card, "released_at").substr(0, 4));
      printing.normal = is_normal_printing(card);
      printing.image_url = find_image(card, "normal");
      const json::value* faces = card.if_contains("card_faces");
      if (printing.image_url.empty() && faces && faces->is_array() && !faces->as_array().empty()) {
        printing.image_url = find_image(faces->as_array()[0].as_object(), "normal"); // the front
      }
      printings.push_back(printing);
    }
  } catch (const std::exception&) {
    throw Error(_("Unexpected answer from ") + String(SCRYFALL_API));
  }
  return printings;
}

//+----------------------------------------------------------------------------+
//| Description:  Magic Set Editor - Program to make card games                |
//| Copyright:    (C) Twan van Laarhoven and the other MSE developers          |
//| License:      GNU General Public License 2 or later (see file COPYING)     |
//+----------------------------------------------------------------------------+

// ----------------------------------------------------------------------------- : Includes

#include <util/prec.hpp>
#include <data/card_list.hpp>
#include <wx/tokenzr.h>
#include <regex>

const int MAX_COPIES = 99;

// ----------------------------------------------------------------------------- : Utility

static std::string to_utf8(const String& s) {
  const wxScopedCharBuffer utf8 = s.utf8_str();
  return std::string(utf8.data(), utf8.length());
}

static String from_utf8(const std::string& s) {
  return String::FromUTF8(s.data(), s.size());
}

static String trimmed(String s) {
  return s.Trim().Trim(false);
}

/// Read a number of copies, 1 if there is none
static int parse_count(const String& text) {
  long count = 1;
  if (!text.empty() && !text.ToLong(&count)) return 1;
  return (int)max(0l, min((long)MAX_COPIES, count));
}

/// Set the name of the card. Sites write cards with two names in different ways, they can be found by the first one
static void set_name(CardListEntry& entry, const String& name) {
  size_t slash = name.find(_('/'));
  entry.name = trimmed(slash == String::npos || slash == 0 ? name : name.substr(0, slash));
  // Arena uses this for cards with different rules than the printed ones
  if (entry.name.size() > 3 && entry.name.StartsWith(_("A-")) && wxIsupper(entry.name[2])) entry.name = entry.name.substr(2);
}

static bool is_set_code(const String& text) {
  return text.size() >= 2 && text.size() <= 6 && all_of(text.begin(), text.end(), [](wxUniChar c) { return c.IsAscii() && wxIsalnum(c); });
}

bool CardListEntry::sameCard(const CardListEntry& that) const {
  return name.CmpNoCase(that.name) == 0 && set_code.CmpNoCase(that.set_code) == 0 && number.CmpNoCase(that.number) == 0;
}

String format_card_line(const CardListEntry& entry) {
  String line = String() << entry.count << _(" ") << entry.name;
  if (!entry.set_code.empty()) {
    line << _(" (") << entry.set_code.Upper() << _(")");
    if (!entry.number.empty()) line << _(" ") << entry.number;
  }
  return line;
}

// ----------------------------------------------------------------------------- : Tables

/// Split a line of a table, values can be in quotes
static vector<String> split_columns(const String& line, wxUniChar separator) {
  vector<String> columns(1);
  bool quoted = false;
  for (size_t i = 0; i < line.size(); ++i) {
    wxUniChar c = line[i];
    if (c == _('"')) {
      if (quoted && i + 1 < line.size() && line[i + 1] == _('"')) {
        columns.back() += c;
        ++i;
      } else {
        quoted = !quoted;
      }
    } else if (c == separator && !quoted) {
      columns.push_back(String());
    } else {
      columns.back() += c;
    }
  }
  for (auto& column : columns) column = trimmed(column);
  return columns;
}

/// Find the first of the names in the columns, or -1
static int find_column(const vector<String>& columns, const vector<String>& names) {
  for (auto const& name : names) {
    for (size_t i = 0; i < columns.size(); ++i) {
      if (columns[i].CmpNoCase(name) == 0) return (int)i;
    }
  }
  return -1;
}

/// Try to read the text as a table, returns false if it isn't one
static bool parse_table(const String& text, vector<CardListEntry>& entries) {
  wxStringTokenizer lines(text, _("\r\n"), wxTOKEN_STRTOK);
  if (!lines.HasMoreTokens()) return false;
  const String header = lines.GetNextToken();
  for (wxUniChar separator : {wxUniChar(','), wxUniChar(';'), wxUniChar('\t')}) {
    vector<String> columns = split_columns(header, separator);
    int name = find_column(columns, {_("card name"), _("name"), _("card")});
    int count = find_column(columns, {_("count"), _("quantity"), _("qty"), _("amount")});
    int set = find_column(columns, {_("set code"), _("edition code"), _("edition"), _("set")});
    int number = find_column(columns, {_("collector number"), _("collector #"), _("card number"), _("number")});
    if (name < 0 || (count < 0 && set < 0)) continue;
    while (lines.HasMoreTokens()) {
      vector<String> values = split_columns(lines.GetNextToken(), separator);
      auto get = [&](int column) { return column >= 0 && column < (int)values.size() ? values[column] : String(); };
      CardListEntry entry;
      entry.count = parse_count(get(count));
      set_name(entry, get(name));
      if (is_set_code(get(set))) { // it can also be the name of the set
        entry.set_code = get(set).Lower();
        entry.number = get(number).BeforeFirst(_('/')); // "146/249"
      }
      if (entry.count == 0 || entry.name.empty()) continue;
      entry.line = format_card_line(entry);
      entries.push_back(entry);
    }
    return true;
  }
  return false;
}

// ----------------------------------------------------------------------------- : XML

/// Get an attribute from the text of an xml tag
static String get_attribute(const String& tag, const String& name) {
  size_t start = tag.find(_(" ") + name + _("=\""));
  if (start == String::npos) return String();
  start += name.size() + 3;
  size_t end = tag.find(_('"'), start);
  if (end == String::npos) return String();
  String value = tag.substr(start, end - start);
  value.Replace(_("&apos;"), _("'"));
  value.Replace(_("&#39;"), _("'"));
  value.Replace(_("&quot;"), _("\""));
  value.Replace(_("&amp;"), _("&"));
  return value;
}

/// Read the cards from a .dek or .cod file. Their tags are <Cards Quantity="4" Name="..."/> and <card number="4" name="..."/>
static void parse_xml(const String& text, vector<CardListEntry>& entries) {
  for (size_t start = text.find(_('<')); start != String::npos; start = text.find(_('<'), start + 1)) {
    size_t end = text.find(_('>'), start);
    if (end == String::npos) return;
    String tag = text.substr(start + 1, end - start - 1);
    tag.Replace(_("\n"), _(" "));
    tag.Replace(_("\r"), _(" "));
    CardListEntry entry;
    if (tag.StartsWith(_("Cards "))) {
      set_name(entry, get_attribute(tag, _("Name")));
      entry.count = parse_count(get_attribute(tag, _("Quantity")));
    } else if (tag.StartsWith(_("card "))) {
      set_name(entry, get_attribute(tag, _("name")));
      entry.count = parse_count(get_attribute(tag, _("number")));
      entry.set_code = get_attribute(tag, _("setShortName")).Lower();
      if (!entry.set_code.empty()) entry.number = get_attribute(tag, _("collectorNumber"));
    }
    if (entry.count == 0 || entry.name.empty()) continue;
    entry.line = format_card_line(entry);
    entries.push_back(entry);
  }
}

// ----------------------------------------------------------------------------- : Text

/// Read a table or xml file, returns false if it is something else
static bool parse_structured_list(const String& text, vector<CardListEntry>& entries) {
  if (text.find(_("<Cards ")) != String::npos || text.find(_("<card ")) != String::npos) {
    parse_xml(text, entries);
    return true;
  }
  return parse_table(text, entries);
}

String to_plain_card_list(const String& text) {
  vector<CardListEntry> entries;
  if (!parse_structured_list(text, entries)) return text;
  String lines;
  for (auto const& entry : entries) lines += entry.line + _("\n");
  return lines;
}

vector<CardListEntry> parse_card_list(const String& original_text) {
  String text = original_text;
  text.Replace(_("\r\n"), _("\n")); // otherwise there are empty lines
  using std::regex;
  static const auto icase = regex::ECMAScript | regex::icase;
  static const regex header("(about|deck|main ?deck|main|sideboard|side|commanders?|companions?|maybeboard|considering|tokens?|"
                            "creatures?|instants?|sorcer(y|ies)|artifacts?|enchantments?|planeswalkers?|battles?|lands?|spells|others?)"
                            "\\s*(\\(\\d+\\)|\\[\\d+\\])?\\s*:?",
    icase);
  static const regex sideboard_prefix("SB:\\s*", icase);
  static const regex marks("\\s+(\\*[A-Za-z]+\\*|\\^[^^]*\\^|#.*$)");           // foil, color tag, tags
  static const regex category("\\s+\\[[^\\]]*\\]$");                            // "[Ramp]"
  static const regex bracket_set("(.*\\S)\\s+\\[([A-Z0-9]{3,6})\\](\\s+\\S+)?"); // "[M10] 146"
  static const regex set_first("(\\d+)\\s+\\[([A-Za-z0-9]{2,6})(?::([^\\]\\s]+))?\\]\\s+(.+)"); // "4 [M10:146] Lightning Bolt"
  static const regex number_before_set("(.*\\S)\\s+<([^>]*)>(?:\\s+\\[([A-Z0-9]{2,6})\\])?"); // "4 Lightning Bolt <146> [M10]"
  static const regex deck_name("(name|layout \\w+):.*", icase);
  static const regex entry_format("(?:(\\d{1,3})\\s*[xX]?\\s+)?(.+?)(?:\\s+\\(([A-Za-z0-9]{2,6})\\)(?:\\s+(\\S+))?)?");
  vector<CardListEntry> entries;
  if (parse_structured_list(text, entries)) return entries;
  bool in_about = false;
  wxStringTokenizer lines(text, _("\r\n"), wxTOKEN_RET_EMPTY_ALL);
  while (lines.HasMoreTokens()) {
    String original = trimmed(lines.GetNextToken());
    std::string line = to_utf8(original);
    if (line.empty()) {
      in_about = false;
      continue;
    }
    if (line[0] == '#' || line.compare(0, 2, "//") == 0) continue;
    if (std::regex_match(line, header)) {
      in_about = tolower(line[0]) == 'a' && tolower(line[1]) == 'b';
      continue;
    }
    if (in_about || std::regex_match(line, deck_name)) continue; // the name of the deck
    line = std::regex_replace(line, sideboard_prefix, "", std::regex_constants::match_continuous | std::regex_constants::format_first_only);
    line = std::regex_replace(line, marks, "");
    std::smatch m;
    if (std::regex_match(line, m, set_first)) {
      line = m[1].str() + " " + m[4].str() + " (" + m[2].str() + ") " + m[3].str();
    } else if (std::regex_match(line, m, number_before_set)) {
      bool is_number = isdigit((unsigned char)m[2].str()[0]); // it can also be the kind of frame
      line = m[1].str() + (m[3].matched ? " (" + m[3].str() + ")" + (is_number ? " " + m[2].str() : "") : "");
    } else if (std::regex_match(line, m, bracket_set) && m[1].str().find('(') == std::string::npos) {
      line = m[1].str() + " (" + m[2].str() + ")" + m[3].str();
    } else {
      line = std::regex_replace(line, category, "");
    }
    line = to_utf8(trimmed(from_utf8(line)));
    if (!std::regex_match(line, m, entry_format)) continue;
    CardListEntry entry;
    if (m[1].matched) entry.count = min(MAX_COPIES, std::stoi(m[1].str()));
    if (entry.count == 0) continue;
    set_name(entry, from_utf8(m[2].str()));
    entry.set_code = from_utf8(m[3].str()).Lower();
    entry.number = from_utf8(m[4].str());
    entry.line = original;
    if (!entry.name.empty()) entries.push_back(entry);
  }
  return entries;
}

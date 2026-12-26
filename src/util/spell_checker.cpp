//+----------------------------------------------------------------------------+
//| Description:  Magic Set Editor - Program to make card games                |
//| Copyright:    (C) Twan van Laarhoven and the other MSE developers          |
//| License:      GNU General Public License 2 or later (see file COPYING)     |
//+----------------------------------------------------------------------------+

// ----------------------------------------------------------------------------- : Includes

#include <util/prec.hpp>
#include <util/spell_checker.hpp>
#include <util/string.hpp>
#include <util/io/package_manager.hpp>
#include <util/file_utils.hpp>
#include <wx/tokenzr.h>

// ----------------------------------------------------------------------------- : Spell checker : construction

map<String,SpellCheckerP> SpellChecker::spellers;

/// Find the directory with the files for a language, returns false if there is none
/** The .dic file is not needed for packages that have their own word list */
static bool find_dictionary(const String& language, String& aff_path, String& dic_path, bool need_dic = true) {
  vector<String> dirs;
  dirs.push_back(package_manager.getDictionaryDir(true));
  dirs.push_back(package_manager.getDictionaryDir(false));
#if !defined(__WXMSW__) && !defined(__WXOSX__)
  // Dictionaries that are installed on the system
  String data_dirs;
  if (!wxGetEnv(_("XDG_DATA_DIRS"), &data_dirs) || data_dirs.empty()) data_dirs = _("/usr/local/share:/usr/share");
  wxStringTokenizer tokens(data_dirs, _(":"));
  while (tokens.HasMoreTokens()) dirs.push_back(tokens.GetNextToken() + _("/hunspell/"));
#endif
  FOR_EACH_CONST(dir, dirs) {
    if (dir.empty()) continue;
    // languages can be written as both en_US and en_us
    aff_path = find_ignoring_case(dir.substr(0, dir.size() - 1), language + _(".aff"));
    dic_path = find_ignoring_case(dir.substr(0, dir.size() - 1), language + _(".dic"));
    if (wxFileExists(aff_path) && (!need_dic || wxFileExists(dic_path))) return true; // only use files that belong together
  }
  return false;
}

SpellChecker* SpellChecker::get(const String& language) {
  auto it = spellers.find(language);
  if (it != spellers.end()) return it->second.get();
  SpellCheckerP& speller = spellers[language]; // also remember that there is no dictionary, so there is only one error
  String aff_path, dic_path;
  if (find_dictionary(language, aff_path, dic_path)) {
    speller = make_intrusive<SpellChecker>(aff_path.mb_str(), dic_path.mb_str());
  } else {
    queue_message(MESSAGE_WARNING, _("Dictionary not found for language: ") + language);
  }
  return speller.get();
}

SpellChecker* SpellChecker::get(const String& filename, const String& language) {
  String key = filename + _(".") + language;
  auto it = spellers.find(key);
  if (it != spellers.end()) return it->second.get();
  String path = package_manager.openFilenameFromPackage(nullptr, filename);
  SpellCheckerP& speller = spellers[key];
  size_t pos = path.find_last_of(_("/\\"));
  String dir = path.substr(0, pos), name = path.substr(pos + 1) + _(".") + language;
  String dic_path = find_ignoring_case(dir, name + _(".dic"));
  String aff_path = find_ignoring_case(dir, name + _(".aff"));
  String unused;
  if (wxFileExists(dic_path) && (wxFileExists(aff_path) || find_dictionary(language, aff_path, unused, false))) {
    speller = make_intrusive<SpellChecker>(aff_path.mb_str(), dic_path.mb_str());
  } else {
    queue_message(MESSAGE_WARNING, _("Dictionary '") + filename + _("' not found for language: ") + language);
  }
  return speller.get();
}

SpellChecker::SpellChecker(const char* aff_path, const char* dic_path)
  : Hunspell(aff_path,dic_path)
  , encoding(String(get_dic_encoding(), IF_UNICODE(wxConvLibc, wxSTRING_MAXLEN)))
{}

void SpellChecker::destroyAll() {
  spellers.clear();
}

// ----------------------------------------------------------------------------- : Spell checker : use

bool SpellChecker::convert_encoding(const String& word, CharBuffer& out) {
  // fix curly quotes, especially apstrophes
  String fixed;
  FOR_EACH_CONST(c,word) {
    if (c == LEFT_SINGLE_QUOTE || c == RIGHT_SINGLE_QUOTE) {
      fixed += _('\'');
    } else if (c == LEFT_DOUBLE_QUOTE || c == RIGHT_DOUBLE_QUOTE) {
      fixed += _('\"');
    } else if (c == 0x00C6) {
      // expand ligatures, TODO: put this in a better place
      fixed += _("Ae");
    } else if (c == 0x0132) {
      fixed += _("IJ");
    } else if (c == 0x0152) {
      fixed += _("Oe");
    } else if (c == 0xFB01) {
      fixed += _("fi");
    } else if (c == 0xFB02) {
      fixed += _("fl");
    } else {
      fixed += c;
    }
  }
  // convert encoding
  out = fixed.mb_str(encoding);
  if (!out || *out == '\0') {
    // If encoding fails we get an empty string, since the word was not empty this can never happen
    // words that can't be encoded are not in the dictionary, so they are wrong.
    return false;
  } else {
    return true;
  }
}

bool SpellChecker::spell(const String& word) {
  if (word.empty()) return true; // empty word is okay
  CharBuffer str;
  if (!convert_encoding(word,str)) return false;
  return Hunspell::spell(str);
}

void SpellChecker::suggest(const String& word, vector<String>& suggestions_out) {
  CharBuffer str;
  if (!convert_encoding(word,str)) return;
  // call Hunspell
  char** suggestions;
  int num_suggestions = Hunspell::suggest(&suggestions, str);
  // copy sugestions
  for (int i = 0 ; i < num_suggestions ; ++i) {
    suggestions_out.push_back(String(suggestions[i],encoding));
    free(suggestions[i]);
  }
  free(suggestions);
}

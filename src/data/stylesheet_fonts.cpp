//+----------------------------------------------------------------------------+
//| Description:  Magic Set Editor - Program to make card games                |
//| Copyright:    (C) Twan van Laarhoven and the other MSE developers          |
//| License:      GNU General Public License 2 or later (see file COPYING)     |
//+----------------------------------------------------------------------------+

// ----------------------------------------------------------------------------- : Includes

#include <util/prec.hpp>
#include <data/stylesheet_fonts.hpp>
#include <data/font.hpp>
#include <data/github_pack.hpp>
#include <util/io/package_manager.hpp>
#include <wx/arrstr.h>
#include <wx/filename.h>
#include <wx/fontenum.h>
#include <wx/sstream.h>

// ----------------------------------------------------------------------------- : Known fonts

/// A font in the "Magic - Fonts" directory of the repository with all Magic packages
struct KnownFont {
  const char* name; ///< As used by stylesheets, in lower case. A font can have multiple files
  const char* file; ///< With a directory if it is in "template specific fonts"
};

static const char* const MAGIC_REPOSITORY = "MagicSetEditorPacks/Full-Magic-Pack";

/// The fonts that are used by the stylesheets, except for those that come with Windows
static const vector<KnownFont>& known_fonts() {
  static const vector<KnownFont> fonts = {
    {"a.c.m.e. secret agent",             "Magic - Comic/acmesa.TTF"},
    {"alternategotno3d",                  "Magic - Baseball/AlternateGotNo3D.ttf"},
    {"amienne",                           "Magic - Dynamic/Amienne_0.ttf"},
    {"anime ace 2.0 bb",                  "Magic - Comic/animeace2_reg.ttf"},
    {"arsenal italic",                    "Magic - Persona 5/Arsenal-Italic.ttf"},
    {"arsenal regular",                   "Magic - Persona 5/Arsenal-Regular.ttf"},
    {"attic antique demibold",            "Magic - Horror/AtticAntique.ttf"},
    {"badhouseboldnumbers",               "Magic - VS/BadhouseBoldNumbers.ttf"},
    {"baloo regular",                     "Magic - Gatewatch Baseball/Baloo Regular.ttf"},
    {"beleren",                           "beleren-bold_P1.01.ttf"},
    {"beleren bold",                      "beleren-bold_P1.01.ttf"},
    {"beleren small caps",                "belerensmallcaps-bold.ttf"},
    {"beleren small caps bold",           "belerensmallcaps-bold.ttf"},
    {"birminghamtitling",                 "Magic - Comicbookguy/BirminghamTitling_0.ttf"},
    {"blue highway",                      "Magic - Intense Horizontal/BLUEHIGH_0.TTF"},
    {"brush script std",                  "Magic - Dynamic/BrushScriptStd.otf"},
    {"caesar dressing",                   "Magic - Sokrates/Caesar Dressing.ttf"},
    {"cartamarina",                       "Magic - Counter Sheet/CartaMarina.ttf"},
    {"cartamarinaallcaps",                "Magic - Counter Sheet/CartaMarinaAllCaps.ttf"},
    {"ccmeanwhile italic",                "Magic - Spiderman Panel/CCMeanwhile Italic.ttf"},
    {"ccmeanwhile regular",               "Magic - Spiderman Panel/CCMeanwhile Regular.ttf"},
    {"ccmeanwhile-bold",                  "Magic - Spiderman Panel/CCMeanwhile Bold.ttf"},
    {"ccrumble",                          "Magic - TMNT Sewer/CCRumble.ttf"},
    {"chantilly-medium-regular-allcaps",  "Magic - Doctor Who TARDIS/Chantilly-Medium-Regular-AllCaps.ttf"},
    {"christopherhand",                   "Magic - Intense Horizontal/Christopherhand-Normal_0.ttf"},
    {"copperplatetmed",                   "Magic - Hecatomb/CopperplateTMed.ttf"},
    {"daisy regular",                     "Magic - Outlaws/Daisy-Regular.ttf"},
    {"dasroy small caps",                 "Sagas/DasRoy Small Caps.ttf"},
    {"day roman",                         "Magic - Crystal/dayrom_.ttf"},
    {"dharmagothicmodified-heavy",        "Magic - Gatewatch Baseball/DharmaGothicModified-Heavy.ttf"},
    {"din next lt arabic bold allcaps",   "Magic - Assassin's Creed/DIN Next LT Arabic Bold AllCaps.ttf"},
    {"din next lt arabic medium allcaps", "Magic - Assassin's Creed/DIN Next LT Arabic Medium AllCaps.ttf"},
    {"fallouty",                          "Magic - Fallout/r_fallouty.ttf"},
    {"fontsona5royal",                    "Magic - Persona 5/Fontsona5Royal.ttf"},
    {"franklin gothic",                   "Magic - Baseball/FranklinGothic.ttf"},
    {"fritz quadrata cyrillic",           "Vanguard/Fritz Quadrata Cyrillic.ttf"},
    {"fugaz one",                         "Magic - Punk Show/FugazOne-Regular.ttf"},
    {"futura medium bt",                  "Magic - Gatewatch Baseball/Futura Medium BT.ttf"},
    {"futura medium italic bt",           "Magic - Gatewatch Baseball/Futura Medium Italic BT.ttf"},
    {"geishaholidayw00-regular",          "Geisha Holiday W00 Regular.ttf"},
    {"gentium",                           "Magic - Echo/GenR102.TTF"},
    {"gentium book basic",                "Magic - Space - Xerent/GenBkBasI_0.ttf"},
    {"gentium book basic",                "Magic - Space - Xerent/GenBkBasR_0.ttf"},
    {"gentium book basic italic",         "Magic - Space - Xerent/GenBkBasI_0.ttf"},
    {"gotham medium",                     "Magic - Mainframe Tokens/Gotham Medium Regular.ttf"},
    {"gotham pro",                        "Magic - Mainframe Tokens/Gotham Pro Black.ttf"},
    {"gotham pro black",                  "Magic - Mainframe Tokens/Gotham Pro Black.ttf"},
    {"gothic 821 condensed bt",           "Magic - Fallout/fallout.ttf"},
    {"hanleypro-sans",                    "Magic - Counter Sheet/HanleyPro-Sans.ttf"},
    {"harrowprint",                       "Magic - Cartoon/Harrowprint_0.ttf"},
    {"hecatomb titling",                  "Magic - Hecatomb/Hecatomb Titling.ttf"},
    {"helveticanowtext black",            "Magic - Thunder Junction Wanted Poster/HelveticaNowText Black.ttf"},
    {"incised901-norditalic-allcaps",     "Magic - Arcade/Incised901-NordItalic-AllCaps.ttf"},
    {"invocation calligraphr",            "Magic - Invocation/Invocation.ttf"},
    {"itc officina serif w04 allcaps",    "Magic - Thunder Junction Wanted Poster/ITC Officina Serif W04 AllCaps.ttf"},
    {"itc souvenir",                      "Magic - Dungeon Module/Souvenir-Bold.otf"},
    {"itc souvenir",                      "Magic - Dungeon Module/Souvenir-Demi.otf"},
    {"itc souvenir",                      "Magic - Dungeon Module/Souvenir-Medium.otf"},
    {"itc souvenir bold",                 "Magic - Dungeon Module/Souvenir-Bold.otf"},
    {"itc souvenir demi",                 "Magic - Dungeon Module/Souvenir-Demi.otf"},
    {"jogansoft-bold-allcaps",            "Magic - TMNT Pixel/JoganSoft-Bold-AllCaps.ttf"},
    {"l5rtitles",                         "Magic - L5R/L5RTitles.ttf"},
    {"magic symbols 2008",                "Magic - Urban/MagicSymbols2008.ttf"},
    {"magic-fomalhaut",                   "Magic - Stellar Sights/Magic-Fomalhaut.ttf"},
    {"magicmedieval",                     "MagicMedieval.ttf"},
    {"mane-regular",                      "Magic - Arcade/Mane-Regular.otf"},
    {"mary jane small caps",              "Magic - Crystal/maryjsc_0.ttf"},
    {"mary jane windlin",                 "Magic - Crystal/maryjwi_0.ttf"},
    {"matrix",                            "MATRIX.TTF"},
    {"matrixboldsmallcaps",               "matrixbsc.ttf"},
    {"matrixbook",                        "Magic - Music/MatriBoo.ttf"},
    {"matrixregularsmallcaps",            "MatrixRegularSmallCaps.otf"},
    {"modmatrix",                         "ModMatrix.ttf"},
    {"mplantin",                          "mplantin.ttf"},
    {"mplantin-allcaps",                  "mplantin-allcaps.ttf"},
    {"mplantin-bold",                     "mplanti1.ttf"},
    {"mplantin-italic",                   "mplantinit.ttf"},
    {"myriadpro-bold",                    "Magic - Playtest/MyriadPro-Bold.ttf"},
    {"myriadpro-bold-italic",             "Magic - Playtest/MyriadPro-Bold-Italic.ttf"},
    {"myriadpro-condit",                  "Magic - Playtest/MyriadPro-CondIt.OTF"},
    {"myriadpro-regular",                 "Magic - Playtest/MyriadPro-Regular.ttf"},
    {"neosanspro-italic",                 "Magic - Fallout Pip-Boy/NeoSansPro-Italic.OTF"},
    {"neosanspro-regular",                "Magic - Fallout Pip-Boy/NeoSansPro-Regular.OTF"},
    {"ocrastd",                           "Magic - Fallout Pip-Boy/OCRAStd.otf"},
    {"optimusprinceps",                   "Magic - Echo/OptimusPrinceps.ttf"},
    {"phyrexian",                         "Magic - Phyrexian/Phyrexian.ttf"},
    {"phyrexian regular",                 "Magic - Phyrexian/Phyrexian.ttf"},
    {"progressengine",                    "Magic - Phyrexian/ProgressEngine.otf"},
    {"relay-medium",                      "relay-medium.ttf"},
    {"requiem ii",                        "Magic - Intense Horizontal/Requiem II-Normal_0.ttf"},
    {"roulettecapsopti",                  "Magic - Thunder Junction Breaking News/RouletteCapsOpti.otf"},
    {"rufa",                              "Magic - Intense Horizontal/RUFA_0.ttf"},
    {"saddlebag allcaps",                 "Magic - Thunder Junction Wanted Poster/Saddlebag AllCaps.ttf"},
    {"schnebel slab pro italic",          "Magic - Thunder Junction Wanted Poster/Schnebel Slab Pro Italic.ttf"},
    {"schnebel slab pro regular",         "Magic - Thunder Junction Wanted Poster/Schnebel Slab Pro Regular.ttf"},
    {"secretary typewriter",              "Magic - Karlov Manor Dossier/SecretaryTypewriter.ttf"},
    {"sf quartzite",                      "Magic - Space - Xerent/SF Quartzite Bold.ttf"},
    {"sf quartzite",                      "Magic - Space - Xerent/SF Quartzite.ttf"},
    {"shangogothic",                      "Magic - Invocation/ShangoGothic.ttf"},
    {"shangogothic-bold",                 "Magic - Invocation/ShangoGothic-Bold.ttf"},
    {"space mono",                        "Magic - ERR Pixel/SpaceMono-Bold.ttf"},
    {"space mono",                        "Magic - ERR Pixel/SpaceMono-BoldItalic.ttf"},
    {"space mono",                        "Magic - ERR Pixel/SpaceMono-Italic.ttf"},
    {"space mono",                        "Magic - ERR Pixel/SpaceMono-Regular.ttf"},
    {"svthin",                            "Magic - Stardew Valley/SVThin.ttf"},
    {"the#v$nt",                          "Magic - Gatewatch Baseball/theEVENT.ttf"},
    {"thesherloks-vintage",               "Magic - Expedition 33/TheSherloks-Vintage.otf"},
    {"trajanpro-regular",                 "Magic - Expedition 33/TrajanPro-Regular.ttf"},
    {"treasure map deadhand",             "Magic - Scroll/Treamd.ttf"},
    {"usenet",                            "Magic - Crystal/usenet_0.ttf"},
    {"vanilla whale",                     "vanilla whale.ttf"},
    {"venus rising",                      "Magic - Space - Xerent/VENUSRIS_0.ttf"},
    {"weapon get 2",                      "Magic - Megaman/Weapon-Get-2_5.ttf"},
  };
  return fonts;
}

// ----------------------------------------------------------------------------- : Fonts of stylesheets

/// Find everything in a stylesheet that could be the name of a font, in lower case
/** Names are values ("name: MPlantin"), or strings in a script ("name: { if ... then "MPlantin" }") */
static void find_possible_fonts(const String& package_name, set<String>& names) {
  PackagedP package = package_manager.openAny(package_name, true);
  wxStringOutputStream contents;
  package->openIn(_("style"))->Read(contents);
  auto add = [&](const String& name) { names.insert(name.Strip(String::both).Lower()); };
  for (const String& line : wxSplit(contents.GetString(), _('\n'), _('\0'))) {
    if (line.Contains(_(":"))) add(line.AfterFirst(_(':')));
    wxArrayString parts = wxSplit(line, _('"'), _('\0')); // every second part is a string
    for (size_t i = 1 ; i + 1 < parts.size() ; i += 2) add(parts[i]);
  }
}

bool download_stylesheet_fonts(const vector<String>& packages, const DownloadProgressCallback& progress) {
  // What fonts are used?
  set<String> names;
  FOR_EACH_CONST(package, packages) {
    if (package.EndsWith(_(".mse-style"))) find_possible_fonts(package, names);
  }
  // Which of those do we have already?
  String directory = FontRef::userFontDirectory() + _("/Magic");
  vector<String> existing;
  if (wxDirExists(FontRef::userFontDirectory())) FontRef::TallyResourceFonts(FontRef::userFontDirectory() + _("/"), existing, true);
  set<String> have;
  FOR_EACH(file, existing) have.insert(wxFileName(file).GetFullName().Lower());
  vector<String> needed;
  for (auto const& font : known_fonts()) {
    String file = String::FromUTF8(font.file);
    if (!names.count(String::FromUTF8(font.name)) || have.count(file.AfterLast(_('/')).Lower())) continue;
    if (wxFontEnumerator::IsValidFacename(String::FromUTF8(font.name))) continue;
    have.insert(file.AfterLast(_('/')).Lower()); // a font can have multiple names
    needed.push_back((file.Contains(_("/")) ? _("Magic - Fonts/template specific fonts/") : _("Magic - Fonts/")) + file);
  }
  if (needed.empty()) return true;
  // Get the others
  if (!GitHubPack(MAGIC_REPOSITORY).downloadFiles(needed, directory, progress)) return false;
  FontRef::PreloadFontsFrom(directory);
  return true;
}

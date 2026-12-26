//+----------------------------------------------------------------------------+
//| Description:  Magic Set Editor - Program to make card games                |
//| Copyright:    (C) Twan van Laarhoven and the other MSE developers          |
//| License:      GNU General Public License 2 or later (see file COPYING)     |
//+----------------------------------------------------------------------------+

// ----------------------------------------------------------------------------- : Includes

#include <util/prec.hpp>
#include <gui/game_chooser_window.hpp>
#include <gui/welcome_window.hpp> // for HoverButtonExt
#include <gui/packages_window.hpp>
#include <gui/downloadable_installers.hpp>
#include <gui/util.hpp>
#include <data/font.hpp>
#include <data/game.hpp>
#include <data/github_pack.hpp>
#include <data/installer.hpp>
#include <data/settings.hpp>
#include <data/stylesheet.hpp>
#include <data/stylesheet_fonts.hpp>
#include <util/spell_checker.hpp>
#include <util/window_id.hpp>
#include <util/io/package_manager.hpp>
#include <wx/filename.h>
#include <wx/webrequest.h>
#include <wx/weakref.h>

// ----------------------------------------------------------------------------- : The games

/// A game that can be downloaded from the game chooser
struct StarterGame {
  const char*         name;       ///< Name to show, in UTF-8
  const char*         contents;   ///< What frames do you get?
  int                 size_mb;    ///< Approximate download size, including the fonts
  int                 disk_mb;    ///< Approximate size after installing
  const char*         preview;    ///< Image to show, a full url or a file in the first style
  const char*         game;       ///< Package of the game
  vector<const char*> styles;     ///< Styles to install, the first one becomes the default
  const char*         repository; ///< GitHub repository with the packages, or null to use the list of installers
  const char*         font_repository;
  const char*         font_directory; ///< Directory with the fonts used on the cards, or null
};

static const char* const OTHER_GAMES = "MagicSetEditorPacks/Full-Non-Magic-Pack";

static const vector<StarterGame>& starter_games() {
  static const vector<StarterGame> games = {
    {"Magic: the Gathering", "Modern, 8th edition and old frames", 94, 114, "https://github.com/MagicSetEditorPacks/Installer-Pack/raw/refs/heads/main/magic-m15-altered.mse-style.icon.png", "magic.mse-game",
      {"magic-m15-altered.mse-style", "magic-m15-mainframe-planeswalker.mse-style", "magic-m15-mainframe-tokens.mse-style",
       "magic-m15-saga.mse-style", "magic-m15-full-art-basic-land-symbol.mse-style", "magic-m15-textless.mse-style",
       "magic-new.mse-style", "magic-old.mse-style"},
      nullptr, "MagicSetEditorPacks/Font-Pack", "Magic - M15"},
    {"Pok\xC3\xA9mon", "Sun & Moon", 124, 124, "card-sample.jpg", "pokemon.mse-game", {"pokemon-r-sunmoon.mse-style"}, OTHER_GAMES, OTHER_GAMES, "Other - Fonts/Pokemon"},
    {"Yu-Gi-Oh!", "Series 10", 56, 56, "card-sample.png", "yugioh.mse-game", {"yugioh-series10.mse-style"}, OTHER_GAMES, OTHER_GAMES, "Other - Fonts/Yugioh - Series 10"},
    {"Digimon", "New and old frames", 4, 4, "card-sample.png", "digimon.mse-game", {"digimon-new.mse-style", "digimon-old.mse-style"}, OTHER_GAMES, OTHER_GAMES, "Other - Fonts/Digimon"},
    {"Cardfight!! Vanguard", "Grade 1-4 and Legion", 4, 4, "icon.png", "cardfight.mse-game", {"cardfight-style-new.mse-style", "cardfight-legion.mse-style"}, OTHER_GAMES, nullptr, nullptr},
    {"Force of Will", "Normal and full art", 4, 4, "ruler_icon.png", "forceofwill.mse-game", {"forceofwill-normal.mse-style", "forceofwill-fullart.mse-style"}, OTHER_GAMES, nullptr, nullptr},
    {"World of Warcraft TCG", "Standard frames", 2, 2, "card-sample.png", "wow.mse-game", {"wow-standard.mse-style"}, OTHER_GAMES, OTHER_GAMES, "Other - Fonts/World of Warcraft"},
    {"Legend of the Five Rings", "New and old frames", 9, 9, "icon.png", "l5r.mse-game", {"l5r-new.mse-style", "l5r-standard.mse-style"}, OTHER_GAMES, OTHER_GAMES, "Other - Fonts/L5R"},
    {"Star Wars TCG", "Vertical and horizontal", 1, 1, "card-sample.png", "swtcg.mse-game", {"swtcg-vertical.mse-style", "swtcg-horizontal.mse-style"}, OTHER_GAMES, nullptr, nullptr}, // its title font has broken metrics, text would be invisible on Linux
    {"VS System", "New frames", 2, 2, "card-sample.png", "vs.mse-game", {"vs-new.mse-style"}, OTHER_GAMES, OTHER_GAMES, "Other - Fonts/VS - All"},
    {"Munchkin", "Normal frames", 1, 1, "card-sample.png", "munchkin.mse-game", {"munchkin-normal.mse-style"}, OTHER_GAMES, OTHER_GAMES, "Other - Fonts/Munchkin"},
    {"Wingspan", "Bird cards", 14, 14, "sample.png", "wingspan.mse-game", {"wingspan-bird.mse-style"}, OTHER_GAMES, OTHER_GAMES, "Other - Fonts/Wingspan"},
  };
  return games;
}

String starter_game_name(const String& game_package) {
  for (auto const& game : starter_games()) {
    if (game_package == game.game) return String::FromUTF8(game.name);
  }
  return String();
}

// ----------------------------------------------------------------------------- : Previews

const int PREVIEW_WIDTH = 60, PREVIEW_HEIGHT = 84;

/// Downloads a small image of a card for each game.
/** This object is never destroyed, so it doesn't matter if the window is closed before the downloads are done */
class PreviewLoader : public wxEvtHandler {
public:
  static PreviewLoader& get() {
    static PreviewLoader* loader = new PreviewLoader;
    return *loader;
  }

  /// Start downloading the images we don't have yet, and show them in the given window
  void load(GameChooserWindow* window) {
    this->window = window;
    auto const& games = starter_games();
    for (size_t i = 0 ; i < games.size() ; ++i) {
      if (images.count((int)i) || !busy.insert((int)i).second) continue;
      String url = games[i].preview;
      if (!starts_with(url, _("https:"))) {
        url = _("https://raw.githubusercontent.com/") + String(games[i].repository) + _("/HEAD/data/") + games[i].styles.front() + _("/") + url;
      }
      wxWebRequest request = wxWebSession::GetDefault().CreateRequest(this, url, (int)i);
      if (request.IsOk()) request.Start(); else busy.erase((int)i);
    }
  }

  /// The image for a game, or an empty card if we don't have it (yet)
  wxImage image(int game) const {
    auto it = images.find(game);
    if (it != images.end()) return it->second;
    wxImage card(PREVIEW_WIDTH, PREVIEW_HEIGHT);
    card.InitAlpha();
    for (int y = 0 ; y < PREVIEW_HEIGHT ; ++y) {
      for (int x = 0 ; x < PREVIEW_WIDTH ; ++x) {
        bool border = x == 0 || y == 0 || x == PREVIEW_WIDTH - 1 || y == PREVIEW_HEIGHT - 1;
        card.SetRGB(x, y, 128, 128, 128);
        card.SetAlpha(x, y, border ? 130 : 30);
      }
    }
    return card;
  }

private:
  map<int, wxImage>            images;
  set<int>                     busy;
  wxWeakRef<GameChooserWindow> window;

  PreviewLoader() {
    Bind(wxEVT_WEBREQUEST_STATE, &PreviewLoader::onState, this);
  }

  void onState(wxWebRequestEvent& ev) {
    auto state = ev.GetState();
    if (state == wxWebRequest::State_Active || state == wxWebRequest::State_Idle) return;
    int game = ev.GetId();
    if (state == wxWebRequest::State_Unauthorized) {
      wxWebRequest request = ev.GetRequest();
      request.Cancel();
      return;
    }
    busy.erase(game);
    if (state != wxWebRequest::State_Completed || ev.GetResponse().GetStatus() != 200) return; // it is only a preview
    wxLogNull no_log;
    wxImage image;
    if (!ev.GetResponse().GetStream() || !image.LoadFile(*ev.GetResponse().GetStream())) return;
    double scale = min((double)PREVIEW_WIDTH / image.GetWidth(), (double)PREVIEW_HEIGHT / image.GetHeight());
    wxSize size(max(1, (int)(image.GetWidth() * scale)), max(1, (int)(image.GetHeight() * scale)));
    image.Rescale(size.x, size.y, wxIMAGE_QUALITY_HIGH);
    if (!image.HasAlpha()) image.InitAlpha();
    image.Resize(wxSize(PREVIEW_WIDTH, PREVIEW_HEIGHT), wxPoint((PREVIEW_WIDTH - size.x) / 2, (PREVIEW_HEIGHT - size.y) / 2));
    images[game] = image;
    if (window) window->showPreview(game, image);
  }
};

// ----------------------------------------------------------------------------- : Installing

bool any_games_installed() {
  vector<PackagedP> games;
  package_manager.findMatching(_("*.mse-game"), games);
  return !games.empty();
}

String download_details(long long received, long long total) {
  if (received <= 0) return _LABEL_("connecting updates");
  String received_size = wxFileName::GetHumanReadableSize(wxULongLong((wxULongLong_t)received));
  if (total <= 0) return _LABEL_1_("downloaded updates unknown", received_size);
  return _LABEL_3_("downloaded updates", received_size,
                   wxFileName::GetHumanReadableSize(wxULongLong((wxULongLong_t)total)),
                   String() << (int)min<long long>(100, received * 100 / total));
}

/// Install packages from the list of installers, together with their dependencies
static bool install_from_list(PackagesProgressDialog& progress, const vector<String>& names) {
  progress.setOverall(0, _LABEL_("downloading package list"));
  downloadable_installers.retry(); // if it failed before, perhaps there is an internet connection now
  while (!downloadable_installers.download()) {
    if (!progress.setDetail(0, 0, _LABEL_("connecting updates"))) return false;
    wxMilliSleep(30);
  }
  if (downloadable_installers.failed()) throw Error(_ERROR_("can't download package list"));
  // Select the packages
  InstallablePackages packages;
  package_manager.findAllInstalledPackages(packages);
  FOR_EACH(installer, downloadable_installers.installers) merge(packages, installer);
  FOR_EACH(p, packages) p->determineStatus();
  PackageAction where = is_install_local(settings.install_type) ? PACKAGE_ACT_LOCAL : PACKAGE_ACT_GLOBAL;
  FOR_EACH_CONST(name, names) {
    auto it = find_if(packages.begin(), packages.end(), [&](const InstallablePackageP& p) { return p->description->name == name; });
    if (it == packages.end()) throw Error(_ERROR_1_("package not found", name));
    if ((*it)->has(PACKAGE_INSTALLED) || (*it)->has(PACKAGE_ACT_INSTALL)) continue;
    if (!set_package_action(packages, *it, PACKAGE_ACT_INSTALL | where)) throw Error(_ERROR_1_("package not found", name));
  }
  InstallablePackages todo;
  FOR_EACH(p, packages) {
    if (p->description->name != mse_package && p->has(PACKAGE_ACT_INSTALL)) todo.push_back(p);
  }
  // Download everything before installing anything, so cancelling leaves nothing behind
  int count = (int)todo.size(), step = 0;
  progress.setSteps(2 * count);
  FOR_EACH(p, todo) {
    if (!progress.setOverall(step, _LABEL_2_("downloading updates", String() << (step + 1), String() << count), p->description->short_name)) return false;
    ++step;
    bool ok = p->ensureIsDownloaded([&](long long received, long long total) {
      return progress.setDetail(received, total, download_details(received, total));
    });
    if (!ok || progress.wasCancelled()) return false;
  }
  progress.setCancelEnabled(false);
  FOR_EACH(p, todo) {
    progress.setOverall(step, _LABEL_2_("installing updates", String() << (step - count + 1), String() << count), p->description->short_name);
    ++step;
    if (!package_manager.install(*p)) throw Error(_ERROR_1_("can't install package", p->description->name));
  }
  progress.setCancelEnabled(true);
  FOR_EACH(p, todo) {
    if (p->installer) p->installer->unload(); // no need to keep the temporary files
  }
  return true;
}

void download_missing_fonts(PackagesProgressDialog& progress, int step, const vector<String>& packages, Window* parent) {
  try {
    progress.setOverall(step, _LABEL_("downloading fonts"));
    progress.setCancelEnabled(true);
    download_stylesheet_fonts(packages, [&](long long received, long long total) {
      return progress.setDetail(received, total, download_details(received, total));
    });
  } catch (const Error& e) {
    progress.finish(); // otherwise it is on top of the message
    wxMessageBox(_ERROR_1_("can't download fonts", e.what()), progress.GetTitle(), wxOK | wxICON_WARNING, parent);
  }
}

bool install_packages(Window* parent, const vector<String>& names) {
  PackagesProgressDialog progress(parent, 0, 2);
  bool ok = install_from_list(progress, names);
  if (ok) download_missing_fonts(progress, 2, names, parent);
  progress.finish();
  return ok;
}

bool GameChooserWindow::install(const StarterGame& game) {
  String name = String::FromUTF8(game.name);
  PackagesProgressDialog progress(this, 0, 2);
  DownloadProgressCallback on_progress = [&](long long received, long long total) {
    return progress.setDetail(received, total, download_details(received, total));
  };
  // The game
  vector<String> packages;
  packages.push_back(game.game);
  for (auto style : game.styles) packages.push_back(style);
  if (game.repository) {
    GitHubPack pack(game.repository);
    progress.setOverall(0, _LABEL_("downloading package list"));
    if (!pack.loadFileList(on_progress)) return false;
    progress.setOverall(1, _LABEL_1_("downloading game", name));
    if (!pack.installPackages(packages, on_progress)) return false;
  } else {
    if (!install_from_list(progress, packages)) return false;
  }
  // Select it in the new set window
  GameP installed_game = package_manager.open<Game>(game.game);
  settings.default_game = installed_game->name();
  settings.gameSettingsFor(*installed_game).default_stylesheet = package_manager.open<StyleSheet>(game.styles.front())->name();
  // A dictionary to check the spelling of the text on cards
  String dictionary_dir = package_manager.getDictionaryDir(true);
  if (!wxFileExists(dictionary_dir + _("en_us.dic"))) {
    try {
      progress.setOverall(1, _LABEL_("downloading dictionary"));
      GitHubPack(OTHER_GAMES).downloadFiles({_("data/dictionaries/en_us.aff"), _("data/dictionaries/en_us.dic")}, dictionary_dir, on_progress);
      SpellChecker::destroyAll(); // it remembers what dictionaries were not found
    } catch (const Error& e) {
      queue_message(MESSAGE_WARNING, e.what()); // only the spelling checker needs it
    }
  }
  // The fonts. The game also works without them, so an error here is not fatal
  if (game.font_repository && with_fonts->GetValue()) {
    try {
      progress.setSteps(2);
      progress.setOverall(1, _LABEL_("downloading fonts"));
      GitHubPack pack(game.font_repository);
      if (pack.loadFileList(on_progress)) {
        String dir = FontRef::userFontDirectory() + _("/") + String(game.font_directory).AfterLast(_('/'));
        if (pack.downloadFonts(game.font_directory, dir, on_progress)) {
          FontRef::PreloadFontsFrom(dir);
        }
      }
      // The card frames can use others as well
      download_stylesheet_fonts(packages, on_progress);
    } catch (const Error& e) {
      progress.finish();
      wxMessageBox(_ERROR_1_("can't download fonts", e.what()), _TITLE_("choose game"), wxOK | wxICON_WARNING, this);
    }
  }
  progress.finish();
  return true;
}

// ----------------------------------------------------------------------------- : GameChooserWindow

const int ID_FIRST_GAME = 11001; // one for each game

GameChooserWindow::GameChooserWindow(Window* parent)
  : wxDialog(parent, wxID_ANY, _TITLE_("choose game"), wxDefaultPosition, wxDefaultSize, wxDEFAULT_DIALOG_STYLE)
{
  wxBusyCursor wait;
  wxStaticText* title = new wxStaticText(this, wxID_ANY, _LABEL_("choose game"));
  title->SetFont(title->GetFont().Scaled(1.5f).Bold());
  wxStaticText* explanation = new wxStaticText(this, wxID_ANY, _LABEL_("choose game explanation"));
  with_fonts = new wxCheckBox(this, wxID_ANY, _BUTTON_("download fonts"));
  with_fonts->SetValue(true);

  wxGridSizer* grid = new wxGridSizer(3, 6, 6);
  int id = 0;
  for (auto const& game : starter_games()) {
    String details = String::FromUTF8(game.contents) + _("\n") + _LABEL_2_("game size", String() << game.size_mb, String() << game.disk_mb);
    HoverButtonExt* button = new HoverButtonExt(this, ID_FIRST_GAME + id, PreviewLoader::get().image(id), String::FromUTF8(game.name), details);
    buttons.push_back(button);
    grid->Add(button, 0, wxEXPAND);
    ++id;
  }

  wxSizer* s = new wxBoxSizer(wxVERTICAL);
    s->Add(title,       0, wxLEFT | wxRIGHT | wxTOP, 12);
    s->Add(explanation, 0, wxLEFT | wxRIGHT | wxTOP, 12);
    s->Add(grid,        0, wxALL, 12);
    s->Add(with_fonts,  0, wxLEFT | wxRIGHT, 12);
    wxSizer* s2 = new wxBoxSizer(wxHORIZONTAL);
      if (!dynamic_cast<PackagesWindow*>(parent)) { // otherwise we came from there
        s2->Add(new wxButton(this, ID_FILE_CHECK_UPDATES, _BUTTON_("choose frames")), 0, wxALIGN_CENTER_VERTICAL);
      }
      s2->AddStretchSpacer();
      s2->Add(new wxButton(this, wxID_CANCEL), 0, wxALIGN_CENTER_VERTICAL);
    s->Add(s2, 0, wxEXPAND | wxALL, 12);
  SetSizerAndFit(s);
  CentreOnParent();
  PreviewLoader::get().load(this);
}

void GameChooserWindow::showPreview(int game, const wxImage& image) {
  buttons.at(game)->setIcon(image);
}

void GameChooserWindow::onGame(wxCommandEvent& ev) {
  const StarterGame& game = starter_games().at(ev.GetId() - ID_FIRST_GAME);
  try {
    if (install(game)) EndModal(wxID_OK);
  } catch (const Error& e) {
    wxMessageBox(_ERROR_2_("can't install game", String::FromUTF8(game.name), e.what()), _TITLE_("choose game"), wxOK | wxICON_ERROR, this);
  }
}

void GameChooserWindow::onMore(wxCommandEvent&) {
  {
    PackagesWindow wnd(this);
    wnd.ShowModal();
  }
  if (any_games_installed()) EndModal(wxID_OK);
}

BEGIN_EVENT_TABLE(GameChooserWindow, wxDialog)
  EVT_BUTTON(ID_FILE_CHECK_UPDATES, GameChooserWindow::onMore)
  EVT_COMMAND_RANGE(ID_FIRST_GAME, ID_FIRST_GAME + 99, wxEVT_COMMAND_BUTTON_CLICKED, GameChooserWindow::onGame)
END_EVENT_TABLE()

bool choose_and_install_game(Window* parent) {
  GameChooserWindow wnd(parent);
  return wnd.ShowModal() == wxID_OK;
}

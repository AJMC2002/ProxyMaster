//+----------------------------------------------------------------------------+
//| Description:  Magic Set Editor - Program to make card games                |
//| Copyright:    (C) Twan van Laarhoven and the other MSE developers          |
//| License:      GNU General Public License 2 or later (see file COPYING)     |
//+----------------------------------------------------------------------------+

// ----------------------------------------------------------------------------- : Includes

#include <util/prec.hpp>
#include <gui/downloads_window.hpp>
#include <gui/downloadable_installers.hpp>
#include <gui/package_info_panel.hpp>
#include <gui/package_install.hpp>
#include <gui/packages_window.hpp>
#include <gui/web_image.hpp>
#include <gui/control/filter_ctrl.hpp>
#include <gui/set/window.hpp>
#include <data/card.hpp>
#include <data/font.hpp>
#include <data/game.hpp>
#include <data/github_pack.hpp>
#include <data/set.hpp>
#include <data/settings.hpp>
#include <data/stylesheet.hpp>
#include <data/stylesheet_fonts.hpp>
#include <data/uninstall.hpp>
#include <util/spell_checker.hpp>
#include <util/window_id.hpp>
#include <util/io/package_manager.hpp>
#include <wx/filename.h>
#include <wx/utils.h>

// ----------------------------------------------------------------------------- : DownloadsWindow

const wxSize PREVIEW_SIZE(260, 260);

DownloadsWindow::DownloadsWindow(Window* parent, bool choosing)
  : wxDialog(parent, wxID_ANY, choosing ? _TITLE_("choose game") : _TITLE_("packages window"), wxDefaultPosition, wxDefaultSize,
      wxDEFAULT_DIALOG_STYLE | wxCLIP_CHILDREN | wxRESIZE_BORDER)
  , choosing(choosing) {
  wxBusyCursor wait;
  downloadable_installers.retry();
  waiting_for_list = !downloadable_installers.download();
  waiting_for_sizes = !waiting_for_list;
  loadGames();

  // ui elements
  wxStaticText* explanation = new wxStaticText(this, wxID_ANY, choosing ? _LABEL_("choose game explanation") : _LABEL_("packages explanation"));
  filter = new FilterCtrl(this, ID_PACKAGE_FILTER, _LABEL_("search packages"), _(""));
  list = new DownloadList(this, games, ID_PACKAGE_LIST);
  info = new PackageInfoPanel(this, wxVERTICAL);
  status = new wxStaticText(this, wxID_ANY, _(""), wxDefaultPosition, wxDefaultSize, wxST_ELLIPSIZE_END | wxST_NO_AUTORESIZE);
  status_button = new wxButton(this, ID_PACKAGE_LIST_BUTTON, _BUTTON_("update everything"));
  download_button = new wxButton(this, ID_INSTALL, _BUTTON_("download package"));
  update_button = new wxButton(this, ID_UPGRADE, _BUTTON_("download package again"));
  uninstall_button = new wxButton(this, ID_REMOVE, _BUTTON_("uninstall package"));
  folder_button = new wxButton(this, ID_OPEN_PACKAGE_FOLDER, _BUTTON_("open package folder"));
  close_button = new wxButton(this, wxID_CANCEL, _BUTTON_("close"));

  // init sizer
  wxBoxSizer* v = new wxBoxSizer(wxVERTICAL);
  v->Add(explanation, 0, wxLEFT | wxRIGHT | wxTOP, 10);
  v->Add(filter, 0, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, 10);
  wxBoxSizer* h = new wxBoxSizer(wxHORIZONTAL);
  h->Add(list, 1, wxEXPAND | wxRIGHT, 8);
  wxBoxSizer* v2 = new wxBoxSizer(wxVERTICAL);
  v2->Add(info, 1, wxEXPAND | wxBOTTOM, 8);
  v2->Add(download_button, 0, wxEXPAND);
  v2->Add(update_button, 0, wxEXPAND | wxTOP, 4);
  v2->Add(uninstall_button, 0, wxEXPAND | wxTOP, 4);
  v2->Add(folder_button, 0, wxEXPAND | wxTOP, 4);
  h->Add(v2, 0, wxEXPAND);
  v->Add(h, 1, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, 10);
  wxBoxSizer* h2 = new wxBoxSizer(wxHORIZONTAL);
  h2->Add(status, 1, wxALIGN_CENTER_VERTICAL | wxRIGHT, 8);
  h2->Add(status_button, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT | wxRESERVE_SPACE_EVEN_IF_HIDDEN, 8);
  h2->Add(close_button, 0, wxALIGN_CENTER_VERTICAL);
  v->Add(h2, 0, wxEXPAND | wxALL, 10);
  v->SetMinSize(860, 720);
  SetSizerAndFit(v);
  SetMinSize(wxSize(680, 560));
  CentreOnParent();

  updateStatus();
  updateSelection();
  list->SetFocus();
  timer.SetOwner(this);
  timer.Start(100);
}

DownloadsWindow::~DownloadsWindow() {
  timer.Stop();
  thumbnail_thread.abort(this);
}

void DownloadsWindow::loadGames() {
  packages.clear();
  package_manager.findAllInstalledPackages(packages);
  if (!waiting_for_list) {
    FOR_EACH(installer, downloadable_installers.installers) merge(packages, installer);
  }
  FOR_EACH(p, packages) p->determineStatus();
  games = find_downloads(packages);
}

void DownloadsWindow::showUpdates() {
  show_updates_later = waiting_for_list;
  if (waiting_for_list) return;
  FOR_EACH_CONST(game, games) {
    if (!game.has_update) continue;
    FOR_EACH_CONST(group, game.groups) {
      FOR_EACH_CONST(frame, group.frames) {
        if (frame.hasUpdate()) return list->show(frame.name);
      }
    }
    return list->show(game.package);
  }
}

// ----------------------------------------------------------------------------- : DownloadsWindow : the selected item

vector<const DownloadFrame*> DownloadsWindow::selectedFrames() const {
  vector<const DownloadFrame*> frames;
  if (const DownloadFrame* frame = list->selectedFrame()) {
    frames.push_back(frame);
  } else if (const DownloadGroup* group = list->selectedGroup()) {
    FOR_EACH_CONST(f, group->frames) frames.push_back(&f);
  } else if (const DownloadGame* game = list->selectedGame()) {
    FOR_EACH_CONST(g, game->groups) {
      FOR_EACH_CONST(f, g.frames) {
        if (g.starters || f.installed()) frames.push_back(&f);
      }
    }
  }
  return frames;
}

vector<String> DownloadsWindow::toDownload() const {
  vector<String> names;
  const DownloadGame* game = list->selectedGame();
  if (!game || !(game->installed || game->downloadable)) return names;
  if (!game->installed) names.push_back(game->package); // card frames are useless without it
  if (game->catalog && !list->selectedGroup()) {
    // the names of the starter frames may not be in the list yet
    FOR_EACH_CONST(frame, game->catalog->starters) {
      auto it = find_if(packages.begin(), packages.end(), [&](const InstallablePackageP& p) { return p->description->name == frame.package; });
      if (it == packages.end() || !(*it)->installed) names.push_back(frame.package);
    }
    return names;
  }
  bool any = !list->selectedGroup() && !names.empty();
  FOR_EACH(frame, selectedFrames()) {
    if (frame->installed()) continue;
    names.push_back(frame->name);
    any = true;
  }
  if (!any) names.clear();
  return names;
}

vector<String> DownloadsWindow::toUpdate() const {
  vector<String> names;
  const DownloadGame* game = list->selectedGame();
  if (game && !list->selectedGroup()) {
    // also the parts that are not visible
    FOR_EACH_CONST(p, packages) {
      if (p->has(PACKAGE_UPDATES) && game_package_for(p->description->name) == game->package) names.push_back(p->description->name);
    }
  } else {
    FOR_EACH(frame, selectedFrames()) {
      if (frame->hasUpdate()) names.push_back(frame->name);
    }
  }
  return names;
}

vector<String> DownloadsWindow::toDownloadAgain() const {
  vector<String> names;
  const DownloadGame* game = list->selectedGame();
  if (!game) return names;
  if (!game->repository()) {
    FOR_EACH_CONST(name, toUninstall()) {
      InstallablePackageP package = find_package(packages, name);
      if (package && package->can(PACKAGE_ACT_INSTALL)) names.push_back(name);
    }
    return names;
  }
  if (game->installed && !list->selectedGroup()) names.push_back(game->package);
  FOR_EACH(frame, selectedFrames()) {
    bool known = any_of(game->catalog->more.begin(), game->catalog->more.end(), [&](const CatalogFrame& f) { return frame->name == f.package; });
    if (frame->installed() && (known || game->catalog->isStarter(frame->name))) names.push_back(frame->name);
  }
  return names;
}

set<String> DownloadsWindow::toUninstall() const {
  set<String> names;
  const DownloadGame* game = list->selectedGame();
  if (game && !list->selectedGroup()) {
    FOR_EACH_CONST(p, packages) {
      if (p->installed && game_package_for(p->description->name) == game->package) names.insert(p->description->name);
    }
  } else {
    FOR_EACH(frame, selectedFrames()) {
      if (frame->installed()) names.insert(frame->name);
    }
  }
  return names;
}

// ----------------------------------------------------------------------------- : DownloadsWindow : images

Image DownloadsWindow::getPreview(const String& url, const String& version) {
  preview_url = url;
  auto it = previews.find(url);
  if (it != previews.end()) return it->second;
  previews[url] = Image();
  if (!url.empty()) {
    loading_previews.insert(url);
    thumbnail_thread.request(make_intrusive<WebImageRequest>(this, web_session, url, version, PREVIEW_SIZE, [this, url](const Image& image) {
      previews[url] = image;
      loading_previews.erase(url);
    }, true));
  }
  return previews[url]; // the image may already have been stored
}

Image DownloadsWindow::getPreview(const DownloadFrame& frame) {
  if (!frame.installed()) return getPreview(frame.preview, frame.version);
  auto it = previews.find(frame.name);
  if (it != previews.end()) return it->second;
  const Image& icon = frame.package->description->icon;
  if (!icon.Ok()) return getPreview(frame.preview, frame.version);
  return previews[frame.name] = shrink_to_fit(icon, PREVIEW_SIZE);
}

Image DownloadsWindow::getPreview() {
  if (const DownloadFrame* frame = list->selectedFrame()) return getPreview(*frame);
  const DownloadGame* game = list->selectedGame();
  const DownloadGroup* group = list->selectedGroup();
  if (!game) return Image();
  if (!group) {
    if (game->catalog) return getPreview(game->catalog->previewUrl(), String());
    if (game->groups.empty()) return Image();
    group = &game->groups.front();
  }
  return group->frames.empty() ? Image() : getPreview(group->frames.front());
}

// ----------------------------------------------------------------------------- : DownloadsWindow : updating

void DownloadsWindow::updateSelection() {
  const DownloadGame* game = list->selectedGame();
  const DownloadGroup* group = list->selectedGroup();
  const DownloadFrame* frame = list->selectedFrame();
  vector<String> download = toDownload(), update = toUpdate(), again = toDownloadAgain();
  String title;
  vector<String> lines;
  if (!game) {
    title = _LABEL_("no packages found");
  } else if (frame) {
    title = frame->label;
    if (!frame->details.empty()) lines.push_back(frame->details);
    lines.push_back(_LABEL_1_("card frame for", game->label));
    if (!group->label.empty()) lines.push_back(_LABEL_1_("part of group", group->label));
    lines.push_back(frame->hasUpdate() ? _LABEL_("package updates") : frame->installed() ? _LABEL_("package installed")
                                                                                         : _LABEL_("package not installed"));
    if (!frame->installed() && frame->size > 0) lines.push_back(_LABEL_1_("package download size", human_size(frame->size)));
    lines.push_back(_LABEL_1_("package folder", frame->name));
  } else if (group) {
    title = group->label;
    lines.push_back(group->description);
    int installed = (int)count_if(group->frames.begin(), group->frames.end(), [](const DownloadFrame& f) { return f.installed(); });
    lines.push_back(_LABEL_2_("frames installed", String() << installed, String() << (int)group->frames.size()));
    if (!download.empty() && group->size > 0) lines.push_back(_LABEL_1_("package download size", human_size(group->size)));
  } else {
    title = game->label;
    if (game->installed) {
      lines.push_back(game->has_update ? _LABEL_("package updates") : _LABEL_("package installed"));
      int installed = 0;
      FOR_EACH_CONST(g, game->groups) {
        installed += (int)count_if(g.frames.begin(), g.frames.end(), [](const DownloadFrame& f) { return f.installed(); });
      }
      lines.push_back(_LABEL_1_("installed frames", String() << installed));
    } else {
      if (game->catalog) lines.push_back(_LABEL_1_("game contents", String::FromUTF8(game->catalog->contents)));
      if (game->size > 0) lines.push_back(_LABEL_1_("package download size", human_size(game->size)));
    }
    if (game->groups.size() > 1) lines.push_back(_LABEL_("game has more frames"));
  }
  preview_url.clear();
  Image preview = getPreview();
  info->setInfo(preview, title, lines, loading_previews.count(preview_url) > 0);
  // what can be done with it?
  set<String> installed = toUninstall();
  download_button->Enable(!download.empty());
  update_button->SetLabel(update.empty() ? _BUTTON_("download package again") : _BUTTON_("upgrade package"));
  update_button->Enable(!update.empty() || !again.empty());
  uninstall_button->Enable(any_of(installed.begin(), installed.end(), [&](const String& name) {
    InstallablePackageP package = find_package(packages, name);
    return package && package->can(PACKAGE_ACT_REMOVE | PACKAGE_ACT_LOCAL);
  }));
  folder_button->Enable(!installed.empty());
}

void DownloadsWindow::updateStatus() {
  int updates = (int)count_if(packages.begin(), packages.end(), [](const InstallablePackageP& p) { return p->has(PACKAGE_UPDATES); });
  bool failed = !waiting_for_list && downloadable_installers.failed();
  status->SetLabel(waiting_for_list ? _LABEL_("awaiting package list")
      : failed                      ? _LABEL_("no package list")
      : updates == 0                ? String()
      : updates == 1                ? _LABEL_("one package update")
                                    : _LABEL_1_("package updates available", String() << updates));
  status_button->SetLabel(failed ? _BUTTON_("try again") : _BUTTON_("update everything"));
  status_button->Show(failed || updates > 0);
  if (choosing) close_button->SetLabel(any_games_installed() ? _BUTTON_("continue") : _BUTTON_("close"));
  Layout();
}

void DownloadsWindow::onTimer(wxTimerEvent&) {
  if (busy) return;
  if (thumbnail_thread.done(this)) updateSelection();
  bool changed = false;
  if (waiting_for_list && downloadable_installers.download()) {
    waiting_for_list = false;
    waiting_for_sizes = true;
    changed = true;
  } else if (!waiting_for_list && waiting_for_sizes && downloadable_installers.download_sizes()) {
    waiting_for_sizes = false;
    changed = true;
  }
  if (!changed) return;
  loadGames();
  list->rebuild();
  if (show_updates_later) showUpdates();
  updateStatus();
  updateSelection();
}

void DownloadsWindow::onSelect(wxCommandEvent&) {
  updateSelection();
}

void DownloadsWindow::onFilter(wxCommandEvent&) {
  list->setFilter(filter->getFilterString());
  updateSelection();
}

// ----------------------------------------------------------------------------- : DownloadsWindow : installing

bool DownloadsWindow::confirmDownloadAgain() {
  return wxMessageBox(_ERROR_("replace packages"), GetTitle(), wxICON_QUESTION | wxYES_NO, this) == wxYES;
}

bool DownloadsWindow::tryInstall(const DownloadGame& game, const vector<String>& names, bool replace) {
  PackagesProgressDialog progress(this, 0, 2);
  DownloadProgressCallback on_progress = [&](long long received, long long total) {
    return progress.setDetail(received, total, download_details(received, total));
  };
  // The packages
  if (game.repository()) {
    GitHubPack pack(game.repository());
    progress.setOverall(0, _LABEL_("downloading package list"));
    if (!pack.loadFileList(on_progress)) return false;
    progress.setOverall(1, _LABEL_1_("downloading game", game.label));
    if (!pack.installPackages(names, on_progress, replace)) return false;
  } else {
    if (!install_from_list(progress, names, replace)) return false;
  }
  bool new_game = !game.installed && find(names.begin(), names.end(), game.package) != names.end();
  if (new_game) {
    // Select it in the new set window
    GameP installed_game = package_manager.open<Game>(game.package);
    settings.default_game = installed_game->name();
    auto style = find_if(names.begin(), names.end(), [](const String& name) { return name.EndsWith(_(".mse-style")); });
    if (style != names.end()) {
      settings.gameSettingsFor(*installed_game).default_stylesheet = package_manager.open<StyleSheet>(*style)->name();
    }
    // A dictionary to check the spelling of the text on cards
    String dictionary_dir = package_manager.getDictionaryDir(true);
    if (!wxFileExists(dictionary_dir + _("en_us.dic"))) {
      try {
        progress.setOverall(1, _LABEL_("downloading dictionary"));
        GitHubPack(OTHER_GAMES_REPOSITORY).downloadFiles({_("data/dictionaries/en_us.aff"), _("data/dictionaries/en_us.dic")}, dictionary_dir, on_progress);
      } catch (const Error& e) {
        queue_message(MESSAGE_WARNING, e.what()); // only the spelling checker needs it
      }
    }
  }
  SpellChecker::destroyAll(); // it remembers what dictionaries were not found, and packages can also contain them
  // The fonts. The cards can also be made without them, so an error here is not fatal
  set<String> font_directories;
  if (game.catalog && game.catalog->font_repository) {
    if (new_game) font_directories.insert(game.catalog->font_directory);
    FOR_EACH_CONST(group, game.groups) {
      FOR_EACH_CONST(frame, group.frames) {
        if (frame.font_directory && find(names.begin(), names.end(), frame.name) != names.end()) font_directories.insert(frame.font_directory);
      }
    }
  }
  try {
    progress.setSteps(2);
    progress.setCancelEnabled(true);
    progress.setOverall(1, _LABEL_("downloading fonts"));
    if (!font_directories.empty()) {
      GitHubPack pack(game.catalog->font_repository);
      bool ok = pack.loadFileList(on_progress);
      FOR_EACH_CONST(directory, font_directories) {
        String target = FontRef::userFontDirectory() + _("/") + directory.AfterLast(_('/'));
        ok = ok && pack.downloadFonts(directory, target, on_progress);
        if (ok) FontRef::PreloadFontsFrom(target);
      }
    }
    if (!progress.wasCancelled()) download_stylesheet_fonts(names, on_progress); // the card frames can use others as well
  } catch (const Error& e) {
    progress.finish(); // otherwise it is on top of the message
    wxMessageBox(_ERROR_1_("can't download fonts", e.what()), GetTitle(), wxOK | wxICON_WARNING, this);
  }
  progress.finish();
  return true;
}

void DownloadsWindow::install(const DownloadGame& game, const vector<String>& names, bool replace) {
  if (busy || names.empty()) return;
  busy = true;
  String label = game.label, package = game.package;
  bool new_game = !game.installed;
  bool changed = true; // also if there is an error, it is not known how far it got
  try {
    changed = tryInstall(game, names, replace);
  } catch (const Error& e) {
    wxMessageBox(_ERROR_2_("can't install game", label, e.what()), GetTitle(), wxOK | wxICON_ERROR, this);
  }
  if (changed) {
    previews.clear();
    loadGames();
    list->rebuild();
    if (new_game) list->show(package); // it has moved to the top
    updateStatus();
    updateSelection();
    package_list_changed();
  }
  busy = false;
}

void DownloadsWindow::onDownload(wxCommandEvent&) {
  if (const DownloadGame* game = list->selectedGame()) install(*game, toDownload(), false);
}

void DownloadsWindow::onUpdate(wxCommandEvent&) {
  const DownloadGame* game = list->selectedGame();
  if (busy || !game) return;
  vector<String> names = toUpdate();
  bool again = names.empty();
  if (again) names = toDownloadAgain();
  if (names.empty()) return;
  if (again) {
    busy = true; // keep the list as it is during the question
    bool ok = confirmDownloadAgain();
    busy = false;
    if (!ok) return;
  }
  install(*game, names, true);
}

void DownloadsWindow::onStatusButton(wxCommandEvent&) {
  if (busy) return;
  if (downloadable_installers.failed()) {
    downloadable_installers.retry();
    waiting_for_list = !downloadable_installers.download();
    updateStatus();
    return;
  }
  vector<String> names;
  FOR_EACH_CONST(p, packages) {
    if (p->has(PACKAGE_UPDATES)) names.push_back(p->description->name);
  }
  auto game = find_if(games.begin(), games.end(), [](const DownloadGame& g) { return !g.repository(); });
  if (game != games.end()) install(*game, names, true);
}

// ----------------------------------------------------------------------------- : DownloadsWindow : uninstalling

/// "A, B, C, ...", not more than fit in a message
static String short_list(const vector<String>& names) {
  const size_t max_names = 8;
  String text;
  for (size_t i = 0; i < names.size() && i < max_names; ++i) {
    text += (i > 0 ? _(", ") : _("")) + names[i];
  }
  return names.size() > max_names ? text + _(", ...") : text;
}

/// The packages that are used by the sets that are open
static set<String> packages_in_use() {
  set<String> names;
  FOR_EACH(window, wxTopLevelWindows) {
    SetWindow* set_window = dynamic_cast<SetWindow*>(window);
    SetP set = set_window ? set_window->getSet() : SetP();
    if (!set) continue;
    if (set->game) names.insert(set->game->relativeFilename());
    if (set->stylesheet) names.insert(set->stylesheet->relativeFilename());
    FOR_EACH(card, set->cards) {
      if (card->stylesheet) names.insert(card->stylesheet->relativeFilename());
    }
  }
  return names;
}

void DownloadsWindow::onUninstall(wxCommandEvent&) {
  const DownloadGame* game = list->selectedGame();
  if (busy || !game) return;
  const DownloadGroup* group = list->selectedGroup();
  const DownloadFrame* frame = list->selectedFrame();
  UninstallPlan plan;
  {
    wxBusyCursor wait;
    plan = plan_uninstall(packages, toUninstall());
  }
  auto names_of = [](const InstallablePackages& packages) {
    vector<String> names;
    FOR_EACH_CONST(p, packages) names.push_back(p->description->short_name);
    return names;
  };
  set<String> in_use = packages_in_use();
  InstallablePackages used, unknown;
  String own_files;
  FOR_EACH_CONST(p, plan.remove) {
    const PackageDescription& desc = *p->description;
    if (in_use.count(desc.name)) used.push_back(p);
    // can it be downloaded again?
    if (desc.name.EndsWith(_(".mse-style")) || desc.name == game->package) {
      bool known = !!p->installer || (game->catalog && desc.name == game->package);
      if (game->repository()) {
        known = known || game->catalog->isStarter(desc.name) || any_of(game->catalog->more.begin(), game->catalog->more.end(), [&](const CatalogFrame& f) { return desc.name == f.package; });
      }
      if (!known) unknown.push_back(p);
    }
    FOR_EACH_CONST(file, find_own_files(desc)) own_files += _("\n    ") + file;
  }
  if (!used.empty()) {
    wxMessageBox(_ERROR_1_("uninstall in use", short_list(names_of(used))), GetTitle(), wxOK | wxICON_INFORMATION, this);
    return;
  }
  if (plan.remove.empty()) {
    wxMessageBox(_ERROR_1_("uninstall still needed", short_list(names_of(plan.still_needed))), GetTitle(), wxOK | wxICON_INFORMATION, this);
    return;
  }
  // Are you sure?
  int frames = (int)count_if(plan.remove.begin(), plan.remove.end(), [](const InstallablePackageP& p) { return p->description->name.EndsWith(_(".mse-style")); });
  String question = frame ? _ERROR_1_("uninstall frame", frame->label)
    : group               ? _ERROR_2_("uninstall frames", group->label, String() << frames)
                          : _ERROR_2_("uninstall game", game->label, String() << frames);
  if (!plan.still_needed.empty()) question += _("\n\n") + _ERROR_1_("uninstall keeps", short_list(names_of(plan.still_needed)));
  if (!unknown.empty()) question += _("\n\n") + _ERROR_1_("uninstall unknown", short_list(names_of(unknown)));
  if (!own_files.empty()) question += _("\n\n") + _ERROR_1_("uninstall own files", own_files);
  wxMessageDialog dialog(this, question, GetTitle(), wxICON_EXCLAMATION | wxYES_NO | wxNO_DEFAULT);
  dialog.SetYesNoLabels(_BUTTON_("uninstall package"), _BUTTON_("keep package"));
  busy = true;
  bool ok = dialog.ShowModal() == wxID_YES;
  busy = false;
  if (ok) uninstall(plan.remove);
}

void DownloadsWindow::uninstall(const InstallablePackages& to_remove) {
  busy = true;
  vector<String> failed;
  {
    wxBusyCursor wait;
    FOR_EACH_CONST(p, to_remove) {
      p->action = PACKAGE_ACT_REMOVE | PACKAGE_ACT_LOCAL;
      bool ok = false;
      try {
        ok = package_manager.install(*p);
      } catch (const Error&) {}
      if (!ok) failed.push_back(p->description->short_name);
    }
    // The fonts stay, they are also used by other games and they are small
    previews.clear();
    loadGames();
    list->rebuild();
    // Don't let the new set window look for a game that is gone
    Version version;
    if (!package_manager.installedVersion(settings.default_game + _(".mse-game"), version)) {
      auto it = find_if(games.begin(), games.end(), [](const DownloadGame& g) { return g.installed; });
      if (it != games.end()) settings.default_game = it->package.BeforeLast(_('.'));
    }
    updateStatus();
    updateSelection();
    package_list_changed();
  }
  if (!failed.empty()) {
    wxMessageBox(_ERROR_1_("can't uninstall", short_list(failed)), GetTitle(), wxOK | wxICON_ERROR, this);
  }
  busy = false;
}

// ----------------------------------------------------------------------------- : DownloadsWindow : other events

void DownloadsWindow::onOpenFolder(wxCommandEvent&) {
  set<String> names = toUninstall();
  if (names.empty()) return;
  try {
    // The files of a card frame are together, those of a game are in a folder for each of its parts
    String path = package_manager.openAny(*names.begin(), true)->absoluteFilename();
    if (!list->selectedFrame() || !wxDirExists(path)) path = wxPathOnly(path);
    if (wxLaunchDefaultApplication(path)) return;
    wxMessageBox(_ERROR_1_("can't open folder", path), GetTitle(), wxOK | wxICON_ERROR, this);
  } catch (const Error& e) {
    wxMessageBox(e.what(), GetTitle(), wxOK | wxICON_ERROR, this);
  }
}

void DownloadsWindow::onCancel(wxCommandEvent&) {
  Close();
}

void DownloadsWindow::onClose(wxCloseEvent&) {
  if (IsModal()) EndModal(wxID_CANCEL);
  else Destroy();
}

void DownloadsWindow::onCharHook(wxKeyEvent& ev) {
  if (ev.GetKeyCode() == WXK_ESCAPE && FindFocus() == filter && filter->hasFilter()) {
    filter->clearFilter(true); // instead of closing the window
  } else if (ev.GetKeyCode() == 'F' && ev.ControlDown()) {
    filter->focusAndSelect();
  } else {
    ev.Skip();
  }
}

BEGIN_EVENT_TABLE(DownloadsWindow, wxDialog)
EVT_LISTBOX(ID_PACKAGE_LIST, DownloadsWindow::onSelect)
EVT_COMMAND(ID_PACKAGE_FILTER, wxEVT_COMMAND_TEXT_UPDATED, DownloadsWindow::onFilter)
EVT_BUTTON(ID_PACKAGE_LIST_BUTTON, DownloadsWindow::onStatusButton)
EVT_BUTTON(ID_INSTALL, DownloadsWindow::onDownload)
EVT_BUTTON(ID_UPGRADE, DownloadsWindow::onUpdate)
EVT_BUTTON(ID_REMOVE, DownloadsWindow::onUninstall)
EVT_BUTTON(ID_OPEN_PACKAGE_FOLDER, DownloadsWindow::onOpenFolder)
EVT_BUTTON(wxID_CANCEL, DownloadsWindow::onCancel)
EVT_CLOSE(DownloadsWindow::onClose)
EVT_CHAR_HOOK(DownloadsWindow::onCharHook)
EVT_TIMER(wxID_ANY, DownloadsWindow::onTimer)
END_EVENT_TABLE()

// ----------------------------------------------------------------------------- : Choosing a game

bool choose_first_game(Window* parent) {
  DownloadsWindow window(parent, true);
  window.ShowModal();
  return any_games_installed();
}

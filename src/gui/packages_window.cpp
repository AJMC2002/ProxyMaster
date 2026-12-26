//+----------------------------------------------------------------------------+
//| Description:  Magic Set Editor - Program to make card games                |
//| Copyright:    (C) Twan van Laarhoven and the other MSE developers          |
//| License:      GNU General Public License 2 or later (see file COPYING)     |
//+----------------------------------------------------------------------------+

// ----------------------------------------------------------------------------- : Includes

#include <util/prec.hpp>
#include <gui/packages_window.hpp>
#include <gui/package_update_list.hpp>
#include <gui/downloadable_installers.hpp>
#include <gui/game_chooser_window.hpp>
#include <gui/control/filter_ctrl.hpp>
#include <gui/util.hpp>
#include <gui/set/window.hpp>
#include <util/io/package_manager.hpp>
#include <util/spell_checker.hpp>
#include <util/window_id.hpp>
#include <data/installer.hpp>
#include <data/updater.hpp>
#include <data/settings.hpp>
#include <gfx/gfx.hpp>
#include <wx/wfstream.h>
#include <wx/dcbuffer.h>
#include <wx/progdlg.h>
#include <wx/stopwatch.h>
#include <wx/gauge.h>
#include <wx/utils.h>
#include <wx/tokenzr.h>
#include <wx/stdpaths.h>

DECLARE_POINTER_TYPE(Installer);

DownloadableInstallerList downloadable_installers;

// ----------------------------------------------------------------------------- : PackageInfoPanel

/// Information on a package or a group of packages
class PackageInfoPanel : public wxPanel {
public:
  PackageInfoPanel(Window* parent);
  
  void setInfo(const Image& image, const String& title, const vector<String>& lines);
  
  wxSize DoGetBestSize() const override;
private:
  Bitmap         image;
  String         title;
  vector<String> lines;
  
  DECLARE_EVENT_TABLE();
  
  void onPaint(wxPaintEvent&);
  void onSize(wxSizeEvent&);
  void draw(DC&);
};

PackageInfoPanel::PackageInfoPanel(Window* parent)
  : wxPanel(parent, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxBORDER_THEME)
{}

void PackageInfoPanel::setInfo(const Image& image, const String& title, const vector<String>& lines) {
  this->image = image.Ok() ? Bitmap(image) : Bitmap();
  this->title = title;
  this->lines = lines;
  Refresh(false);
}

void PackageInfoPanel::onPaint(wxPaintEvent&) {
  wxBufferedPaintDC dc(this);
  try {
    draw(dc);
  } CATCH_ALL_ERRORS(false); // don't show message boxes in onPaint!
}
void PackageInfoPanel::onSize(wxSizeEvent& ev) {
  Refresh(false);
  ev.Skip();
}
void PackageInfoPanel::draw(DC& dc) {
  wxSize cs = GetClientSize();
  dc.SetPen(*wxTRANSPARENT_PEN);
  dc.SetBrush(wxSystemSettings::GetColour(wxSYS_COLOUR_WINDOW));
  dc.SetTextForeground(wxSystemSettings::GetColour(wxSYS_COLOUR_WINDOWTEXT));
  dc.DrawRectangle(0,0,cs.x,cs.y);
  const int border = 8;
  int x = border, y = border;
  if (image.Ok()) {
    dc.DrawBitmap(image, x, max(y, (cs.y - image.GetHeight()) / 2));
    x += image.GetWidth() + 2 * border;
  }
  const int width = cs.x - x - border;
  if (width <= 0) return;
  dc.SetFont(GetFont().Scaled(1.3f).Bold());
  dc.DrawText(wxControl::Ellipsize(title, dc, wxELLIPSIZE_END, width), x, y);
  y += dc.GetCharHeight() + 6;
  dc.SetFont(GetFont());
  // the other lines are wrapped between words
  FOR_EACH_CONST(text, lines) {
    String line;
    wxStringTokenizer words(text, _(" "));
    while (words.HasMoreTokens()) {
      String word = words.GetNextToken();
      String longer = line.empty() ? word : line + _(" ") + word;
      if (!line.empty() && dc.GetTextExtent(longer).x > width) {
        dc.DrawText(line, x, y);
        y += dc.GetCharHeight() + 2;
        line = word;
      } else {
        line = longer;
      }
    }
    dc.DrawText(line, x, y);
    y += dc.GetCharHeight() + 4;
  }
}

wxSize PackageInfoPanel::DoGetBestSize() const {
  return wxSize(200, max(158, 8 * (GetCharHeight() + 3) + 16));
}

BEGIN_EVENT_TABLE(PackageInfoPanel, wxPanel)
  EVT_PAINT(PackageInfoPanel::onPaint)
  EVT_SIZE (PackageInfoPanel::onSize)
END_EVENT_TABLE()


// ----------------------------------------------------------------------------- : PackagesProgressDialog

PackagesProgressDialog::PackagesProgressDialog(Window* parent, int to_download, int to_change)
  : wxDialog(parent, wxID_ANY, _TITLE_("installing updates"), wxDefaultPosition, wxDefaultSize, wxDEFAULT_DIALOG_STYLE | wxSTAY_ON_TOP)
  , max_steps(to_download + to_change + 1)
  , cancelled(false)
{
  const int text_style = wxST_NO_AUTORESIZE | wxST_ELLIPSIZE_MIDDLE | wxALIGN_LEFT;
  String summary = _LABEL_2_("downloading updates", String("0"), String()<<to_download);
  summary_text  = new wxStaticText(this, wxID_ANY, summary, wxDefaultPosition, wxDefaultSize, text_style);
  overall_gauge = new wxGauge(this, wxID_ANY, max_steps,    wxDefaultPosition, wxSize(-1,18), wxGA_HORIZONTAL | wxGA_SMOOTH);
  package_text  = new wxStaticText(this, wxID_ANY, _(" "),  wxDefaultPosition, wxDefaultSize, text_style);
  detail_text   = new wxStaticText(this, wxID_ANY, _(" "),  wxDefaultPosition, wxDefaultSize, text_style);
  detail_gauge  = new wxGauge(this, wxID_ANY, DETAIL_RANGE, wxDefaultPosition, wxSize(-1,18), wxGA_HORIZONTAL | wxGA_SMOOTH);
  cancel_button = new wxButton(this, wxID_CANCEL);
  
  wxBoxSizer* v = new wxBoxSizer(wxVERTICAL);
    v->Add(summary_text,  0, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, 10);
    v->Add(overall_gauge, 0, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, 10);
    v->AddSpacer(30);
    v->Add(package_text,  0, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, 10);
    v->Add(detail_text,   0, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, 10);
    v->Add(detail_gauge,  0, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, 10);
    v->Add(cancel_button, 0, wxALIGN_RIGHT | wxALL, 12);
  v->SetMinSize(wxSize(600, -1));
  SetSizerAndFit(v);
  CentreOnParent();
  
  Show();
  disabler = make_unique<wxWindowDisabler>(this);
  refresh();
}

PackagesProgressDialog::~PackagesProgressDialog() {
  disabler.reset();
}

void PackagesProgressDialog::setSteps(int steps) {
  max_steps = steps + 1;
  overall_gauge->SetRange(max_steps);
}

bool PackagesProgressDialog::setOverall(int step, const String& summary, const String& package_name) {
  summary_text->SetLabelText(summary);
  overall_gauge->SetValue(min(step, max_steps));
  // start of a new package
  package_text->SetLabelText(package_name.empty() ? String(" ") : _LABEL_1_("current package", package_name));
  detail_text->SetLabelText(_(" "));
  detail_gauge->SetValue(0);
  refresh();
  return !cancelled;
}

bool PackagesProgressDialog::setDetail(long long done, long long total, const String& text) {
  detail_text->SetLabelText(text);
  if (total > 0) {
    detail_gauge->SetValue((int)min<long long>(DETAIL_RANGE, max<long long>(0, done) * DETAIL_RANGE / total));
  } else {
    detail_gauge->Pulse();
  }
  refresh();
  return !cancelled;
}

void PackagesProgressDialog::setCancelEnabled(bool enabled) {
  cancel_button->Enable(enabled && !cancelled);
}

void PackagesProgressDialog::finish() {
  Hide();
  disabler.reset();
}

void PackagesProgressDialog::refresh() {
  Update();
  wxYieldIfNeeded(); // for the cancel button
}

void PackagesProgressDialog::requestCancel() {
  if (!cancel_button->IsEnabled()) return;
  cancelled = true;
  cancel_button->Disable();
}

void PackagesProgressDialog::onCancel(wxCommandEvent&) {
  requestCancel();
}
void PackagesProgressDialog::onClose(wxCloseEvent& ev) {
  // closing the window is the same as pressing cancel
  ev.Veto();
  requestCancel();
}

BEGIN_EVENT_TABLE(PackagesProgressDialog, wxDialog)
  EVT_BUTTON(wxID_CANCEL, PackagesProgressDialog::onCancel)
  EVT_CLOSE (             PackagesProgressDialog::onClose)
END_EVENT_TABLE()


// ----------------------------------------------------------------------------- : PackagesWindow

DEFINE_EVENT_TYPE(EVENT_PACKAGE_LIST_CHANGED);

static PackageAction install_location() {
  return is_install_local(settings.install_type) ? PACKAGE_ACT_LOCAL : PACKAGE_ACT_GLOBAL;
}

PackagesWindow::PackagesWindow(Window* parent)
  : where(install_location()), choices(where)
  , waiting_for_list(true)
{
  // request download before searching disk so we do two things at once
  downloadable_installers.retry();
  downloadable_installers.download();
  init(parent);
}
PackagesWindow::PackagesWindow(Window* parent, const InstallerP& installer)
  : where(install_location()), choices(where)
  , installer(installer)
  , waiting_for_list(false)
{
  init(parent);
  package_list->expandAll();
  // mark all packages in the installer for installation
  InstallablePackages all;
  FOR_EACH(ip, installable_packages) {
    if (ip->can(PACKAGE_ACT_INSTALL)) all.push_back(ip);
  }
  choose(all, PACKAGE_ACT_INSTALL);
}

void PackagesWindow::init(Window* parent) {
  Create(parent, wxID_ANY, installer ? _TITLE_("install from file") : _TITLE_("packages window"), wxDefaultPosition, wxDefaultSize,
         wxDEFAULT_DIALOG_STYLE | wxCLIP_CHILDREN | wxRESIZE_BORDER);
  wxBusyCursor wait;
  loadPackages();
  
  // ui elements
  wxStaticText* explanation = new wxStaticText(this, wxID_ANY, installer ? _LABEL_("install from file explanation") : _LABEL_("packages explanation"));
  package_list   = new PackageUpdateList(this, installable_packages, !!installer, ID_PACKAGE_LIST);
  package_info   = new PackageInfoPanel(this);
  install_button = new wxButton(this, ID_INSTALL, _BUTTON_("install package"));
  update_button  = new wxButton(this, ID_UPGRADE, _BUTTON_("upgrade package"));
  remove_button  = new wxButton(this, ID_REMOVE,  _BUTTON_("remove package"));
  undo_button    = new wxButton(this, ID_KEEP,    _BUTTON_("undo package change"));
  summary        = new wxStaticText(this, wxID_ANY, _(""), wxDefaultPosition, wxDefaultSize, wxST_ELLIPSIZE_END | wxST_NO_AUTORESIZE);
  apply_button   = new wxButton(this, wxID_APPLY, installer ? _BUTTON_("install packages") : _BUTTON_("apply package changes"));
  
  // init sizer
  wxBoxSizer* v = new wxBoxSizer(wxVERTICAL);
    v->Add(explanation, 0, wxLEFT | wxRIGHT | wxTOP, 10);
    if (!installer) {
      filter = new FilterCtrl(this, ID_PACKAGE_FILTER, _LABEL_("search packages"), _(""));
      show   = new wxChoice(this, ID_PACKAGE_SHOW);
      // in the order of PackageShow
      show->Append(_LABEL_("show all packages"));
      show->Append(_LABEL_("show installed packages"));
      show->Append(_LABEL_("show package updates"));
      show->Append(_LABEL_("show package changes"));
      show->SetSelection(SHOW_EVERYTHING);
      list_status = new wxStaticText(this, wxID_ANY, _(""), wxDefaultPosition, wxDefaultSize, wxST_ELLIPSIZE_END | wxST_NO_AUTORESIZE);
      list_button = new wxButton(this, ID_PACKAGE_LIST_BUTTON, _BUTTON_("select all updates"));
      wxBoxSizer* h = new wxBoxSizer(wxHORIZONTAL);
        h->Add(filter, 1, wxALIGN_CENTER_VERTICAL);
        h->Add(new wxStaticText(this, wxID_ANY, _LABEL_("show packages")), 0, wxALIGN_CENTER_VERTICAL | wxLEFT | wxRIGHT, 8);
        h->Add(show,   0, wxALIGN_CENTER_VERTICAL);
      v->Add(h, 0, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, 10);
      wxBoxSizer* h2 = new wxBoxSizer(wxHORIZONTAL);
        h2->Add(list_status, 1, wxALIGN_CENTER_VERTICAL | wxRIGHT, 8);
        h2->Add(list_button, 0, wxALIGN_CENTER_VERTICAL | wxRESERVE_SPACE_EVEN_IF_HIDDEN);
      v->Add(h2, 0, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, 10);
    }
    v->Add(package_list, 1, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, 10);
    wxBoxSizer* h3 = new wxBoxSizer(wxHORIZONTAL);
      h3->Add(package_info, 1, wxEXPAND | wxRIGHT, 8);
      wxBoxSizer* v2 = new wxBoxSizer(wxVERTICAL);
        v2->Add(install_button, 0, wxEXPAND);
        v2->Add(update_button,  0, wxEXPAND | wxTOP, 4);
        v2->Add(remove_button,  0, wxEXPAND | wxTOP, 4);
        v2->Add(undo_button,    0, wxEXPAND | wxTOP, 4);
        v2->SetMinSize(wxSize(150, -1));
      h3->Add(v2);
    v->Add(h3, 0, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, 10);
    v->Add(summary, 0, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, 10);
    wxBoxSizer* h4 = new wxBoxSizer(wxHORIZONTAL);
      if (!installer && !dynamic_cast<GameChooserWindow*>(parent)) { // otherwise we came from there
        h4->Add(new wxButton(this, ID_ADD_GAME, _BUTTON_("add game")));
      }
      h4->AddStretchSpacer();
      h4->Add(new wxButton(this, wxID_CANCEL, _BUTTON_("close")), 0, wxRIGHT, 8);
      h4->Add(apply_button);
    v->Add(h4, 0, wxEXPAND | wxALL, 10);
  v->SetMinSize(860, 740);
  SetSizerAndFit(v);
  SetMinSize(wxSize(640, 480));
  CentreOnParent();
  
  updateListStatus();
  updateSelection();
  updateSummary();
  package_list->SetFocus();
  timer.SetOwner(this);
  timer.Start(100);
}

PackagesWindow::~PackagesWindow() {
  timer.Stop();
}

void PackagesWindow::loadPackages() {
  installable_packages.clear();
  package_manager.findAllInstalledPackages(installable_packages);
  if (installer) {
    merge(installable_packages, make_intrusive<DownloadableInstaller>(installer));
  } else if (!waiting_for_list) {
    FOR_EACH(inst, downloadable_installers.installers) merge(installable_packages, inst);
  }
  FOR_EACH(p, installable_packages) p->determineStatus();
  choices.apply(installable_packages);
}

void PackagesWindow::showUpdates() {
  show->SetSelection(SHOW_UPDATES);
  package_list->setFilter(filter->getFilterString(), SHOW_UPDATES);
  updateSelection();
}

// ----------------------------------------------------------------------------- : PackagesWindow : choosing packages

void PackagesWindow::choose(const InstallablePackages& packages, PackageAction action) {
  if (packages.empty()) return;
  vector<String> impossible = choices.choose(installable_packages, packages, action);
  if (show && show->GetSelection() == SHOW_CHANGES) package_list->rebuild();
  package_list->Refresh(false);
  updateSelection();
  updateSummary();
  if (!impossible.empty()) {
    String names;
    FOR_EACH(name, impossible) names += _("\n") + name;
    wxMessageBox(_ERROR_1_("missing dependencies", names), GetTitle(), wxOK | wxICON_WARNING, this);
  }
}

/// Has the user chosen to change this package? So not if it is changed because of another package
static bool is_chosen(const InstallablePackageP& p) {
  return !p->has(PACKAGE_ACT_NOTHING) && !p->automatic;
}

static InstallablePackages filter_packages(const InstallablePackages& packages, const std::function<bool(const InstallablePackageP&)>& keep) {
  InstallablePackages result;
  copy_if(packages.begin(), packages.end(), back_inserter(result), keep);
  return result;
}

void PackagesWindow::onAction(wxCommandEvent& ev) {
  InstallablePackages selected = package_list->getSelectedPackages();
  if (ev.GetId() == ID_KEEP) {
    choose(filter_packages(selected, is_chosen), PACKAGE_ACT_NOTHING);
  } else if (ev.GetId() == ID_REMOVE) {
    choose(filter_packages(selected, [&](const InstallablePackageP& p) { return p->can(PACKAGE_ACT_REMOVE | where); }), PACKAGE_ACT_REMOVE);
  } else {
    bool update = ev.GetId() == ID_UPGRADE;
    bool reinstall = package_list->getSelectedPackage() != nullptr;
    choose(filter_packages(selected, [&](const InstallablePackageP& p) {
      if (!p->can(PACKAGE_ACT_INSTALL)) return false;
      return update ? p->has(PACKAGE_UPDATES) : reinstall || !p->has(PACKAGE_INSTALLED);
    }), PACKAGE_ACT_INSTALL);
  }
}

void PackagesWindow::onCheck(wxCommandEvent&) {
  // Clicking the check box first reverts earlier changes, then installs what is missing, and otherwise removes everything
  InstallablePackages selected = package_list->getSelectedPackages();
  bool all_installed = all_of(selected.begin(), selected.end(), [](const InstallablePackageP& p) { return p->willBeInstalled(); });
  PackageAction revert = all_installed ? PACKAGE_ACT_INSTALL : PACKAGE_ACT_REMOVE;
  InstallablePackages which = filter_packages(selected, [&](const InstallablePackageP& p) { return is_chosen(p) && p->has(revert); });
  if (!which.empty()) {
    choose(which, PACKAGE_ACT_NOTHING);
  } else if (all_installed) {
    choose(filter_packages(selected, [&](const InstallablePackageP& p) {
      return p->has(PACKAGE_ACT_NOTHING) && p->can(PACKAGE_ACT_REMOVE | where);
    }), PACKAGE_ACT_REMOVE);
  } else {
    choose(filter_packages(selected, [&](const InstallablePackageP& p) {
      return p->has(PACKAGE_ACT_NOTHING) && !p->has(PACKAGE_INSTALLED) && p->can(PACKAGE_ACT_INSTALL);
    }), PACKAGE_ACT_INSTALL);
  }
}

void PackagesWindow::onPackageSelect(wxCommandEvent&) {
  updateSelection();
}

void PackagesWindow::onFilter(wxCommandEvent&) {
  package_list->setFilter(filter->getFilterString(), (PackageShow)show->GetSelection());
  updateSelection();
}

void PackagesWindow::onListButton(wxCommandEvent&) {
  if (downloadable_installers.failed()) {
    downloadable_installers.retry();
    waiting_for_list = true;
    updateListStatus();
  } else {
    choose(filter_packages(installable_packages, [](const InstallablePackageP& p) { return p->has(PACKAGE_UPDATES); }), PACKAGE_ACT_INSTALL);
  }
}

void PackagesWindow::onAddGame(wxCommandEvent&) {
  busy = true;
  bool installed = choose_and_install_game(this);
  busy = false;
  if (!installed) return;
  loadPackages();
  package_list->rebuild();
  updateListStatus();
  updateSelection();
  updateSummary();
  sendEvent();
}

// ----------------------------------------------------------------------------- : PackagesWindow : describing packages

static String human_size(long long size) {
  return wxFileName::GetHumanReadableSize(wxULongLong((wxULongLong_t)size));
}

/// Total size of what must be downloaded to install some packages
static long long download_size(const InstallablePackages& packages, bool& some_unknown) {
  long long total = 0;
  set<DownloadableInstaller*> seen;
  FOR_EACH_CONST(p, packages) {
    if (!p->installer || p->installer->installer || !seen.insert(p->installer.get()).second) continue;
    if (p->installer->size < 0) some_unknown = true;
    else total += p->installer->size;
  }
  return total;
}

/// Find the packages that also have to be downloaded to install a package
static void find_needed(const InstallablePackages& packages, const InstallablePackageP& package, InstallablePackages& needed) {
  FOR_EACH_CONST(dep, package->description->dependencies) {
    InstallablePackageP p = find_package(packages, dep->package);
    if (!p || (p->installed && p->installed->version >= dep->version)) continue;
    if (find(needed.begin(), needed.end(), p) != needed.end()) continue;
    needed.push_back(p);
    find_needed(packages, p, needed);
  }
}

/// Names of packages, not more than fit on a few lines
static String package_names(const InstallablePackages& packages) {
  const size_t max_names = 8;
  String names;
  for (size_t i = 0 ; i < packages.size() && i < max_names ; ++i) {
    if (i > 0) names += _(", ");
    names += packages[i]->description->short_name;
  }
  if (packages.size() > max_names) names += _(", ...");
  return names;
}

static String group_description(PackageGroup group, const String& game) {
  switch (group) {
    case GROUP_GAME:       return _LABEL_1_("game description", game);
    case GROUP_FRAMES:     return _LABEL_("card frames description");
    case GROUP_OLD_FRAMES: return _LABEL_("outdated card frames description");
    case GROUP_SYMBOLS:    return _LABEL_("symbols description");
    case GROUP_OVERLAYS:   return _LABEL_("overlays description");
    case GROUP_EXPORTS:    return _LABEL_("export formats description");
    case GROUP_SHARED:     return _LABEL_("shared parts description");
    case GROUP_LANGUAGES:  return _LABEL_("languages description");
    default:               return _LABEL_("program description");
  }
}

static String package_kind(PackageGroup group, const String& game) {
  switch (group) {
    case GROUP_FRAMES:     return _LABEL_1_("card frame for", game);
    case GROUP_OLD_FRAMES: return _LABEL_1_("outdated card frame for", game);
    case GROUP_SYMBOLS:    return _LABEL_1_("symbols for", game);
    case GROUP_OVERLAYS:   return _LABEL_1_("overlay for", game);
    case GROUP_EXPORTS:    return _LABEL_1_("export format for", game);
    case GROUP_SHARED:     return _LABEL_1_("shared part for", game);
    case GROUP_LANGUAGES:  return _LABEL_("languages description");
    default:               return _LABEL_("program description");
  }
}

void PackagesWindow::updateSelection() {
  InstallablePackages selected = package_list->getSelectedPackages();
  InstallablePackageP package  = package_list->getSelectedPackage();
  // describe the selected item
  Image image;
  String title = package_list->getSelectedName();
  vector<String> lines;
  if (package) {
    const PackageDescription& d = *package->description;
    image = package_list->getPreview(package);
    if (!d.full_name.empty() && d.full_name != d.short_name && d.full_name != title) lines.push_back(d.full_name);
    lines.push_back(package_kind(package_list->getSelectedGroup(), package_list->getSelectedGame()));
    String installed_version = package->installed ? package->installed->version.toString() : _LABEL_("no version");
    if (package->installer) {
      lines.push_back(_LABEL_2_("package versions", installed_version, d.version.toString()));
    } else {
      lines.push_back(_LABEL_1_("package version", installed_version));
    }
    if (package->has(PACKAGE_ACT_INSTALL) && package->automatic) {
      lines.push_back(_LABEL_1_("package needed by", package_names(filter_packages(installable_packages, [&](const InstallablePackageP& p) {
        const auto& deps = p->description->dependencies;
        return p->has(PACKAGE_ACT_INSTALL) && any_of(deps.begin(), deps.end(), [&](const PackageDependencyP& dep) { return dep->package == d.name; });
      }))));
    } else if (package->has(PACKAGE_ACT_REMOVE) && package->automatic) {
      lines.push_back(_LABEL_("package removed with"));
    }
    if (package->installer && (!package->installed || package->has(PACKAGE_UPDATES))) {
      if (package->installer->size > 0) lines.push_back(_LABEL_1_("package download size", human_size(package->installer->size)));
      InstallablePackages needed;
      find_needed(installable_packages, package, needed);
      needed.erase(remove(needed.begin(), needed.end(), package), needed.end());
      if (!needed.empty()) {
        bool some_unknown = false;
        long long size = download_size(needed, some_unknown);
        String text = _LABEL_1_("package also needs", package_names(needed));
        if (size > 0) text += _(" (") + human_size(size) + _(")");
        lines.push_back(text);
      }
    }
  } else if (!selected.empty()) {
    lines.push_back(group_description(package_list->getSelectedGroup(), package_list->getSelectedGame()));
    lines.push_back(package_list->getSelectedSummary());
    bool some_unknown = false;
    long long size = download_size(filter_packages(selected, [](const InstallablePackageP& p) { return !p->installed; }), some_unknown);
    if (size > 0) lines.push_back(_LABEL_1_("group download size", human_size(size)));
  } else if (package_list->isFiltered()) {
    title = _LABEL_("no packages found");
  }
  package_info->setInfo(image, title, lines);
  // what can be done with it?
  auto any = [&](const std::function<bool(const InstallablePackageP&)>& test) { return any_of(selected.begin(), selected.end(), test); };
  auto can_change = [](const InstallablePackageP& p) { return p->has(PACKAGE_ACT_NOTHING) || p->automatic; };
  bool reinstall = package && package->installed && !package->has(PACKAGE_UPDATES);
  install_button->SetLabel(reinstall ? _BUTTON_("reinstall package") : package ? _BUTTON_("install package") : _BUTTON_("install group"));
  update_button ->SetLabel(package ? _BUTTON_("upgrade package") : _BUTTON_("upgrade group"));
  remove_button ->SetLabel(package ? _BUTTON_("remove package")  : _BUTTON_("remove group"));
  install_button->Enable(any([&](const InstallablePackageP& p) { return can_change(p) && p->can(PACKAGE_ACT_INSTALL) && (reinstall || !p->installed); }));
  update_button ->Enable(any([&](const InstallablePackageP& p) { return can_change(p) && p->has(PACKAGE_UPDATES); }));
  remove_button ->Enable(any([&](const InstallablePackageP& p) { return can_change(p) && p->can(PACKAGE_ACT_REMOVE | where); }));
  undo_button   ->Enable(any(is_chosen));
}

void PackagesWindow::updateSummary() {
  int install = 0, needed = 0, update = 0, remove = 0;
  FOR_EACH(p, installable_packages) {
    if      (p->has(PACKAGE_ACT_REMOVE))   ++remove;
    else if (!p->has(PACKAGE_ACT_INSTALL)) continue;
    else if (p->automatic)                 ++needed;
    else if (p->has(PACKAGE_UPDATES))      ++update;
    else                                   ++install;
  }
  vector<String> parts;
  if (install) parts.push_back(_LABEL_1_("packages to install", String() << install));
  if (update)  parts.push_back(_LABEL_1_("packages to update",  String() << update));
  if (needed)  parts.push_back(_LABEL_1_("packages needed",     String() << needed));
  if (remove)  parts.push_back(_LABEL_1_("packages to remove",  String() << remove));
  String text;
  FOR_EACH(part, parts) text += (text.empty() ? _("") : _(", ")) + part;
  if (parts.empty()) {
    text = _LABEL_("no package changes");
  } else {
    text += _(".");
    bool some_unknown = false;
    long long size = download_size(filter_packages(installable_packages, [](const InstallablePackageP& p) { return p->has(PACKAGE_ACT_INSTALL); }), some_unknown);
    if (size > 0) {
      text += _(" ") + (some_unknown ? _LABEL_1_("at least to download", human_size(size)) : _LABEL_1_("to download", human_size(size)));
    }
  }
  summary->SetLabel(text);
  apply_button->Enable(!parts.empty());
}

void PackagesWindow::updateListStatus() {
  if (!list_status) return;
  int updates = (int)count_if(installable_packages.begin(), installable_packages.end(), [](const InstallablePackageP& p) { return p->has(PACKAGE_UPDATES); });
  bool failed = !waiting_for_list && downloadable_installers.failed();
  list_status->SetLabel(waiting_for_list ? _LABEL_("awaiting package list")
                      : failed           ? _LABEL_("no package list")
                      : updates == 0     ? _LABEL_("no package updates")
                      : updates == 1     ? _LABEL_("one package update")
                      :                    _LABEL_1_("package updates available", String() << updates));
  list_button->SetLabel(failed ? _BUTTON_("try again") : _BUTTON_("select all updates"));
  list_button->Show(failed || updates > 0);
  Layout();
}

void PackagesWindow::onTimer(wxTimerEvent&) {
  if (busy) return;
  if (package_list->checkPreviews()) updateSelection();
  if (waiting_for_list && downloadable_installers.download()) {
    waiting_for_list  = false;
    waiting_for_sizes = true;
    loadPackages();
    package_list->rebuild();
    updateListStatus();
    updateSelection();
    updateSummary();
  } else if (waiting_for_sizes && downloadable_installers.download_sizes()) {
    waiting_for_sizes = false;
    package_list->Refresh(false);
    updateSelection();
    updateSummary();
  }
}

// ----------------------------------------------------------------------------- : PackagesWindow : installing

bool PackagesWindow::checkReadOnlyFilesBeforeRemoving() {
  FOR_EACH(ip, installable_packages) {
    if (!ip->has(PACKAGE_ACT_REMOVE)) continue;
    vector<String> read_only_files;
    try {
      PackagedP p = package_manager.openAny(ip->description->name, true);
      read_only_files = p->read_only_files;
    } catch (const Error&) {
      continue; // package can't be opened, nothing to warn about
    }
    if (read_only_files.empty()) continue;
    String patterns;
    FOR_EACH(pattern, read_only_files) {
      if (!patterns.empty()) patterns += _("\n");
      patterns += _("    ") + pattern;
    }
    wxMessageDialog dlg(
      this,
      _ERROR_2_("uninstall read only", ip->description->name, patterns),
      GetTitle(),
      wxICON_EXCLAMATION | wxYES_NO
    );
    dlg.SetYesNoLabels(_BUTTON_("uninstall anyway"), _BUTTON_("abort"));
    if (dlg.ShowModal() != wxID_YES) {
      // Abort: un-schedule all pending removals
      choose(filter_packages(installable_packages, [](const InstallablePackageP& p) { return p->has(PACKAGE_ACT_REMOVE) && !p->automatic; }), PACKAGE_ACT_NOTHING);
      return false;
    }
  }
  return true;
}

bool PackagesWindow::applyChanges(String& result) {
  // count number of packages to change
  bool app_change = false;
  int to_change   = 0;
  int to_download = 0;
  int to_remove   = 0;
  int with_modifications = 0;
  FOR_EACH(ip, installable_packages) {
    if (ip->description->name == mse_package) {
      if (ip->has(PACKAGE_ACT_INSTALL)) app_change = true;
      continue;
    } 
    if (!ip->has(PACKAGE_ACT_NOTHING)) ++to_change;
    if (ip->has(PACKAGE_ACT_INSTALL) && ip->installer && !ip->installer->installer) ++to_download;
    if (ip->has(PACKAGE_ACT_REMOVE)) {
      to_remove++;
      if (ip->has(PACKAGE_MODIFIED)) with_modifications++;
    }
  }
  // anything to do?
  if (!to_change && !app_change) return false;
  // Warn about removing
  if (to_remove) {
    String question = with_modifications == 0
      ? _ERROR_1_("remove packages", String()<<to_remove)
      : _ERROR_2_("remove packages modified", String()<<to_remove, String()<<with_modifications);
    InstallablePackages removed = filter_packages(installable_packages, [](const InstallablePackageP& p) { return p->has(PACKAGE_ACT_REMOVE); });
    int answer = wxMessageBox(question + _("\n\n") + package_names(removed),
      GetTitle(), wxICON_EXCLAMATION | wxYES_NO, this);
    if (answer != wxYES) return false;
  }
  // progress dialog
  PackagesProgressDialog progress(this, to_download, to_change);
  bool changed = false; // have we started to change things?
  try {
    // Download installers, report how much has been downloaded
    int package_pos = 0, step = 0;
    FOR_EACH(ip, installable_packages) {
      if (ip->description->name == mse_package) continue;
      if (ip->has(PACKAGE_ACT_INSTALL) && ip->installer && !ip->installer->installer) {
        if (!progress.setOverall(step++, _LABEL_2_("downloading updates", String()<<++package_pos, String()<<to_download), ip->description->short_name)) {
          return false; // aborted
        }
        ip->ensureIsDownloaded([&](long long received, long long total) {
          String details;
          if (received <= 0) {
            details = _LABEL_("connecting updates");
          } else if (total > 0) {
            details = _LABEL_3_("downloaded updates",
                                wxFileName::GetHumanReadableSize(wxULongLong((wxULongLong_t)received)),
                                wxFileName::GetHumanReadableSize(wxULongLong((wxULongLong_t)total)),
                                String()<<(int)min<long long>(100, received * 100 / total));
          } else {
            // the server did not tell us how large the package is
            details = _LABEL_1_("downloaded updates unknown",
                                wxFileName::GetHumanReadableSize(wxULongLong((wxULongLong_t)received)));
          }
          return progress.setDetail(received, total, details);
        });
        if (progress.wasCancelled()) return false; // aborted
      }
    }
    // Install stuff, report how many files have been written
    progress.setCancelEnabled(false); // don't allow abort from now on
    package_pos = 0;
    int install = 0, remove = 0;
    changed = true;
    FOR_EACH(ip, installable_packages) {
      if (ip->description->name == mse_package) continue; // app, we'll do that last
      if (ip->has(PACKAGE_ACT_NOTHING)) continue; // package unchanged
      progress.setOverall(step++, _LABEL_2_("installing updates", String()<<++package_pos, String()<<to_change), ip->description->short_name);
      if (ip->has(PACKAGE_ACT_REMOVE)) {
        progress.setDetail(0, 0, _LABEL_("removing updates"));
      }
      wxStopWatch since_update;
      bool ok = package_manager.install(*ip, [&](int files_done, int files_total) {
        if (files_total <= 0) return;
        if (files_done > 0 && files_done < files_total && since_update.Time() < 50) return;
        since_update.Start();
        progress.setDetail(files_done, files_total, _LABEL_3_("installed updates",
                                                              String()<<files_done,
                                                              String()<<files_total,
                                                              String()<<min(100, files_done * 100 / files_total)));
      });
      if (ok) {
        install += ip->has(PACKAGE_ACT_INSTALL);
        remove  += ip->has(PACKAGE_ACT_REMOVE);
      }
    }
    // Update the cards otherwise they will be saved with the new versions of the stylesheets without ever having been updated
    progress.setOverall(step++, _LABEL_("updating cards"));
    if (SetWindow* set_window = findSetWindow()) {
      if (SetP set = set_window->getSet()) {
        set->updateCardsScripts();
      }
    }
  
    SpellChecker::destroyAll(); // the packages can contain dictionaries
    // Report on package status
    progress.finish();
    FOR_EACH(ip, installable_packages) {
      if (ip->installer) ip->installer->unload(); // no need to keep the temporary files
    }
    result = _LABEL_2_("package changes done", String()<<install, String()<<remove);
    if (install + remove < to_change) {
      wxMessageBox(_ERROR_1_("some packages not changed", String()<<(to_change - install - remove)), GetTitle(), wxICON_ERROR | wxOK, this);
    }
  
    // Launch exe updater if necessary
    if (app_change) {
      // Hard code the only updater, for now
      PackagedP updater_package = package_manager.openAny(_("github-zip-extractor.mse-updater"));
      if (updater_package) {
        Updater* updater = dynamic_cast<Updater*>(updater_package.get());
        if (updater) {
          String darkmode = String("darkmode") << settings.darkMode();
          String locale   = String("locale")   << settings.locale;
          locale.Replace("-", "");
          updater->updateApplication(darkmode + _(" ") + locale);
        }
        else {
          queue_message(MESSAGE_ERROR, _("Failed to load updater package 'github-zip-extractor.mse-updater'."));
        }
      }
      else {
        queue_message(MESSAGE_ERROR, _("Failed to load updater package 'github-zip-extractor.mse-updater'."));
      }
    
      // Check for any updater, for later (very slow)
      //vector<InstallablePackageP> installed_packages;
      //package_manager.findAllInstalledPackages(installed_packages);
      //FOR_EACH(p, installed_packages) {
      //  if (!p->description->name.EndsWith(".mse-updater")) continue;
      //  PackagedP updater_package = package_manager.openAny(p->description->name);
      //  Updater* updater = dynamic_cast<Updater*>(updater_package.get());
      //  if (updater) {
      //    String darkmode = String("darkmode") << settings.darkMode();
      //    String locale   = String("locale")   << settings.locale;
      //    locale.Replace("-", "");
      //    updater->updateApplication(darkmode + _(" ") + locale);
      //    break;
      //  }
      //  else {
      //    queue_message(MESSAGE_ERROR, _("Failed to load updater package '" + p->description->name + "'."));
      //  }
      //}
    }
  } catch (const Error& e) {
    progress.finish();
    wxMessageBox(e.what(), GetTitle(), wxICON_ERROR | wxOK, this);
  }
  return changed;
}

void PackagesWindow::onApply(wxCommandEvent&) {
  if (busy) return;
  busy = true;
  String result;
  if (checkReadOnlyFilesBeforeRemoving() && applyChanges(result)) {
    choices.clear();
    loadPackages();
    package_list->rebuild();
    updateListStatus();
    updateSelection();
    updateSummary();
    summary->SetLabel(result);
    sendEvent();
    if (installer && !result.empty()) {
      wxMessageBox(result, GetTitle(), wxICON_INFORMATION | wxOK, this);
      Close();
    }
  }
  busy = false;
}

void PackagesWindow::onCancel(wxCommandEvent&) {
  Close();
}

void PackagesWindow::onClose(wxCloseEvent&) {
  if (IsModal()) EndModal(wxID_CANCEL);
  else           Destroy();
}

void PackagesWindow::onCharHook(wxKeyEvent& ev) {
  if (filter && ev.GetKeyCode() == WXK_ESCAPE && FindFocus() == filter && filter->hasFilter()) {
    filter->clearFilter(true); // instead of closing the window
  } else if (filter && ev.GetKeyCode() == 'F' && ev.ControlDown()) {
    filter->focusAndSelect();
  } else {
    ev.Skip();
  }
}

SetWindow* PackagesWindow::findSetWindow() const {
  for (wxWindow* window = GetParent() ; window ; window = window->GetParent()) {
    if (SetWindow* set_window = dynamic_cast<SetWindow*>(window)) return set_window;
  }
  return nullptr;
}

void PackagesWindow::sendEvent() {
  wxWindow* target = findSetWindow();
  if (!target) target = GetParent();
  if (!target) return;
  wxCommandEvent ev(EVENT_PACKAGE_LIST_CHANGED, GetId());
  wxPostEvent(target, ev);
}

BEGIN_EVENT_TABLE(PackagesWindow, wxDialog)
  EVT_LISTBOX     (ID_PACKAGE_LIST,        PackagesWindow::onPackageSelect)
  EVT_CHECKLISTBOX(ID_PACKAGE_LIST,        PackagesWindow::onCheck)
  EVT_BUTTON      (ID_KEEP,                PackagesWindow::onAction)
  EVT_BUTTON      (ID_INSTALL,             PackagesWindow::onAction)
  EVT_BUTTON      (ID_REMOVE,              PackagesWindow::onAction)
  EVT_BUTTON      (ID_UPGRADE,             PackagesWindow::onAction)
  EVT_COMMAND     (ID_PACKAGE_FILTER, wxEVT_COMMAND_TEXT_UPDATED, PackagesWindow::onFilter)
  EVT_CHOICE      (ID_PACKAGE_SHOW,        PackagesWindow::onFilter)
  EVT_BUTTON      (ID_PACKAGE_LIST_BUTTON, PackagesWindow::onListButton)
  EVT_BUTTON      (ID_ADD_GAME,            PackagesWindow::onAddGame)
  EVT_BUTTON      (wxID_APPLY,             PackagesWindow::onApply)
  EVT_BUTTON      (wxID_CANCEL,            PackagesWindow::onCancel)
  EVT_CLOSE       (                        PackagesWindow::onClose)
  EVT_CHAR_HOOK   (                        PackagesWindow::onCharHook)
  EVT_TIMER       (wxID_ANY,               PackagesWindow::onTimer)
END_EVENT_TABLE()

//+----------------------------------------------------------------------------+
//| Description:  Magic Set Editor - Program to make card games                |
//| Copyright:    (C) Twan van Laarhoven and the other MSE developers          |
//| License:      GNU General Public License 2 or later (see file COPYING)     |
//+----------------------------------------------------------------------------+

// ----------------------------------------------------------------------------- : Includes

#include <util/prec.hpp>
#include <gui/package_install.hpp>
#include <gui/packages_window.hpp>
#include <gui/downloadable_installers.hpp>
#include <data/installer.hpp>
#include <data/settings.hpp>
#include <data/stylesheet_fonts.hpp>
#include <util/io/package_manager.hpp>
#include <wx/filename.h>

// ----------------------------------------------------------------------------- : Installing packages

bool any_games_installed() {
  vector<PackagedP> games;
  package_manager.findMatching(_("*.mse-game"), games);
  return !games.empty();
}

String human_size(long long size) {
  String text = wxFileName::GetHumanReadableSize(wxULongLong((wxULongLong_t)size), _("0 MB"), size >= 1000000 && size < 10000000 ? 1 : 0, wxSIZE_CONV_SI);
  text.Replace(_(".0 "), _(" "));
  return text;
}

String download_details(long long received, long long total) {
  if (received <= 0) return _LABEL_("connecting updates");
  String received_size = human_size(received);
  if (total <= 0) return _LABEL_1_("downloaded updates unknown", received_size);
  return _LABEL_3_("downloaded updates", received_size, human_size(total), String() << (int)min<long long>(100, received * 100 / total));
}

bool install_from_list(PackagesProgressDialog& progress, const vector<String>& names, bool replace) {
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
    if ((*it)->has(PACKAGE_ACT_INSTALL)) continue;
    if ((*it)->has(PACKAGE_INSTALLED) && (!replace || !(*it)->can(PACKAGE_ACT_INSTALL))) continue;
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

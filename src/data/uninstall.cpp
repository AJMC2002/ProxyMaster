//+----------------------------------------------------------------------------+
//| Description:  Magic Set Editor - Program to make card games                |
//| Copyright:    (C) Twan van Laarhoven and the other MSE developers          |
//| License:      GNU General Public License 2 or later (see file COPYING)     |
//+----------------------------------------------------------------------------+

// ----------------------------------------------------------------------------- : Includes

#include <util/prec.hpp>
#include <data/uninstall.hpp>
#include <data/github_pack.hpp>
#include <util/download.hpp>
#include <util/file_utils.hpp>
#include <util/io/package_manager.hpp>
#include <wx/dir.h>
#include <wx/filename.h>

// ----------------------------------------------------------------------------- : Dependencies

/// Is this package only useful to other packages?
static bool is_shared_part(const String& name) {
  return name.EndsWith(_(".mse-include")) || name.EndsWith(_(".mse-symbol-font"));
}

/// The packages that an installed package says it depends on, and the ones it uses without saying so
static set<String> used_packages(const String& name) {
  set<String> used;
  try {
    PackagedP package = package_manager.openAny(name, true);
    FOR_EACH(dep, package->dependencies) used.insert(dep->package);
    String main_file = package->absoluteFilename() + _("/") + name.substr(name.rfind(_(".mse-")) + 5);
    if (wxFileExists(main_file)) find_package_references(read_whole_file(main_file), used);
  } catch (const Error&) {} // a broken package doesn't use anything
  return used;
}

/// Everything that is used by some installed packages, including themselves
static set<String> used_by(const map<String, InstallablePackageP>& installed, vector<String> todo) {
  set<String> used;
  while (!todo.empty()) {
    String name = todo.back();
    todo.pop_back();
    if (!installed.count(name) || !used.insert(name).second) continue;
    FOR_EACH_CONST(other, used_packages(name)) todo.push_back(other);
  }
  return used;
}

// ----------------------------------------------------------------------------- : Uninstalling

UninstallPlan plan_uninstall(const InstallablePackages& packages, const set<String>& chosen) {
  map<String, InstallablePackageP> installed;
  FOR_EACH_CONST(p, packages) {
    if (p->installed) installed[p->description->name] = p;
  }
  auto removable = [](const InstallablePackageP& p) { return p->can(PACKAGE_ACT_REMOVE | PACKAGE_ACT_LOCAL); };
  // What could be removed? Only consider shared parts that the chosen packages use, others may be there for a reason
  set<String> candidates;
  FOR_EACH_CONST(name, used_by(installed, vector<String>(chosen.begin(), chosen.end()))) {
    if ((chosen.count(name) || is_shared_part(name)) && removable(installed[name])) candidates.insert(name);
  }
  // Keep what the other packages use
  vector<String> others;
  for (auto const& p : installed) {
    if (!candidates.count(p.first)) others.push_back(p.first);
  }
  set<String> needed = used_by(installed, others);
  UninstallPlan plan;
  FOR_EACH_CONST(name, candidates) {
    if (!needed.count(name)) plan.remove.push_back(installed[name]);
    else if (chosen.count(name)) plan.still_needed.push_back(installed[name]);
  }
  return plan;
}

vector<String> find_own_files(const PackageDescription& desc) {
  vector<String> own_files;
  if (desc.read_only_files.empty()) return own_files;
  try {
    PackagedP package = package_manager.openAny(desc.name, true);
    const String dir = package->absoluteFilename();
    wxFileName main_file(dir, desc.name.substr(desc.name.rfind(_(".mse-")) + 5));
    if (!wxDirExists(dir) || !main_file.FileExists()) return own_files;
    const wxDateTime installed = main_file.GetModificationTime();
    wxArrayString files;
    wxDir::GetAllFiles(dir, &files);
    FOR_EACH_CONST(file, files) {
      String name = normalize_internal_filename(file.substr(dir.size() + 1));
      bool own = any_of(desc.read_only_files.begin(), desc.read_only_files.end(), [&](const String& pattern) {
        return match_filename_wildcard(name, normalize_internal_filename(pattern));
      });
      // All files are written when installing, so the ones from another time have been changed
      if (own && abs((wxFileName(file).GetModificationTime() - installed).GetSeconds().ToLong()) > 60) {
        own_files.push_back(desc.name + _("/") + name);
      }
    }
  } catch (const Error&) {} // it can't be opened, so there is nothing to warn about
  return own_files;
}

//+----------------------------------------------------------------------------+
//| Description:  Magic Set Editor - Program to make card games                |
//| Copyright:    (C) Twan van Laarhoven and the other MSE developers          |
//| License:      GNU General Public License 2 or later (see file COPYING)     |
//+----------------------------------------------------------------------------+

#pragma once

// ----------------------------------------------------------------------------- : Includes

#include <util/prec.hpp>
#include <data/installer.hpp>

// ----------------------------------------------------------------------------- : Uninstalling

/// What happens when some packages are uninstalled
struct UninstallPlan {
  InstallablePackages remove;       ///< The chosen packages, and the parts that nothing else uses
  InstallablePackages still_needed; ///< Chosen packages that have to stay, because other packages use them
};

/// Find out what to remove when uninstalling some packages.
/** Card frames share parts such as symbols. Those are not visible to the user, so they go away together with the last
 *  package that uses them. Packages that are not in the directory of the user are never removed.
 */
UninstallPlan plan_uninstall(const InstallablePackages& packages, const set<String>& chosen);

/// Find the files in an installed package that are meant for changes by the user, and that have been changed.
/** Returns names like "magic.mse-game/custom_script" */
vector<String> find_own_files(const PackageDescription& package);

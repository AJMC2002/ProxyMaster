//+----------------------------------------------------------------------------+
//| Description:  Magic Set Editor - Program to make card games                |
//| Copyright:    (C) Twan van Laarhoven and the other MSE developers          |
//| License:      GNU General Public License 2 or later (see file COPYING)     |
//+----------------------------------------------------------------------------+

#pragma once

// ----------------------------------------------------------------------------- : Includes

#include <util/prec.hpp>

class PackagesProgressDialog;

// ----------------------------------------------------------------------------- : Installing packages

/// Are there any games installed? Without a game it is not possible to make a set.
bool any_games_installed();

/// Install packages from the list of installers, together with the packages they depend on.
/** Packages that are already installed are only changed if replace is set.
 *  Throws an Error on failure, returns false if the user cancelled */
bool install_from_list(PackagesProgressDialog& progress, const vector<String>& names, bool replace = false);

/// Install packages from the list of installers and the fonts they use, and show the progress.
/** Throws an Error on failure, returns false if the user cancelled before anything was installed */
bool install_packages(Window* parent, const vector<String>& names);

/// Describe a file size, like "45 MB"
String human_size(long long size);

/// Describe how much has been downloaded
String download_details(long long received, long long total);

/// Download the fonts that are used by packages that were just installed, as a step of the progress dialog.
/** Everything also works without them, so problems are only reported to the user */
void download_missing_fonts(PackagesProgressDialog& progress, int step, const vector<String>& packages, Window* parent);

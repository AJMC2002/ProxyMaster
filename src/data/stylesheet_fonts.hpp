//+----------------------------------------------------------------------------+
//| Description:  Magic Set Editor - Program to make card games                |
//| Copyright:    (C) Twan van Laarhoven and the other MSE developers          |
//| License:      GNU General Public License 2 or later (see file COPYING)     |
//+----------------------------------------------------------------------------+

#pragma once

// ----------------------------------------------------------------------------- : Includes

#include <util/prec.hpp>
#include <data/installer.hpp> // for DownloadProgressCallback

// ----------------------------------------------------------------------------- : Fonts of stylesheets

/// Download and load the fonts that installed stylesheets use, and that the user doesn't have yet.
/** Packages only name their fonts, they don't contain them. This knows where to find those for Magic, other packages
 *  and fonts are ignored.
 *  Throws an Error on failure, returns false if the user cancelled.
 */
bool download_stylesheet_fonts(const vector<String>& packages, const DownloadProgressCallback& progress);

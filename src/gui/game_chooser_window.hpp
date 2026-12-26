//+----------------------------------------------------------------------------+
//| Description:  Magic Set Editor - Program to make card games                |
//| Copyright:    (C) Twan van Laarhoven and the other MSE developers          |
//| License:      GNU General Public License 2 or later (see file COPYING)     |
//+----------------------------------------------------------------------------+

#pragma once

// ----------------------------------------------------------------------------- : Includes

#include <util/prec.hpp>

struct StarterGame;
class HoverButtonExt;
class PackagesProgressDialog;

// ----------------------------------------------------------------------------- : GameChooserWindow

/// Are there any games installed? Without a game it is not possible to make a set.
bool any_games_installed();

/// The name of a game in the game chooser for its package name, or an empty string if it is not in there
String starter_game_name(const String& game_package);

/// Ask the user what game to make cards for, then download that game with a few styles to get started.
/** Returns whether a game was installed */
bool choose_and_install_game(Window* parent);

/// Install packages from the list of installers, together with the packages they depend on.
/** Throws an Error on failure, returns false if the user cancelled */
bool install_packages(Window* parent, const vector<String>& names);

/// Describe how much has been downloaded
String download_details(long long received, long long total);

/// Download the fonts that are used by packages that were just installed, as a step of the progress dialog.
/** Everything also works without them, so problems are only reported to the user */
void download_missing_fonts(PackagesProgressDialog& progress, int step, const vector<String>& packages, Window* parent);

/// A window with a button for each game that can be downloaded
class GameChooserWindow : public wxDialog {
public:
  GameChooserWindow(Window* parent);

  /// The preview image for a game is available
  void showPreview(int game, const wxImage& image);

private:
  DECLARE_EVENT_TABLE();

  wxCheckBox* with_fonts;
  vector<HoverButtonExt*> buttons; ///< One for each game

  void onGame(wxCommandEvent&);
  void onMore(wxCommandEvent&);

  /// Download and install a game, returns false if the user cancelled
  bool install(const StarterGame& game);
};

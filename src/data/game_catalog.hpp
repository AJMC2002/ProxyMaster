//+----------------------------------------------------------------------------+
//| Description:  Magic Set Editor - Program to make card games                |
//| Copyright:    (C) Twan van Laarhoven and the other MSE developers          |
//| License:      GNU General Public License 2 or later (see file COPYING)     |
//+----------------------------------------------------------------------------+

#pragma once

// ----------------------------------------------------------------------------- : Includes

#include <util/prec.hpp>

// ----------------------------------------------------------------------------- : Game catalog

/// A card frame that can be downloaded for a game
struct CatalogFrame {
  const char* package = nullptr;
  const char* name = nullptr; ///< Name to show, in UTF-8. Not needed if it is in the list of installers
  double size_mb = 0;       ///< Approximate download size, with what it needs in addition to the starter frames
  const char* preview = nullptr; ///< Image in the package
  const char* font_directory = nullptr; ///< Directory with fonts that only this frame needs
};

/// A game for which we know where to find it, and what you need to get started
struct CatalogGame {
  const char* name;       ///< Name to show, in UTF-8
  const char* contents;   ///< What frames do you get to start with?
  int size_mb;    ///< Approximate download size of the game with the starter frames and fonts
  const char* preview;    ///< Image to show, a full url or a file in the first frame
  const char* package;    ///< Package of the game
  vector<CatalogFrame> starters;   ///< Downloaded together with the game, the first one becomes the default
  const char* repository; ///< GitHub repository with the packages, or null to use the list of installers
  const char* font_repository;
  const char* font_directory; ///< Directory with the fonts used on the cards, or null
  vector<CatalogFrame> more;       ///< Other frames, only needed if they are not in the list of installers

  /// Is this one of the starter frames?
  bool isStarter(const String& frame) const;
  /// Url of the image for the game
  String previewUrl() const;
  /// Url of the image for a frame of this game, can be empty
  String previewUrl(const CatalogFrame& frame) const;
};

/// Repository with the games other than Magic
extern const char* const OTHER_GAMES_REPOSITORY;

const vector<CatalogGame>& game_catalog();

/// Find a game by the name of its package, returns null if it is not in the catalog
const CatalogGame* find_catalog_game(const String& game_package);

/// The name of a game to show to the user, or an empty string if it is not in the catalog
String catalog_game_name(const String& game_package);

/// The game that a package belongs to, for example "magic.mse-game" for "magic-new.mse-style"
String game_package_for(const String& package_name);

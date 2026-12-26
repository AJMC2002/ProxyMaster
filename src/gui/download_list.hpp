//+----------------------------------------------------------------------------+
//| Description:  Magic Set Editor - Program to make card games                |
//| Copyright:    (C) Twan van Laarhoven and the other MSE developers          |
//| License:      GNU General Public License 2 or later (see file COPYING)     |
//+----------------------------------------------------------------------------+

#pragma once

// ----------------------------------------------------------------------------- : Includes

#include <util/prec.hpp>
#include <gui/control/tree_list.hpp>
#include <data/game_catalog.hpp>
#include <data/installer.hpp>

// ----------------------------------------------------------------------------- : Downloadable things

/// A card frame in the list of downloads
struct DownloadFrame {
  String name;    ///< Name of the package
  String label;   ///< Name to show
  String details; ///< More information, can be empty
  String preview; ///< Url of an image, can be empty
  String version;
  long long size = 0; ///< Download size with everything it needs that comes with neither the game nor the starter frames, 0 if not known
  int position_hint = 0;
  const char* font_directory = nullptr;
  InstallablePackageP package; ///< Null if it is not installed and not in the list of installers

  bool installed() const { return package && package->installed; }
  bool hasUpdate() const { return package && package->has(PACKAGE_UPDATES); }
};

/// A group of card frames for a game, that can be downloaded together
struct DownloadGroup {
  String key;
  String label;       ///< If empty, the frames are shown directly below the game
  String description;
  bool starters = false; ///< Are these downloaded together with the game?
  vector<DownloadFrame> frames;
  long long size = 0;    ///< Download size of what is not installed, 0 if not known
};

/// A game in the list of downloads
struct DownloadGame {
  String package; ///< Name of the package of the game
  String label;
  const CatalogGame* catalog = nullptr; ///< Null for games that we don't know
  bool installed = false;
  bool downloadable = false;
  bool has_update = false; ///< For the game or any part of it
  long long size = 0;
  vector<DownloadGroup> groups;

  /// The repository to download from, or null for the list of installers
  const char* repository() const { return catalog ? catalog->repository : nullptr; }
};

/// Find all games with their frames. The packages are the installed ones, combined with those from the list of installers
vector<DownloadGame> find_downloads(const InstallablePackages& packages);

// ----------------------------------------------------------------------------- : DownloadList

/// A list of games, with the card frames for each of them
class DownloadList : public TreeList {
public:
  DownloadList(Window* parent, const vector<DownloadGame>& games, int id = wxID_ANY);

  /// Show only things that match a search query
  void setFilter(const String& query);
  /// Expand an item, and select it. The key is the name of a package, or that of a group
  void show(const String& key);

  // The selected item. These are null if something higher up is selected
  const DownloadGame* selectedGame() const;
  const DownloadGroup* selectedGroup() const;
  const DownloadFrame* selectedFrame() const;

protected:
  // overridden methods from TreeList
  void initItems() override;
  void drawItem(DC& dc, size_t index, size_t column, int x, int y, bool selected) const override;

  size_t columnCount() const override { return 2; }
  String columnText(size_t column) const override;
  int columnWidth(size_t column) const override;

private:
  class TreeItem : public Item {
  public:
    String key; ///< To find the same item in another version of the list
    const DownloadGame* game = nullptr;
    const DownloadGroup* group = nullptr;
    const DownloadFrame* frame = nullptr;
  };

  const vector<DownloadGame>& games;
  String query;
  bool was_filtered = false; ///< Is the current list filtered?
  bool first_time = true;
  set<String> expanded;             ///< Keys of the items that the user has expanded

  const TreeItem* getSelectedItem() const;
  void addItem(const String& key, int level, const DownloadGame& game, const DownloadGroup* group = nullptr, const DownloadFrame* frame = nullptr);
};

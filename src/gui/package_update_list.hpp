//+----------------------------------------------------------------------------+
//| Description:  Magic Set Editor - Program to make card games                |
//| Copyright:    (C) Twan van Laarhoven and the other MSE developers          |
//| License:      GNU General Public License 2 or later (see file COPYING)     |
//+----------------------------------------------------------------------------+

#pragma once

// ----------------------------------------------------------------------------- : Includes

#include <util/prec.hpp>
#include <gui/control/tree_list.hpp>
#include <data/filter.hpp>
#include <data/installer.hpp>

// ----------------------------------------------------------------------------- : PackageUpdateList

/// The kinds of things that are grouped together in the list, in the order in which they are shown
enum PackageGroup
{  GROUP_GAME       ///< Everything for a game
,  GROUP_FRAMES
,  GROUP_OLD_FRAMES ///< Card frames that have been replaced by others
,  GROUP_SYMBOLS
,  GROUP_OVERLAYS
,  GROUP_EXPORTS
,  GROUP_SHARED     ///< Technical things that are used by the others
,  GROUP_LANGUAGES
,  GROUP_PROGRAM
};

/// What packages to show?
enum PackageShow
{  SHOW_EVERYTHING
,  SHOW_INSTALLED
,  SHOW_UPDATES
,  SHOW_CHANGES ///< Packages that are going to be installed or removed
};

/// A list of installed and downloadable packages, grouped by game and kind.
/** Sends a wxEVT_CHECKLISTBOX event when the user clicks the check box of the selected item */
class PackageUpdateList : public TreeList {
private:
  class TreeItem;
public:
  typedef intrusive_ptr<TreeItem> TreeItemP;

  PackageUpdateList(Window* parent, const InstallablePackages& packages, bool show_only_installable, int id = wxID_ANY);
  ~PackageUpdateList();

  /// Show only packages that match a search query
  void setFilter(const String& query, PackageShow show);
  /// Does the list show only some of the packages?
  bool isFiltered() const { return show != SHOW_EVERYTHING || !query.empty(); }

  /// The selected package, or null if a group is selected
  InstallablePackageP getSelectedPackage() const;
  /// The selected package, or all packages in the selected group
  InstallablePackages getSelectedPackages() const;
  /// The (kind of) group that is selected, or that contains the selected package
  PackageGroup getSelectedGroup() const;
  /// Name of the selected item
  String getSelectedName() const;
  /// Name of the game that the selected item belongs to
  String getSelectedGame() const;
  /// Describe how many of the packages in the selected group are installed
  String getSelectedSummary() const;

  /// The preview image for a package, it is downloaded if needed. In that case the list is redrawn when it is available
  Image getPreview(const InstallablePackageP& package) const;
  /// Update the list for images that have been downloaded, call this regularly. Returns whether there are any
  bool checkPreviews();

protected:
  // overridden methods from TreeList
  void initItems() override;
  void drawItem(DC& dc, size_t index, size_t column, int x, int y, bool selected) const override;
  int  checkBoxWidth() const override;
  void onCheck(size_t item) override;

  size_t columnCount() const override { return 3; }
  String columnText(size_t column) const override;
  int    columnWidth(size_t column) const override;
  
private:
  /// The list of packages we are displaying
  const InstallablePackages& packages;
  /// Show only packages with an installer?
  bool show_only_installable;

  String      query;
  PackageShow show = SHOW_EVERYTHING;

  bool        was_filtered = false; ///< Is the current list filtered?
  bool        first_time   = true;
  set<String> expanded_groups;      ///< Keys of the groups that the user has expanded

  struct Icons { Bitmap normal, grey; };
  mutable map<String, Icons> icons;      ///< Small icons by package name
  mutable set<String>        no_preview; ///< Packages for which there is no image, or not yet
  Icons group_icons, language_icons, package_icons;

  class TreeItem : public Item {
  public:
    String              label;
    String              key;     ///< To find the same item in another version of the list
    PackageGroup        group = GROUP_GAME;
    int                 position_hint = INT_MAX; ///< The lowest one of all packages in here
    InstallablePackageP package; ///< Null for groups
    vector<TreeItemP>   children;

    /// Find or create a group inside this one
    TreeItemP subGroup(const String& label, PackageGroup group);
    void toItems(vector<TreeList::ItemP>& items, int level = 0);
    void addPackages(InstallablePackages& packages) const;
  };

  TreeItem* getSelectedItem() const {
    return selection >= items.size() ? nullptr : static_cast<TreeItem*>(items[selection].get());
  }
  static bool compareItems(const TreeItemP& a, const TreeItemP& b);

  bool shouldShow(const InstallablePackage& package, const String& game, const vector<QuickFilterPart>& query) const;
  const Icons& getIcons(const TreeItem& item) const;
  static Icons makeIcons(const Image& image);
  /// "12 of 140 installed, 3 updates"
  static String summary(const TreeItem& item);

  friend class PackageIconRequest;
};

//+----------------------------------------------------------------------------+
//| Description:  Magic Set Editor - Program to make card games                |
//| Copyright:    (C) Twan van Laarhoven and the other MSE developers          |
//| License:      GNU General Public License 2 or later (see file COPYING)     |
//+----------------------------------------------------------------------------+

// ----------------------------------------------------------------------------- : Includes

#include <util/prec.hpp>
#include <gui/download_list.hpp>
#include <gui/package_install.hpp>
#include <gui/util.hpp>
#include <data/filter.hpp>
#include <data/settings.hpp>
#include <gfx/gfx.hpp>
#include <wx/filename.h>

// ----------------------------------------------------------------------------- : Groups of card frames

/// The groups that card frames for Magic can be in, in the order in which they are shown
enum FrameGroup { FRAMES_STARTER,
  FRAMES_SHOWCASE,
  FRAMES_MODERN,
  FRAMES_BASIC_LAND,
  FRAMES_8TH_EDITION,
  FRAMES_OLD,
  FRAMES_FUTURE,
  FRAMES_FAN_MADE,
  FRAMES_OTHER_CARDS,
  FRAMES_ACCESSORIES,
  FRAMES_MORE,
  FRAMES_OUTDATED ///< Only shown if they are installed
  ,
  FRAMES_OTHER    ///< Installed, but we don't know where they came from
  ,
  FRAME_GROUP_COUNT
};

static DownloadGroup make_group(FrameGroup group) {
  DownloadGroup g;
  g.key = String() << (int)group;
  g.starters = group == FRAMES_STARTER;
  switch (group) {
    case FRAMES_STARTER:
      g.label = _LABEL_("starter frames");
      g.description = _LABEL_("starter frames description");
      break;
    case FRAMES_SHOWCASE:
      g.label = _LABEL_("showcase frames");
      g.description = _LABEL_("showcase frames description");
      break;
    case FRAMES_MODERN:
      g.label = _LABEL_("modern frames");
      g.description = _LABEL_("modern frames description");
      break;
    case FRAMES_BASIC_LAND:
      g.label = _LABEL_("basic land frames");
      g.description = _LABEL_("basic land frames description");
      break;
    case FRAMES_8TH_EDITION:
      g.label = _LABEL_("8th edition frames");
      g.description = _LABEL_("8th edition frames description");
      break;
    case FRAMES_OLD:
      g.label = _LABEL_("old frames");
      g.description = _LABEL_("old frames description");
      break;
    case FRAMES_FUTURE:
      g.label = _LABEL_("future frames");
      g.description = _LABEL_("future frames description");
      break;
    case FRAMES_FAN_MADE:
      g.label = _LABEL_("fan made frames");
      g.description = _LABEL_("fan made frames description");
      break;
    case FRAMES_OTHER_CARDS:
      g.label = _LABEL_("other card kinds");
      g.description = _LABEL_("other card kinds description");
      break;
    case FRAMES_ACCESSORIES:
      g.label = _LABEL_("accessories");
      g.description = _LABEL_("accessories description");
      break;
    case FRAMES_MORE:
      g.label = _LABEL_("more frames");
      g.description = _LABEL_("more frames description");
      break;
    case FRAMES_OUTDATED:
      g.label = _LABEL_("outdated frames");
      g.description = _LABEL_("outdated frames description");
      break;
    default:
      g.label = _LABEL_("other frames");
      g.description = _LABEL_("other frames description");
      break;
  }
  return g;
}

/// Determine the group from an installer group, like "magic/M15 Frames/Booster Fun/Expedition"
static FrameGroup frame_group(const String& installer_group) {
  String path = installer_group.AfterFirst(_('/'));
  String era = path.BeforeFirst(_('/')), kind = path.AfterFirst(_('/')).BeforeFirst(_('/'));
  if (era == _("Deprecated")) return FRAMES_OUTDATED;
  if (kind == _("Fan Made")) return FRAMES_FAN_MADE;
  if (era == _("8th Edition Frames")) return FRAMES_8TH_EDITION;
  if (era == _("Old Frames")) return FRAMES_OLD;
  if (era == _("Future Frames")) return FRAMES_FUTURE;
  if (era == _("Satellite Games")) return FRAMES_OTHER_CARDS;
  if (era == _("Paraphernalia")) return FRAMES_ACCESSORIES;
  if (kind == _("Booster Fun")) return FRAMES_SHOWCASE;
  if (kind == _("Basic Land")) return FRAMES_BASIC_LAND;
  if (era == _("M15 Frames")) return FRAMES_MODERN;
  return FRAMES_MORE;
}

// ----------------------------------------------------------------------------- : Finding downloads

/// Calculates download sizes from the list of installers
class DownloadSizes {
public:
  DownloadSizes(const map<String, InstallablePackageP>& packages)
    : packages(packages) {}

  /// Add everything needed for a package that isn't installed yet, and that is not in other
  void addNeeded(const String& name, set<String>& needed, const set<String>& other = set<String>()) const {
    auto it = packages.find(name);
    if (it == packages.end() || it->second->installed || other.count(name) || !needed.insert(name).second) return;
    FOR_EACH_CONST(dep, it->second->description->dependencies) addNeeded(dep->package, needed, other);
  }

  /// Total size of some packages, or 0 if it is not known yet
  long long total(const set<String>& names) const {
    long long size = 0;
    set<DownloadableInstaller*> seen; // one installer can contain multiple packages
    FOR_EACH_CONST(name, names) {
      auto it = packages.find(name);
      if (it == packages.end() || !it->second->installer) continue;
      if (it->second->installer->size < 0) return 0;
      if (!seen.insert(it->second->installer.get()).second) continue;
      size += it->second->installer->size;
    }
    return size;
  }

private:
  const map<String, InstallablePackageP>& packages;
};

static DownloadFrame make_frame(const InstallablePackageP& package) {
  const PackageDescription& desc = *package->description;
  DownloadFrame frame;
  frame.name = desc.name;
  frame.package = package;
  frame.label = capitalize_sentence(desc.short_name.empty() ? desc.name : desc.short_name);
  if (desc.full_name != desc.short_name) frame.details = desc.full_name;
  frame.preview = settings.darkMode() && !desc.dark_icon_url.empty() ? desc.dark_icon_url : desc.icon_url;
  if (!starts_with(frame.preview, _("http"))) frame.preview.clear();
  frame.version = desc.version.toString();
  frame.position_hint = desc.position_hint;
  return frame;
}

static DownloadFrame make_frame(const CatalogGame& game, const CatalogFrame& catalog_frame, const InstallablePackageP& package) {
  DownloadFrame frame;
  if (package) frame = make_frame(package);
  if (catalog_frame.name) {
    frame.label = String::FromUTF8(catalog_frame.name);
    frame.preview = game.previewUrl(catalog_frame);
    frame.size = (long long)(catalog_frame.size_mb * 1000000);
  }
  frame.name = catalog_frame.package;
  frame.font_directory = catalog_frame.font_directory;
  return frame;
}

vector<DownloadGame> find_downloads(const InstallablePackages& packages) {
  map<String, InstallablePackageP> by_name;
  map<String, InstallablePackages> styles; // by game
  FOR_EACH_CONST(p, packages) {
    const String& name = p->description->name;
    by_name[name] = p;
    if (name.EndsWith(_(".mse-style"))) styles[game_package_for(name)].push_back(p);
  }
  auto find = [&](const String& name) {
    auto it = by_name.find(name);
    return it == by_name.end() ? InstallablePackageP() : it->second;
  };
  // The games
  vector<DownloadGame> games;
  for (auto const& catalog : game_catalog()) {
    DownloadGame game;
    game.catalog = &catalog;
    game.package = catalog.package;
    game.label = String::FromUTF8(catalog.name);
    game.downloadable = true;
    game.size = catalog.size_mb * 1000000LL;
    games.push_back(game);
  }
  FOR_EACH_CONST(p, packages) {
    const PackageDescription& desc = *p->description;
    if (!desc.name.EndsWith(_(".mse-game")) || find_catalog_game(desc.name)) continue;
    DownloadGame game;
    game.package = desc.name;
    game.label = capitalize_sentence(desc.full_name.empty() ? desc.short_name : desc.full_name);
    game.downloadable = !!p->installer;
    games.push_back(game);
  }
  // Their frames
  DownloadSizes sizes(by_name);
  FOR_EACH(game, games) {
    InstallablePackageP game_package = find(game.package);
    game.installed = game_package && game_package->installed;
    vector<DownloadGroup> groups;
    for (int i = 0; i < FRAME_GROUP_COUNT; ++i) groups.push_back(make_group((FrameGroup)i));
    set<String> seen;
    if (game.catalog) {
      auto add = [&](const CatalogFrame& frame, DownloadGroup& group) {
        InstallablePackageP package = find(frame.package);
        if (!package && !frame.name) return; // we don't have the list of installers yet
        if (seen.insert(frame.package).second) group.frames.push_back(make_frame(*game.catalog, frame, package));
      };
      FOR_EACH_CONST(frame, game.catalog->starters) add(frame, groups[FRAMES_STARTER]);
      FOR_EACH_CONST(frame, game.catalog->more) add(frame, groups[FRAMES_MORE]);
    }
    FOR_EACH_CONST(p, styles[game.package]) {
      if (!seen.insert(p->description->name).second) continue;
      FrameGroup group = !game.catalog ? FRAMES_STARTER
        : !p->installer                ? FRAMES_OTHER
                                       : frame_group(p->description->installer_group);
      if (group == FRAMES_OUTDATED && !p->installed) continue;
      groups[group].frames.push_back(make_frame(p));
    }
    if (!game.catalog) groups[FRAMES_STARTER].label.clear();
    // What has to be downloaded?
    set<String> base;
    sizes.addNeeded(game.package, base);
    FOR_EACH_CONST(frame, groups[FRAMES_STARTER].frames) sizes.addNeeded(frame.name, base);
    if (!game.catalog || (game.installed && !game.repository())) game.size = sizes.total(base);
    FOR_EACH(group, groups) {
      if (group.frames.empty()) continue;
      if (!group.starters && !(game.catalog && !game.catalog->more.empty())) {
        stable_sort(group.frames.begin(), group.frames.end(), [](const DownloadFrame& a, const DownloadFrame& b) {
          return a.position_hint != b.position_hint ? a.position_hint < b.position_hint : a.label.CmpNoCase(b.label) < 0;
        });
      }
      set<String> group_needs;
      FOR_EACH(frame, group.frames) {
        if (game.repository()) {
          if (!frame.installed()) group.size += frame.size;
          continue;
        }
        set<String> needs;
        const set<String>& other = group.starters ? set<String>() : base;
        sizes.addNeeded(frame.name, needs, other);
        frame.size = sizes.total(needs);
        group_needs.insert(needs.begin(), needs.end());
      }
      if (!game.repository()) group.size = sizes.total(group_needs);
      game.groups.push_back(group);
    }
  }
  FOR_EACH_CONST(p, packages) {
    if (!p->has(PACKAGE_UPDATES)) continue;
    String package = game_package_for(p->description->name);
    FOR_EACH(game, games) {
      if (game.package == package) game.has_update = true;
    }
  }
  // the games that are used come first
  stable_sort(games.begin(), games.end(), [](const DownloadGame& a, const DownloadGame& b) { return a.installed && !b.installed; });
  return games;
}

// ----------------------------------------------------------------------------- : DownloadList : items

DownloadList::DownloadList(Window* parent, const vector<DownloadGame>& games, int id)
  : TreeList(parent, id)
  , games(games) {
  item_height = max(item_height, 24);
  rebuild();
}

void DownloadList::setFilter(const String& new_query) {
  if (query == new_query) return;
  query = new_query;
  rebuild();
}

void DownloadList::addItem(const String& key, int level, const DownloadGame& game, const DownloadGroup* group, const DownloadFrame* frame) {
  intrusive_ptr<TreeItem> item(new TreeItem);
  item->key = key;
  item->level = level;
  item->game = &game;
  item->group = group;
  item->frame = frame;
  items.push_back(item);
}

void DownloadList::initItems() {
  // remember what is selected and expanded. Don't look at the games here, they have changed
  String selected_key = selection < items.size() ? static_cast<const TreeItem&>(*items[selection]).key : String();
  if (!was_filtered) {
    FOR_EACH(i, items) {
      const TreeItem& item = static_cast<const TreeItem&>(*i);
      if (item.expanded) expanded.insert(item.key);
      else expanded.erase(item.key);
    }
  }
  was_filtered = !query.empty();
  if (first_time && !games.empty()) {
    first_time = false;
    FOR_EACH_CONST(game, games) {
      if (game.installed) expanded.insert(game.package);
    }
  }
  // Add the games
  vector<QuickFilterPart> parsed_query = parse_quicksearch_query(query);
  items.clear();
  FOR_EACH_CONST(game, games) {
    auto matches = [&](const String& text) {
      return all_of(parsed_query.begin(), parsed_query.end(), [&](const QuickFilterPart& part) {
        return part.match(_("name"), game.label + _(" ") + text) == part.need_match;
      });
    };
    size_t game_pos = items.size();
    addItem(game.package, 0, game);
    FOR_EACH_CONST(group, game.groups) {
      size_t group_pos = items.size();
      String group_key = game.package + _("/") + group.key;
      int level = group.label.empty() ? 0 : 1;
      if (level) addItem(group_key, 1, game, &group);
      FOR_EACH_CONST(frame, group.frames) {
        if (was_filtered && !matches(group.label + _(" ") + frame.label + _(" ") + frame.details + _(" ") + frame.name)) continue;
        addItem(frame.name, level + 1, game, &group, &frame);
      }
      if (level && items.size() == group_pos + 1) items.pop_back(); // nothing in it
    }
    if (was_filtered && items.size() == game_pos + 1 && !matches(String())) items.pop_back();
  }
  // Restore the selected and expanded items
  selection = items.empty() ? NOTHING : 0;
  for (size_t i = 0; i < items.size(); ++i) {
    TreeItem& item = static_cast<TreeItem&>(*items[i]);
    item.expanded = !item.frame && (was_filtered || expanded.count(item.key));
    if (item.key == selected_key) selection = i;
  }
}

void DownloadList::show(const String& key) {
  for (size_t i = 0; i < items.size(); ++i) {
    if (static_cast<const TreeItem&>(*items[i]).key != key) continue;
    expand(i);
    int level = items[i]->level;
    for (size_t parent = i; parent > 0 && level > 0;) {
      --parent;
      if (items[parent]->level >= level) continue;
      level = items[parent]->level;
      expand(parent);
    }
    select(i);
    return;
  }
}

// ----------------------------------------------------------------------------- : DownloadList : selection

const DownloadList::TreeItem* DownloadList::getSelectedItem() const {
  return selection >= items.size() ? nullptr : static_cast<const TreeItem*>(items[selection].get());
}
const DownloadGame* DownloadList::selectedGame() const {
  const TreeItem* item = getSelectedItem();
  return item ? item->game : nullptr;
}
const DownloadGroup* DownloadList::selectedGroup() const {
  const TreeItem* item = getSelectedItem();
  return item ? item->group : nullptr;
}
const DownloadFrame* DownloadList::selectedFrame() const {
  const TreeItem* item = getSelectedItem();
  return item ? item->frame : nullptr;
}

// ----------------------------------------------------------------------------- : DownloadList : drawing

void DownloadList::drawItem(DC& dc, size_t index, size_t column, int x, int y, bool selected) const {
  const TreeItem& item = static_cast<const TreeItem&>(*items[index]);
  const Color color = wxSystemSettings::GetColour(selected ? wxSYS_COLOUR_HIGHLIGHTTEXT : wxSYS_COLOUR_WINDOWTEXT);
  const Color blue = settings.darkMode() ? Color(110, 150, 255) : Color(0, 0, 255);
  dc.SetTextForeground(color);
  String text;
  if (column == 0) {
    text = item.frame ? item.frame->label : item.group ? item.group->label
                                                       : item.game->label;
  } else {
    size_t installed = 0, total = 0;
    bool update = false;
    long long size = 0;
    if (item.frame) {
      total = 1;
      installed = item.frame->installed();
      update = item.frame->hasUpdate();
      size = item.frame->size;
    } else if (item.group) {
      total = item.group->frames.size();
      installed = count_if(item.group->frames.begin(), item.group->frames.end(), [](const DownloadFrame& f) { return f.installed(); });
      update = any_of(item.group->frames.begin(), item.group->frames.end(), [](const DownloadFrame& f) { return f.hasUpdate(); });
      size = item.group->size;
    } else {
      total = 1;
      installed = item.game->installed;
      update = item.game->has_update;
      size = item.game->size;
    }
    if (update) {
      if (!selected) dc.SetTextForeground(lerp(color, blue, 0.7));
      text = _LABEL_("package updates");
    } else if (installed == total) {
      text = _LABEL_("package installed");
    } else if (installed > 0) {
      text = _LABEL_2_("packages installed", String() << (int)installed, String() << (int)total);
    } else if (size > 0) {
      text = human_size(size);
    }
  }
  int right = columnWidth(0) + (column == 1 ? columnWidth(1) : 0);
  int width = right - x - 7;
  if (width <= 0) return;
  dc.DrawText(wxControl::Ellipsize(text, dc, wxELLIPSIZE_END, width), x + 3, y + (item_height - dc.GetCharHeight()) / 2);
}

String DownloadList::columnText(size_t column) const {
  return column == 0 ? _LABEL_("package name") : _LABEL_("package status");
}

int DownloadList::columnWidth(size_t column) const {
  const int status_width = 20 * GetCharWidth();
  return column == 0 ? GetClientSize().x - status_width : status_width;
}

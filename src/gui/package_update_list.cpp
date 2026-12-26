//+----------------------------------------------------------------------------+
//| Description:  Magic Set Editor - Program to make card games                |
//| Copyright:    (C) Twan van Laarhoven and the other MSE developers          |
//| License:      GNU General Public License 2 or later (see file COPYING)     |
//+----------------------------------------------------------------------------+

// ----------------------------------------------------------------------------- : Includes

#include <util/prec.hpp>
#include <gui/package_update_list.hpp>
#include <gui/game_chooser_window.hpp>
#include <gui/thumbnail_thread.hpp>
#include <gui/util.hpp>
#include <data/settings.hpp>
#include <gfx/gfx.hpp>
#include <util/io/package.hpp>
#include <wx/filename.h>
#include <wx/renderer.h>
#include <wx/webrequest.h>

// ----------------------------------------------------------------------------- : Grouping packages

/// The kind of group that a package belongs to
static PackageGroup package_group(const PackageDescription& desc) {
  String type = desc.name.AfterLast(_('.'));
  if (desc.name == mse_package || type == _("mse-updater"))                 return GROUP_PROGRAM;
  if (type == _("mse-locale"))                                              return GROUP_LANGUAGES;
  if (type == _("mse-style"))                                               return GROUP_FRAMES;
  if (type == _("mse-symbol-font"))                                         return GROUP_SYMBOLS;
  if (type == _("mse-export-template") || type == _("mse-import-template")) return GROUP_EXPORTS;
  if (desc.name.find(_("-overlay-")) != String::npos)                       return GROUP_OVERLAYS;
  return GROUP_SHARED;
}

static String group_name(PackageGroup group) {
  switch (group) {
    case GROUP_FRAMES:     return _LABEL_("card frames");
    case GROUP_OLD_FRAMES: return _LABEL_("outdated card frames");
    case GROUP_SYMBOLS:    return _LABEL_("symbols");
    case GROUP_OVERLAYS:   return _LABEL_("overlays");
    case GROUP_EXPORTS:    return _LABEL_("export formats");
    case GROUP_SHARED:     return _LABEL_("shared parts");
    case GROUP_LANGUAGES:  return _LABEL_("languages");
    default:               return _TITLE_("magic set editor");
  }
}

/// The part of the package name before the kind of package, for example "magic" for "magic-new.mse-style"
static String game_part(const String& package_name) {
  return package_name.substr(0, min(package_name.find(_('-')), package_name.find(_(".mse-"))));
}

/// The groups of a package, like {"magic", "M15 Frames", "Standard"}. The last part is only the package itself
static vector<String> installer_groups(const PackageDescription& desc) {
  vector<String> parts;
  size_t start = 0;
  for (size_t end ; (end = desc.installer_group.find(_('/'), start)) != String::npos ; start = end + 1) {
    if (end > start) parts.push_back(desc.installer_group.substr(start, end - start));
  }
  if (!parts.empty() && parts.front() == _("unclassified")) parts.clear(); // this is made up from the filename
  return parts;
}

static String package_label(const PackageDescription& desc) {
  return capitalize_sentence(desc.short_name.empty() ? desc.name : desc.short_name);
}

// ----------------------------------------------------------------------------- : PackageUpdateList::TreeItem

PackageUpdateList::TreeItemP PackageUpdateList::TreeItem::subGroup(const String& label, PackageGroup group) {
  FOR_EACH(c, children) {
    if (!c->package && c->group == group && c->label == label) return c;
  }
  TreeItemP item(new TreeItem);
  item->label = label;
  item->group = group;
  item->key   = key + _("/") + label;
  children.push_back(item);
  return item;
}

void PackageUpdateList::TreeItem::toItems(vector<TreeList::ItemP>& items, int level) {
  FOR_EACH(c, children) {
    c->level = level;
    items.push_back(c);
    c->toItems(items, level + 1);
  }
}

void PackageUpdateList::TreeItem::addPackages(InstallablePackages& packages) const {
  if (package) packages.push_back(package);
  FOR_EACH_CONST(c, children) c->addPackages(packages);
}

bool PackageUpdateList::compareItems(const TreeItemP& a, const TreeItemP& b) {
  if (a->group         != b->group)         return a->group < b->group;
  if (a->position_hint != b->position_hint) return a->position_hint < b->position_hint;
  return a->label.CmpNoCase(b->label) < 0;
}

String PackageUpdateList::summary(const TreeItem& item) {
  InstallablePackages all;
  item.addPackages(all);
  // for a game only the card frames are interesting
  bool only_frames = item.group == GROUP_GAME && any_of(all.begin(), all.end(), [](const InstallablePackageP& p) {
    return package_group(*p->description) == GROUP_FRAMES;
  });
  int total = 0, installed = 0, updates = 0, changes = 0;
  FOR_EACH(p, all) {
    if (p->has(PACKAGE_UPDATES))      ++updates;
    if (!p->has(PACKAGE_ACT_NOTHING)) ++changes;
    if (only_frames && package_group(*p->description) != GROUP_FRAMES) continue;
    ++total;
    if (p->has(PACKAGE_INSTALLED)) ++installed;
  }
  only_frames = only_frames && total > 1;
  String text = installed == total ? (only_frames ? _LABEL_1_("all frames installed",   String() << total)
                                                  : _LABEL_1_("all packages installed", String() << total))
              : only_frames        ? _LABEL_2_("frames installed",   String() << installed, String() << total)
                                   : _LABEL_2_("packages installed", String() << installed, String() << total);
  if      (updates == 1) text += _(", ") + _LABEL_("one update");
  else if (updates > 1)  text += _(", ") + _LABEL_1_("updates", String() << updates);
  if (changes > 0) text += _(", ") + _LABEL_1_("packages selected", String() << changes);
  return text;
}

// ----------------------------------------------------------------------------- : PackageIconRequest

const int PREVIEW_SIZE = 140;

static String preview_url(const PackageDescription& desc) {
  return settings.darkMode() && !desc.dark_icon_url.empty() ? desc.dark_icon_url : desc.icon_url;
}

/// Make an image small enough to use as preview
static Image shrink_preview(const Image& image) {
  double scale = min((double)PREVIEW_SIZE / image.GetWidth(), (double)PREVIEW_SIZE / image.GetHeight());
  if (scale >= 1) return image;
  return resample(image, max(1, (int)(image.GetWidth() * scale)), max(1, (int)(image.GetHeight() * scale)));
}

/// Retrieve the icon for a package
class PackageIconRequest : public ThumbnailRequest {
public:
  PackageIconRequest(PackageUpdateList* list, const PackageDescriptionP& description)
    : ThumbnailRequest(
      list,
      _("package_") + preview_url(*description) + _("_") + description->version.toString(),
      wxDateTime(1,wxDateTime::Jan,2000))
    , list(list), description(description), url(preview_url(*description))
  {}
  
  Image generate() override {
    wxWebRequestSync request = wxWebSessionSync::GetDefault().CreateRequest(url);
    auto const result = request.Execute();
    if (!result) return Image();
    wxInputStream* is(request.GetResponse().GetStream());
    if (!is) return Image();
    wxLogNull no_log;
    Image img(*is);
    return img.IsOk() ? shrink_preview(img) : Image();
  }
  void store(const Image& image) override {
    if (!image.Ok()) return;
    description->icon = image;
    list->no_preview.erase(description->name);
    list->icons.erase(description->name);
    list->Refresh(false);
  }
private:
  PackageUpdateList*  list;
  PackageDescriptionP description;
  String              url;
};

Image PackageUpdateList::getPreview(const InstallablePackageP& package) const {
  PackageDescription& desc = *package->description;
  if (!desc.icon.Ok() && !no_preview.count(desc.name)) {
    no_preview.insert(desc.name);
    if (starts_with(preview_url(desc), _("http"))) {
      thumbnail_thread.request(make_intrusive<PackageIconRequest>(const_cast<PackageUpdateList*>(this), package->description));
    }
  }
  return desc.icon.Ok() ? shrink_preview(desc.icon) : Image();
}

bool PackageUpdateList::checkPreviews() {
  return thumbnail_thread.done(this);
}

PackageUpdateList::Icons PackageUpdateList::makeIcons(const Image& image) {
  Image small_image = resample_preserve_aspect(image,16,16);
  Icons result;
  result.normal = Bitmap(small_image);
  saturate(small_image, -.75);
  set_alpha(small_image, 0.5);
  result.grey = Bitmap(small_image);
  return result;
}

const PackageUpdateList::Icons& PackageUpdateList::getIcons(const TreeItem& item) const {
  if (!item.package) return item.group == GROUP_LANGUAGES ? language_icons : group_icons;
  const String& name = item.package->description->name;
  auto it = icons.find(name);
  if (it != icons.end()) return it->second;
  Image image = getPreview(item.package);
  if (!image.Ok()) return package_icons;
  return icons[name] = makeIcons(image);
}

// ----------------------------------------------------------------------------- : PackageUpdateList : items

PackageUpdateList::PackageUpdateList(Window* parent, const InstallablePackages& packages, bool show_only_installable, int id)
  : TreeList(parent, id)
  , packages(packages)
  , show_only_installable(show_only_installable)
  , group_icons   (makeIcons(load_resource_image(_("installer_group"))))
  , language_icons(makeIcons(load_resource_image(_("installer_locales"))))
  , package_icons (makeIcons(load_resource_image(_("installer_package"))))
{
  item_height = max(item_height, 22);
  rebuild();
}
PackageUpdateList::~PackageUpdateList() {
  thumbnail_thread.abort(this);
}

void PackageUpdateList::setFilter(const String& new_query, PackageShow new_show) {
  if (query == new_query && show == new_show) return;
  query = new_query;
  show  = new_show;
  rebuild();
}

bool PackageUpdateList::shouldShow(const InstallablePackage& package, const String& game, const vector<QuickFilterPart>& query) const {
  if (show_only_installable && !package.installer) return false;
  if (show == SHOW_INSTALLED && !package.has(PACKAGE_INSTALLED))   return false;
  if (show == SHOW_UPDATES   && !package.has(PACKAGE_UPDATES))     return false;
  if (show == SHOW_CHANGES   &&  package.has(PACKAGE_ACT_NOTHING)) return false;
  if (query.empty()) return true;
  const PackageDescription& desc = *package.description;
  String text = game + _(" ") + desc.short_name + _(" ") + desc.full_name + _(" ") + desc.name + _(" ") + desc.installer_group;
  return all_of(query.begin(), query.end(), [&](const QuickFilterPart& part) { return part.match(_("name"), text) == part.need_match; });
}

void PackageUpdateList::initItems() {
  // remember what is selected and expanded
  TreeItem* selected = getSelectedItem();
  String selected_key = selected ? selected->key : String();
  bool selected_language = selected && selected->group == GROUP_LANGUAGES;
  if (!was_filtered) {
    FOR_EACH(i, items) {
      const TreeItem& item = static_cast<const TreeItem&>(*i);
      if (item.expanded) expanded_groups.insert(item.key);
      else               expanded_groups.erase(item.key);
    }
  }
  was_filtered = isFiltered();
  // The name of each game. Use the name in the game chooser, so it is the same everywhere
  map<String, String> games;
  for (int only_games = 1 ; only_games >= 0 ; --only_games) {
    FOR_EACH_CONST(p, packages) {
      const PackageDescription& desc = *p->description;
      if (only_games && !desc.name.EndsWith(_(".mse-game"))) continue;
      String& name = games[game_part(desc.name)];
      if (!name.empty()) continue;
      name = starter_game_name(game_part(desc.name) + _(".mse-game"));
      if (!name.empty()) continue;
      vector<String> groups = installer_groups(desc);
      if      (!groups.empty()) name = capitalize_sentence(groups.front());
      else if (only_games)      name = package_label(desc);
    }
  }
  // Add packages to the tree
  vector<QuickFilterPart> parsed_query = parse_quicksearch_query(query);
  TreeItem root;
  set<TreeItem*> has_installed;
  FOR_EACH_CONST(p, packages) {
    const PackageDescription& desc = *p->description;
    PackageGroup group = package_group(desc);
    if (group == GROUP_PROGRAM && !p->installer) continue; // there is nothing the user can do with it
    String game = games[game_part(desc.name)];
    if (game.empty()) game = _LABEL_("other games");
    if (group == GROUP_LANGUAGES || group == GROUP_PROGRAM) game = group_name(group);
    if (!shouldShow(*p, game, parsed_query)) continue;
    vector<TreeItemP> path;
    if (group == GROUP_LANGUAGES || group == GROUP_PROGRAM) {
      path.push_back(root.subGroup(game, group));
    } else {
      path.push_back(root.subGroup(game, GROUP_GAME));
      vector<String> folders = installer_groups(desc);
      if (group == GROUP_FRAMES && folders.size() > 1 && folders[1] == _("Deprecated")) {
        folders.resize(1);
        group = GROUP_OLD_FRAMES;
      }
      path.push_back(path.back()->subGroup(group_name(group), group));
      if (group == GROUP_FRAMES) {
        for (size_t i = 1 ; i < folders.size() ; ++i) {
          path.push_back(path.back()->subGroup(capitalize_sentence(folders[i]), group));
        }
      }
    }
    TreeItemP item(new TreeItem);
    item->label   = group == GROUP_LANGUAGES && !desc.full_name.empty() ? desc.full_name : package_label(desc);
    item->key     = desc.name;
    item->group   = group;
    item->package = p;
    item->position_hint = desc.position_hint;
    path.back()->children.push_back(item);
    FOR_EACH(g, path) g->position_hint = min(g->position_hint, desc.position_hint);
    if (p->installed) has_installed.insert(path.front().get());
  }
  // Sort, and turn the tree into a list
  std::function<void(TreeItem&)> sort_items = [&](TreeItem& item) {
    sort(item.children.begin(), item.children.end(), compareItems);
    FOR_EACH(c, item.children) sort_items(*c);
  };
  sort_items(root);
  // the games that are used come first
  stable_sort(root.children.begin(), root.children.end(), [&](const TreeItemP& a, const TreeItemP& b) {
    bool a_first = a->group == GROUP_GAME && has_installed.count(a.get());
    bool b_first = b->group == GROUP_GAME && has_installed.count(b.get());
    return a_first && !b_first;
  });
  items.clear();
  root.toItems(items);
  // Restore the selected and expanded items
  if (first_time && !root.children.empty() && root.children.front()->group == GROUP_GAME) {
    first_time = false;
    if (selected_language) selected_key.clear(); // it was only selected because there was nothing else yet
    FOR_EACH(c, root.children) {
      if (c->group == GROUP_GAME && (has_installed.count(c.get()) || c == root.children.front())) expanded_groups.insert(c->key);
    }
  }
  selection = items.empty() ? NOTHING : 0;
  for (size_t i = 0 ; i < items.size() ; ++i) {
    TreeItem& item = static_cast<TreeItem&>(*items[i]);
    item.expanded = !item.package && (was_filtered || expanded_groups.count(item.key));
    if (!selected_key.empty() && item.key == selected_key) selection = i;
  }
}

// ----------------------------------------------------------------------------- : PackageUpdateList : selection

InstallablePackageP PackageUpdateList::getSelectedPackage() const {
  TreeItem* item = getSelectedItem();
  return item ? item->package : InstallablePackageP();
}

InstallablePackages PackageUpdateList::getSelectedPackages() const {
  InstallablePackages selected;
  if (TreeItem* item = getSelectedItem()) item->addPackages(selected);
  return selected;
}

PackageGroup PackageUpdateList::getSelectedGroup() const {
  TreeItem* item = getSelectedItem();
  return item ? item->group : GROUP_GAME;
}

String PackageUpdateList::getSelectedName() const {
  TreeItem* item = getSelectedItem();
  return item ? item->label : String();
}

String PackageUpdateList::getSelectedGame() const {
  for (size_t i = selection ; i < items.size() ; --i) {
    if (items[i]->level == 0) return static_cast<TreeItem&>(*items[i]).label;
  }
  return String();
}

String PackageUpdateList::getSelectedSummary() const {
  TreeItem* item = getSelectedItem();
  return item ? summary(*item) : String();
}

void PackageUpdateList::onCheck(size_t item) {
  select(item);
  wxCommandEvent ev(wxEVT_CHECKLISTBOX, GetId());
  ProcessEvent(ev);
}

// ----------------------------------------------------------------------------- : PackageUpdateList : drawing

int PackageUpdateList::checkBoxWidth() const {
  return 20;
}

void PackageUpdateList::drawItem(DC& dc, size_t index, size_t column, int x, int y, bool selected) const {
  const TreeItem& item = static_cast<const TreeItem&>(*items[index]);
  Color color = wxSystemSettings::GetColour(selected ? wxSYS_COLOUR_HIGHLIGHTTEXT : wxSYS_COLOUR_WINDOWTEXT);
  // colored text, that is also readable in the selection
  auto set_color = [&](const Color& c, double amount) {
    dc.SetTextForeground(selected ? color : lerp(color, c, amount));
  };
  auto draw_text = [&](const String& text, int left) {
    int right = columnWidth(0);
    for (size_t j = 1 ; j <= column ; ++j) right += columnWidth(j);
    int width = right - left - 4;
    if (width <= 0) return;
    int text_y = y + (item_height - dc.GetCharHeight()) / 2;
    dc.DrawText(wxControl::Ellipsize(text, dc, wxELLIPSIZE_END, width), left, text_y);
  };
  const PackageAction where = is_install_local(settings.install_type) ? PACKAGE_ACT_LOCAL : PACKAGE_ACT_GLOBAL;
  const Color blue = settings.darkMode() ? Color(110,150,255) : Color(0,0,255);
  const Color green = settings.darkMode() ? Color(0,255,0) : Color(0,140,0);
  dc.SetTextForeground(color);

  if (column == 0) {
    // Check box, is or will it be installed?
    InstallablePackages all;
    item.addPackages(all);
    size_t count = count_if(all.begin(), all.end(), [](const InstallablePackageP& p) { return p->willBeInstalled(); });
    bool enabled = any_of(all.begin(), all.end(), [where](const InstallablePackageP& p) {
      if (!p->has(PACKAGE_ACT_NOTHING)) return !p->automatic;
      return p->has(PACKAGE_INSTALLED) ? p->can(PACKAGE_ACT_REMOVE | where) : p->can(PACKAGE_ACT_INSTALL);
    });
    int flags = (count == all.size() ? wxCONTROL_CHECKED : count > 0 ? wxCONTROL_UNDETERMINED : 0) | (enabled ? 0 : wxCONTROL_DISABLED);
    wxRendererNative::Get().DrawCheckBox(const_cast<PackageUpdateList*>(this), dc, wxRect(x + 1, y + (item_height - 16) / 2, 16, 16), flags);
    x += checkBoxWidth();
    // Icon and name
    const Icons& icon = getIcons(item);
    const Bitmap& bitmap = count > 0 ? icon.normal : icon.grey;
    if (bitmap.Ok()) dc.DrawBitmap(bitmap, x, y + (item_height - 16) / 2);
    draw_text(item.label, x + 20);
  } else if (column == 1 && item.package) {
    // Download size
    const InstallablePackage& package = *item.package;
    if (package.installer && package.installer->size > 0 && (!package.has(PACKAGE_INSTALLED) || package.has(PACKAGE_UPDATES))) {
      draw_text(wxFileName::GetHumanReadableSize(wxULongLong((wxULongLong_t)package.installer->size)), x + 3);
    }
  } else if (column == 2 && !item.package) {
    draw_text(summary(item), x + 3);
  } else if (column == 2) {
    // What will happen to it, or the status if nothing happens
    const InstallablePackage& package = *item.package;
    String text;
    if (package.has(PACKAGE_ACT_INSTALL)) {
      set_color(green, 0.7);
      text = package.has(PACKAGE_UPDATES)   ? _LABEL_("package will be updated")
           : package.has(PACKAGE_INSTALLED) ? _LABEL_("package will be reinstalled")
           : package.automatic              ? _LABEL_("package is needed")
           :                                  _LABEL_("package will be installed");
    } else if (package.has(PACKAGE_ACT_REMOVE)) {
      set_color(Color(255,0,0), 0.7);
      text = _LABEL_("package will be removed");
    } else if (package.has(PACKAGE_CONFLICTS)) {
      set_color(Color(255,0,0), 0.8);
      text = _LABEL_("package conflicts");
    } else if (package.has(PACKAGE_MODIFIED)) {
      set_color(Color(255,255,0), 0.5);
      text = _LABEL_("package modified");
    } else if (package.has(PACKAGE_UPDATES)) {
      set_color(blue, 0.7);
      text = _LABEL_("package updates");
    } else if (package.has(PACKAGE_INSTALLED)) {
      text = _LABEL_("package installed");
    }
    draw_text(text, x + 3);
  }
}

String PackageUpdateList::columnText(size_t column) const {
  if       (column == 0) return _LABEL_("package name");
  else if  (column == 1) return _LABEL_("package size");
  else if  (column == 2) return _LABEL_("package status");
  else                   throw InternalError(_("Unknown column"));
}

int PackageUpdateList::columnWidth(size_t column) const {
  const int char_width = GetCharWidth();
  const int size_width = 13 * char_width, status_width = 40 * char_width;
  if      (column == 1) return size_width;
  else if (column == 2) return status_width;
  else                  return GetClientSize().x - size_width - status_width;
}

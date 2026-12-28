//+----------------------------------------------------------------------------+
//| Description:  Magic Set Editor - Program to make card games                |
//| Copyright:    (C) Twan van Laarhoven and the other MSE developers          |
//| License:      GNU General Public License 2 or later (see file COPYING)     |
//+----------------------------------------------------------------------------+

// ----------------------------------------------------------------------------- : Includes

#include <util/prec.hpp>
#include <gui/control/package_list.hpp>
#include <util/io/package_manager.hpp>
#include <util/alignment.hpp>
#include <script/profiler.hpp>
#include <gui/util.hpp>

bool PackageData::contains(QuickFilterPart const& query) const {
    if (query.match(_("full_name"), package->full_name)) return true;
    if (query.match(_("short_name"), package->short_name)) return true;
    return false;
}

// ----------------------------------------------------------------------------- : PackageList

PackageList::PackageList(Window* parent, int id, int direction, bool always_focused)
  : GalleryList(parent, id, direction, always_focused)
{
  item_size = subcolumns[0].size = wxSize(130, 150);
  SetThemeEnabled(true);
}

size_t PackageList::itemCount() const {
  return filtered_packages.size();
}

void PackageList::drawItem(DC& dc, int x, int y, size_t item) {
  dc.SetClippingRegion(x+1, y+2, item_size.x-2, item_size.y-2);
  PackageDataP& d = filtered_packages.at(item);
  // draw image
  if (d->image.Ok()) {
    dc.DrawBitmap(d->image, x + int(align_delta_x(ALIGN_CENTER, item_size.x, d->image.GetWidth())), y + 3, true);
  }
  // draw names
  wxFont font = wxFont(11,wxFONTFAMILY_SWISS,wxFONTSTYLE_NORMAL,wxFONTWEIGHT_BOLD,false,_("Arial"));
  bool fits = drawName(dc, font, 9, capitalize(d->package->short_name), x, y + 110);
  font.SetPointSize(9);
  font.SetWeight(wxFONTWEIGHT_NORMAL);
  fits &= drawName(dc, font, 7, d->package->full_name, x, y + 130);
  if (fits) shortened_names.erase(d->package.get());
  else      shortened_names.insert(d->package.get());
  dc.DestroyClippingRegion();
}

bool PackageList::drawName(DC& dc, wxFont font, int min_font_size, const String& text, int x, int y) {
  const int max_width = item_size.x - 4;
  dc.SetFont(font);
  wxSize size = dc.GetTextExtent(text);
  int bottom = y + size.y;
  while (dc.GetTextExtent(text).x > max_width && font.GetPointSize() > min_font_size) {
    font.SetPointSize(font.GetPointSize() - 1);
    dc.SetFont(font);
  }
  String shown = wxControl::Ellipsize(text, dc, wxELLIPSIZE_END, max_width);
  size = dc.GetTextExtent(shown);
  dc.DrawText(shown, x + (item_size.x - size.x) / 2, bottom - size.y);
  return shown == text;
}

void PackageList::onMotion(wxMouseEvent& ev) {
  ev.Skip();
  size_t item = findItem(ev);
  if (item == tooltip_item) return;
  tooltip_item = item;
  UnsetToolTip();
  if (item >= itemCount()) return;
  const PackagedP& package = filtered_packages[item]->package;
  if (!shortened_names.count(package.get())) return;
  SetToolTip(capitalize(package->short_name) + (package->full_name.empty() ? _("") : _("\n")) + package->full_name);
}

void PackageList::onSize(wxSizeEvent& ev) {
  // as many items next to each other as fit
  if (direction == wxVERTICAL) column_count = max(1, (GetClientSize().x - MARGIN) / (item_size.x + SPACING));
  ev.Skip();
}

struct PackageList::ComparePackagePosHint {
  bool operator () (const PackageData& a, const PackageData& b) {
    // use position_hints to determine order
    if (a.package->position_hint < b.package->position_hint) return true;
    if (a.package->position_hint > b.package->position_hint) return false;
    // ensure a deterministic order: use the names
    return a.package->name() < b.package->name();
  }
};

void PackageList::showData(const String& pattern) {
  // clear
  packages.clear();
  filtered_packages.clear();
  filter.reset();
  
  // find matching packages
  vector<PackagedP> matching;
  {
    PROFILER(_("find matching packages"));
    package_manager.findMatching(pattern, matching);
  }
  FOR_EACH(p, matching) {
    // open image
    PROFILER(_("load package image"));
    auto stream = p->openIconFile();
    Image img;
    Bitmap bmp;
    if (stream && image_load_file(img, *stream)) {
      bmp = Bitmap(img);
      if (bmp.GetWidth() > 150 || bmp.GetHeight() > 150) {
        queue_message(MESSAGE_WARNING, _ERROR_1_("icon too large", p->relativeFilename()));
      }
    }
    // add to list
    packages.push_back(PackageData(p, bmp));
  }
  // sort list
  sort(packages.begin(), packages.end(), ComparePackagePosHint());

  // update list
  applyFilter();
  update();
}

void PackageList::clear() {
  packages.clear();
  filtered_packages.clear();
  filter.reset();
  update();
}

void PackageList::select(const String& name, bool send_event) {
  for (vector<PackageDataP>::const_iterator it = filtered_packages.begin() ; it != filtered_packages.end() ; ++it) {
    if (it->get()->package->name() == name) {
      GalleryList::select(it - filtered_packages.begin(), 0, false);
      if (send_event) {
        sendEvent(EVENT_GALLERY_SELECT);
      }
      return;
    }
  }
  subcolumns[0].selection = NO_SELECTION;
  update();
  return;
}

void PackageList::selectFirst() {
  if (!filtered_packages.empty()) select(filtered_packages.front()->package->name());
}

int PackageList::requiredWidth() const {
  return (item_size.x + SPACING) * (int)itemCount();
}

void PackageList::setFilter(const PackageDataFilterP& filter) {
    this->filter = filter;
    applyFilter();
    update();
}

void PackageList::applyFilter() {
    tooltip_item = NO_SELECTION;
    UnsetToolTip();
    this->filtered_packages.clear();

    FOR_EACH(p, packages) {
        if (!filter || filter->keep(p)) {
            filtered_packages.push_back(make_intrusive<PackageData>(p));
        }
    }
}

BEGIN_EVENT_TABLE(PackageList, GalleryList)
  EVT_MOTION         (PackageList::onMotion)
  EVT_SIZE           (PackageList::onSize)
END_EVENT_TABLE  ()

//+----------------------------------------------------------------------------+
//| Description:  Magic Set Editor - Program to make card games                |
//| Copyright:    (C) Twan van Laarhoven and the other MSE developers          |
//| License:      GNU General Public License 2 or later (see file COPYING)     |
//+----------------------------------------------------------------------------+

// ----------------------------------------------------------------------------- : Includes

#include <util/prec.hpp>
#include <gui/official_symbol_window.hpp>
#include <data/format/image_to_symbol.hpp>
#include <gui/util.hpp>
#include <gui/web_requests.hpp>
#include <util/error.hpp>
#include <wx/imaglist.h>
#include <wx/listctrl.h>

const int SYMBOL_SIZE = 24;
const int REQUEST_SETS = 0;
const int REQUEST_SYMBOLS = 1; // and the slots after it
const int SYMBOL_REQUEST_COUNT = 6;

/// These don't change often, so keep them until the program is closed
static vector<MagicSet> known_sets;
static map<String, std::string> known_symbols; ///< Svg files by url, empty if there was a problem

// ----------------------------------------------------------------------------- : MagicSetList

class MagicSetList : public wxListView {
public:
  MagicSetList(Window* parent, const std::function<void()>& on_missing)
    : wxListView(parent, wxID_ANY, wxDefaultPosition, wxSize(520, 400), wxLC_REPORT | wxLC_VIRTUAL | wxLC_SINGLE_SEL)
    , on_missing(on_missing) {
    images = new wxImageList(SYMBOL_SIZE, SYMBOL_SIZE);
    Image empty(SYMBOL_SIZE, SYMBOL_SIZE);
    empty.InitAlpha();
    set_alpha(empty, 0);
    images->Add(empty); // so the names are always in the same place
    AssignImageList(images, wxIMAGE_LIST_SMALL);
    AppendColumn(_LABEL_("magic set name"), wxLIST_FORMAT_LEFT, 360);
    AppendColumn(_LABEL_("magic set code"), wxLIST_FORMAT_LEFT, 70);
    AppendColumn(_LABEL_("magic set year"), wxLIST_FORMAT_LEFT, 60);
  }

  void setItems(const vector<size_t>& new_items) {
    items = new_items;
    SetItemCount((long)items.size());
    if (!items.empty()) {
      Select(0);
      Focus(0);
    }
    Refresh(false);
  }

  /// The set in a row, or the selected one
  const MagicSet* getSet(long row) const {
    return row >= 0 && row < (long)items.size() ? &known_sets[items[row]] : nullptr;
  }
  const MagicSet* getSelected() const { return getSet(GetFirstSelected()); }

protected:
  wxString OnGetItemText(long row, long column) const override {
    const MagicSet* set = getSet(row);
    if (!set) return wxString();
    return column == 0 ? set->name : column == 1 ? set->code : set->year;
  }

  int OnGetItemColumnImage(long row, long column) const override {
    if (column != 0) return -1;
    const MagicSet* set = getSet(row);
    if (!set) return 0;
    auto known = image_ids.find(set->symbol_url);
    if (known != image_ids.end()) return known->second;
    auto svg = known_symbols.find(set->symbol_url);
    if (svg == known_symbols.end()) {
      on_missing();
      return 0;
    }
    const int id = addImage(svg->second);
    if (id != 0) image_ids[set->symbol_url] = id; // a missing symbol can still be downloaded later
    return id;
  }
  int OnGetItemImage(long row) const override { return OnGetItemColumnImage(row, 0); }

private:
  std::function<void()> on_missing; ///< Called when a symbol is visible that is not downloaded
  vector<size_t> items;             ///< Indices in known_sets
  wxImageList* images;
  mutable map<String, int> image_ids; ///< Position in images, by url

  int addImage(const std::string& svg) const {
    Image image = svg_to_image(svg, wxSize(SYMBOL_SIZE - 4, SYMBOL_SIZE - 4));
    if (!image.IsOk() || !image.HasAlpha()) return 0;
    image = trim_symbol_picture(image); // to put it in the middle
    // the symbols are black, that isn't visible in a dark list
    const wxColour color = GetTextColour();
    for (int y = 0; y < image.GetHeight(); ++y) {
      for (int x = 0; x < image.GetWidth(); ++x) image.SetRGB(x, y, color.Red(), color.Green(), color.Blue());
    }
    image.Resize(wxSize(SYMBOL_SIZE, SYMBOL_SIZE), wxPoint((SYMBOL_SIZE - image.GetWidth()) / 2, (SYMBOL_SIZE - image.GetHeight()) / 2));
    return images->Add(image);
  }
};

// ----------------------------------------------------------------------------- : OfficialSymbolWindow

OfficialSymbolWindow::OfficialSymbolWindow(Window* parent)
  : wxDialog(parent, wxID_ANY, _TITLE_("official symbol"), wxDefaultPosition, wxDefaultSize, wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER)
  , requests(new WebRequests(REQUEST_SYMBOLS + SYMBOL_REQUEST_COUNT)) {
  // init controls
  search = new wxTextCtrl(this, wxID_ANY, String(), wxDefaultPosition, wxDefaultSize, wxTE_PROCESS_ENTER);
  search->SetHint(_LABEL_("magic set search hint"));
  list = new MagicSetList(this, [this] { CallAfter(&OfficialSymbolWindow::loadSymbols); });
  status = new wxStaticText(this, wxID_ANY, String(), wxDefaultPosition, wxDefaultSize, wxST_NO_AUTORESIZE | wxST_ELLIPSIZE_END);
  ok = new wxButton(this, wxID_OK, _BUTTON_("use official symbol"));
  ok->SetDefault();
  // init sizer
  wxSizer* s = new wxBoxSizer(wxVERTICAL);
  s->Add(search, 0, wxEXPAND | wxALL, 12);
  s->Add(list, 1, wxEXPAND | wxLEFT | wxRIGHT, 12);
  wxSizer* s2 = new wxBoxSizer(wxHORIZONTAL);
  s2->Add(status, 1, wxALIGN_CENTER_VERTICAL | wxRIGHT, 8);
  s2->Add(new wxButton(this, wxID_CANCEL), 0, wxRIGHT, 8);
  s2->Add(ok, 0);
  s->Add(s2, 0, wxEXPAND | wxALL, 12);
  SetSizerAndFit(s);
  CentreOnParent();
  // events
  search->Bind(wxEVT_TEXT, [this](wxCommandEvent&) { updateList(); });
  search->Bind(wxEVT_TEXT_ENTER, [this](wxCommandEvent&) { accept(); });
  search->Bind(wxEVT_KEY_DOWN, [this](wxKeyEvent& ev) {
    const int page = max(1, list->GetCountPerPage() - 1);
    switch (ev.GetKeyCode()) {
      case WXK_DOWN:     moveSelection(1); break;
      case WXK_UP:       moveSelection(-1); break;
      case WXK_PAGEDOWN: moveSelection(page); break;
      case WXK_PAGEUP:   moveSelection(-page); break;
      default:           ev.Skip();
    }
  });
  list->Bind(wxEVT_LIST_ITEM_ACTIVATED, [this](wxListEvent&) { accept(); });
  list->Bind(wxEVT_LIST_ITEM_SELECTED, [this](wxListEvent&) { accept_when_loaded = false; });
  ok->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { accept(); });
  updateList();
  if (known_sets.empty()) loadSets();
  search->SetFocus();
}

OfficialSymbolWindow::~OfficialSymbolWindow() {
  requests->close();
}

Image OfficialSymbolWindow::getImage() const {
  const MagicSet* set = list->getSelected();
  auto svg = set ? known_symbols.find(set->symbol_url) : known_symbols.end();
  return svg == known_symbols.end() ? Image() : svg_to_image(svg->second, wxSize(512, 512));
}

// ----------------------------------------------------------------------------- : OfficialSymbolWindow : downloading

void OfficialSymbolWindow::loadSets() {
  status->SetLabel(_LABEL_("magic sets loading"));
  requests->get(REQUEST_SETS, magic_sets_url(), [this](int http_status, const std::string& answer) {
    try {
      if (http_status == 200) known_sets = parse_magic_sets(answer);
    } catch (const Error&) {} // reported below
    if (known_sets.empty()) status->SetLabel(_LABEL_("magic sets failed"));
    else updateList();
  });
}

void OfficialSymbolWindow::loadSymbols() {
  // the selected one is the most important
  vector<const MagicSet*> wanted = {list->getSelected()};
  const long top = list->GetTopItem(), bottom = top + list->GetCountPerPage();
  for (long row = top; row <= bottom; ++row) wanted.push_back(list->getSet(row));
  int slot = REQUEST_SYMBOLS;
  FOR_EACH_CONST(set, wanted) {
    if (!set || known_symbols.count(set->symbol_url)) continue;
    const String url = set->symbol_url;
    if (!loading.insert(url).second) continue;
    while (slot < REQUEST_SYMBOLS + SYMBOL_REQUEST_COUNT && requests->isBusy(slot)) ++slot;
    if (slot == REQUEST_SYMBOLS + SYMBOL_REQUEST_COUNT) {
      loading.erase(url);
      return; // continues when one of them is done
    }
    requests->get(slot, url, [this, url](int http_status, const std::string& contents) {
      loading.erase(url);
      known_symbols[url] = http_status == 200 ? contents : std::string();
      list->Refresh(false);
      if (accept_when_loaded) accept();
      loadSymbols();
    }, _("image/*"));
  }
}

// ----------------------------------------------------------------------------- : OfficialSymbolWindow : choosing

void OfficialSymbolWindow::updateList() {
  accept_when_loaded = false;
  const vector<size_t> found = find_magic_sets(known_sets, search->GetValue());
  list->setItems(found);
  ok->Enable(!found.empty());
  if (!known_sets.empty()) status->SetLabel(found.empty() ? _LABEL_("magic sets none") : String());
}

void OfficialSymbolWindow::moveSelection(int by) {
  const long count = list->GetItemCount();
  if (count == 0) return;
  const long row = max(0L, min(count - 1, list->GetFirstSelected() + by));
  list->Select(row);
  list->Focus(row);
}

void OfficialSymbolWindow::accept() {
  const MagicSet* set = list->getSelected();
  if (!set) return;
  auto svg = known_symbols.find(set->symbol_url);
  if (svg == known_symbols.end()) {
    status->SetLabel(_LABEL_("magic set symbol loading"));
    accept_when_loaded = true;
    loadSymbols();
  } else if (getImage().IsOk()) {
    EndModal(wxID_OK);
  } else {
    known_symbols.erase(svg); // so it can be tried again
    accept_when_loaded = false;
    status->SetLabel(_LABEL_("magic set symbol failed"));
  }
}

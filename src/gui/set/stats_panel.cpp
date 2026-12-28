//+----------------------------------------------------------------------------+
//| Description:  Magic Set Editor - Program to make card games                |
//| Copyright:    (C) Twan van Laarhoven and the other MSE developers          |
//| License:      GNU General Public License 2 or later (see file COPYING)     |
//+----------------------------------------------------------------------------+

// ----------------------------------------------------------------------------- : Includes

#include <util/prec.hpp>
#include <gui/set/stats_panel.hpp>
#include <gui/control/graph.hpp>
#include <gui/control/gallery_list.hpp>
#include <gui/control/filtered_card_list.hpp>
#include <gui/util.hpp>
#include <data/game.hpp>
#include <data/statistics.hpp>
#include <data/action/value.hpp>
#include <util/window_id.hpp>
#include <util/alignment.hpp>
#include <util/tagged_string.hpp>
#include <gfx/gfx.hpp>
#include <wx/splitter.h>

// ----------------------------------------------------------------------------- : StatCategoryList

/// A list of fields of which the statistics can be shown
class StatDimensionList : public GalleryList {
public:
  StatDimensionList(Window* parent, int id, bool show_empty, int dimension_count = 3)
    : GalleryList(parent, id, wxVERTICAL, false)
    , dimension_count(dimension_count)
    , prefered_dimension_count(dimension_count)
    , show_empty(show_empty)
  {
    subcolumns[0].size = wxSize(NAME_COLUMN_WIDTH, COLUMN_HEIGHT);
    if (dimension_count > 0) {
      subcolumns[0].selection  = NO_SELECTION;
      subcolumns[0].can_select = false;
      active_subcolumn = 1;
    }
    // additional columns
    SubColumn col;
    col.selection = show_empty ? NO_SELECTION : 0;
    col.can_select = true;
    col.offset.x = subcolumns[0].size.x + SPACING;
    col.size = wxSize(DIMENSION_COLUMN_WIDTH, COLUMN_HEIGHT);
    for (int i = 0 ; i < dimension_count ; ++i) {
      subcolumns.push_back(col);
      col.offset.x += col.size.x + SPACING;
    }
    // total
    item_size = wxSize(col.offset.x - SPACING, COLUMN_HEIGHT);
  }
  
  void show(const GameP&);
  
  /// The selected category
  StatsDimensionP getSelection(size_t subcol=(size_t)-1) {
    size_t sel = subcolumns[subcol+1].selection - show_empty;
    if (sel >= itemCount()) return StatsDimensionP();
    else                    return dimensions.at(sel);
  }
  
  /// The number of dimensions shown
  const int dimension_count;
  size_t prefered_dimension_count;
  
  void restrictDimensions(size_t dims) {
    prefered_dimension_count = dims;
    active_subcolumn = min(active_subcolumn, dims);
    RefreshSelection();
  }
  
protected:
  size_t itemCount() const override;
  void drawItem(DC& dc, int x, int y, size_t item) override;
  
  double subcolumnActivity(size_t col) const override {
    return col-1 >= prefered_dimension_count ? 0.2 : 0.7;
  }
  
  void onSelect(size_t item, size_t old_col, bool& changes) override {
    // swap selection with another subcolumn?
    for (size_t j = 1 ; j < subcolumns.size() ; ++j) {
      if (j != active_subcolumn && subcolumns[j].selection == item &&
                                   subcolumns[active_subcolumn].selection != item) {
        subcolumns[j].selection = subcolumns[active_subcolumn].selection;
        changes = true;
        break;
      }
    }
    // update prefered dimension count?
    if (active_subcolumn > prefered_dimension_count) {
      prefered_dimension_count = active_subcolumn;
      changes = true;
      RefreshSelection();
    }
    // decrease dimension count? (toggle last dimension)
    if (!changes && old_col == active_subcolumn) {
      if (active_subcolumn == prefered_dimension_count && prefered_dimension_count > 1) {
        prefered_dimension_count -= 1;
        selectSubColumn(prefered_dimension_count);
        changes = true;
      } else if (active_subcolumn != prefered_dimension_count) {
        active_subcolumn = prefered_dimension_count = active_subcolumn;
        RefreshSelection();
        changes = true;
      }
    }
  }
  
private:
  GameP game;
  bool show_empty;
  vector<StatsDimensionP> dimensions; ///< Dimensions, sorted by position_hint

  static const int NAME_COLUMN_WIDTH = 210; ///< At least
  static const int DIMENSION_COLUMN_WIDTH = 18;
  static const int COLUMN_HEIGHT = 23;
  static const int NAME_LEFT = 28; ///< Room for the icon
  
  /// Make the column with the names wide enough
  void updateNameWidth();

  DECLARE_EVENT_TABLE();

  void onMotion(wxMouseEvent& ev) {
    size_t item = findItem(ev);
    wxFrame* frame = dynamic_cast<wxFrame*>(wxGetTopLevelParent(this));
    if (frame && item < dimensions.size()) {
      frame->SetStatusText(dimensions[item]->description.get());
    }
  }
  void onMouseLeave(wxMouseEvent& ev) {
    wxFrame* frame = dynamic_cast<wxFrame*>(wxGetTopLevelParent(this));
    if (frame) frame->SetStatusText(String());
  }
};

struct ComparePositionHint2{
  inline bool operator () (const StatsDimensionP& a, const StatsDimensionP& b) {
    return a->position_hint < b->position_hint;
  }
};

void StatDimensionList::show(const GameP& game) {
  this->game = game;
  dimensions = game->statistics_dimensions;
  stable_sort(dimensions.begin(), dimensions.end(), ComparePositionHint2());
  updateNameWidth();
  update();
  // select first item
  if (dimension_count > 0) {
    for (int j = 0 ; j < dimension_count ; ++j) {
      subcolumns[j+1].selection = itemCount() > 0 ? 0 : NO_SELECTION;
    }
    prefered_dimension_count = 1;
  } else {
    subcolumns[0].selection = itemCount() > 0 ? 0 : NO_SELECTION;
  }
}

void StatDimensionList::updateNameWidth() {
  int width = NAME_COLUMN_WIDTH;
  FOR_EACH(dim, dimensions) {
    width = max(width, NAME_LEFT + GetTextExtent(capitalize(dim->name)).x + 8);
  }
  const int change = width - subcolumns[0].size.x;
  subcolumns[0].size.x = width;
  for (size_t j = 1 ; j < subcolumns.size() ; ++j) subcolumns[j].offset.x += change;
  item_size.x += change;
}

size_t StatDimensionList::itemCount() const {
  return dimensions.size() + show_empty;
}

void StatDimensionList::drawItem(DC& dc, int x, int y, size_t item) {
  if (show_empty && item == 0) {
    RealRect rect(RealPoint(x + NAME_LEFT, y), RealSize(item_size.x - NAME_LEFT - 6, item_size.y));
    String str = _("None");
    dc.SetFont(*wxNORMAL_FONT);
    int w, h;
    dc.GetTextExtent(str, &w, &h);
    RealSize size = RealSize(w,h);
    RealPoint pos = align_in_rect(ALIGN_MIDDLE_LEFT, size, rect);
    dc.DrawText(str, (int)pos.x, (int)pos.y);
    return;
  }
  StatsDimension& dim = *dimensions.at(item - show_empty);
  // draw icon
  if(!dim.icon.Ok()) {
    String filename = dim.icon_filename;
    if (settings.darkMode() && !dim.dark_icon_filename.empty()) {
      filename = dim.dark_icon_filename;
    }
    if (!filename.empty()) {
      auto file = game->openIn(filename);
      Image img(*file);
      if (img.HasMask()) img.InitAlpha(); // we can't handle masks
      Image resampled(21, 21);
      resample_preserve_aspect(img, resampled);
      if (img.Ok()) dim.icon = Bitmap(resampled);
    }
  }
  if (dim.icon.Ok()) {
    dc.DrawBitmap(dim.icon, x+1, y+1);
  }
  // draw name
  RealRect rect(RealPoint(x + NAME_LEFT, y), RealSize(item_size.x - NAME_LEFT - 6, item_size.y));
  String str = capitalize(dim.name);
  dc.SetFont(*wxNORMAL_FONT);
  int w, h;
  dc.GetTextExtent(str, &w, &h);
  RealSize size = RealSize(w,h);
  RealPoint pos = align_in_rect(ALIGN_MIDDLE_LEFT, size, rect);
  dc.DrawText(str, (int)pos.x, (int)pos.y);
  // draw selection icon
  for (size_t j = 1 ; j <= (size_t)dimension_count ; ++j) {
    bool prefered = j <= prefered_dimension_count;
    if (isSelected(item,j)) {
      // TODO: different icons for different dimensions
      /*
      */
      int cx = x + subcolumns[j].offset.x + subcolumns[j].size.x/2;
      int cy = y + subcolumns[j].offset.y + subcolumns[j].size.y/2;
      dc.SetPen(*wxTRANSPARENT_PEN);
      dc.SetBrush(prefered ? Color(wxSystemSettings::GetColour(wxSYS_COLOUR_WINDOWTEXT))
                           : lerp(wxSystemSettings::GetColour(wxSYS_COLOUR_WINDOWTEXT),wxSystemSettings::GetColour(wxSYS_COLOUR_WINDOW),0.5));
      dc.DrawCircle(cx,cy,6);
    }
  }
}

// ----------------------------------------------------------------------------- : StatsPanel

StatsPanel::StatsPanel(Window* parent, int id)
  : SetWindowPanel(parent, id)
  , menuGraph(nullptr)
  , up_to_date(true), active(false)
{
  // delayed initialization by initControls()
}

void StatsPanel::initControls() {
  // init controls
  wxSplitterWindow* splitter;
    dimensions = new StatDimensionList(this, ID_FIELD_LIST, false, 3);
  splitter   = new wxSplitterWindow(this, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxTAB_TRAVERSAL);
  graph      = new GraphControl    (splitter, wxID_ANY);
  card_list  = new FilteredCardList(splitter, wxID_ANY);
  // init splitter
  splitter->SetMinimumPaneSize(100);
  splitter->SetSashGravity(0.6);
  splitter->SplitHorizontally(graph, card_list, -170);
  // init sizer
  wxSizer* s = new wxBoxSizer(wxHORIZONTAL);
  s->Add(dimensions, 0, wxEXPAND | wxRIGHT, 6);
  s->Add(splitter,   1, wxEXPAND);
  SetSizer(s);
  s->SetSizeHints(this);
  
  // init menu
  menuGraph = new wxMenu();
    add_menu_item_tr(menuGraph, ID_GRAPH_PIE,         "graph_pie",         "pie",         wxITEM_CHECK);
    add_menu_item_tr(menuGraph, ID_GRAPH_BAR,         "graph_bar",         "bar",         wxITEM_CHECK);
    add_menu_item_tr(menuGraph, ID_GRAPH_STACK,       "graph_stack",       "stack",       wxITEM_CHECK);
    add_menu_item_tr(menuGraph, ID_GRAPH_SCATTER,     "graph_scatter",     "scatter",     wxITEM_CHECK);
    add_menu_item_tr(menuGraph, ID_GRAPH_SCATTER_PIE, "graph_scatter_pie", "scatter pie", wxITEM_CHECK);
}

StatsPanel::~StatsPanel() {
  delete menuGraph;
}

void StatsPanel::onChangeSet() {
  if (!isInitialized()) return;
  card_list->setSet(set);
    dimensions->show(set->game);
  Layout(); // the width of the list depends on the game
  card = CardP();
  onChange();
}

void StatsPanel::onAction(const Action& action, bool undone) {
  if (!isInitialized()) return;
  TYPE_CASE_(action, ScriptValueEvent) {
    // ignore style only stuff
  } else {
    onChange();
  }
}

void StatsPanel::initUI   (wxToolBar* tb, wxMenuBar* mb) {
  // Controls
  if (!isInitialized()) {
    wxBusyCursor busy;
    initControls();
    CardP cur_card = card;
    onChangeSet();
    selectCard(cur_card);
  }
  // we are active
  active = true;
  if (!up_to_date) showCategory();
  // Toolbar
    add_tool_tr(tb, ID_GRAPH_PIE, "graph_pie", "pie");
    add_tool_tr(tb, ID_GRAPH_BAR, "graph_bar", "bar");
    add_tool_tr(tb, ID_GRAPH_STACK, "graph_stack", "stack");
    add_tool_tr(tb, ID_GRAPH_SCATTER, "graph_scatter", "scatter");
    add_tool_tr(tb, ID_GRAPH_SCATTER_PIE, "graph_scatter_pie", "scatter_pie");
    tb->Realize();
    // Menu
    mb->Insert(2, menuGraph, _MENU_("graph"));
}
void StatsPanel::destroyUI(wxToolBar* tb, wxMenuBar* mb) {
  active = false;
    // Menus
    mb->Remove(2);
}

void StatsPanel::onUpdateUI(wxUpdateUIEvent& ev) {
  if (!isInitialized()) return;
  switch (ev.GetId()) {
    case ID_GRAPH_PIE: case ID_GRAPH_BAR: case ID_GRAPH_STACK: case ID_GRAPH_SCATTER: case ID_GRAPH_SCATTER_PIE: {
      GraphType type = (GraphType)(ev.GetId() - ID_GRAPH_PIE);
      ev.Check(graph->getLayout() == type);
      break;
    }
  }
}

void StatsPanel::onCommand(int id) {
  if (!isInitialized()) return;
  switch (id) {
    case ID_FIELD_LIST: {
      onChange();
      break;
    }
    case ID_GRAPH_PIE: case ID_GRAPH_BAR: case ID_GRAPH_STACK: case ID_GRAPH_SCATTER: case ID_GRAPH_SCATTER_PIE: {
      GraphType type = (GraphType)(id - ID_GRAPH_PIE);
      showLayout(type);
      break;
    }
  }
}

// ----------------------------------------------------------------------------- : Updating graph

void StatsPanel::onChange() {
  if (active) {
    showCategory();
  } else {
    up_to_date = false; // update later
  }
}

void StatsPanel::showCategory(const GraphType* prefer_layout) {
  up_to_date = true;
  // find dimensions and layout
    // dimensions
    vector<StatsDimensionP> dims;
      for (size_t i = 0 ; i < dimensions->prefered_dimension_count ; ++i) {
        StatsDimensionP dim = dimensions->getSelection(i);
        if (dim) dims.push_back(dim);
      }
    // layout
    GraphType layout = prefer_layout ? *prefer_layout : graph->getLayout();
    if (dimensionality(layout) != dims.size()) {
      // we must switch to another layout
      layout = dims.size() == 1 ? GRAPH_TYPE_BAR
             : dims.size() == 2 ? (layout == GRAPH_TYPE_SCATTER_PIE || dims[1]->numeric
                                    ? GRAPH_TYPE_SCATTER : GRAPH_TYPE_STACK)
             :                    GRAPH_TYPE_SCATTER_PIE;
    }
  // create axes
  GraphDataPre d;
  FOR_EACH(dim, dims) {
    d.axes.push_back(make_intrusive<GraphAxis>(
      dim->name,
      dim->colors.empty() ? AUTO_COLOR_EVEN : AUTO_COLOR_NO,
      dim->numeric,
      dim->bin_size,
      &dim->colors,
      dim->groups.empty() ? nullptr : &dim->groups
      )
    );
  }
  // find global_script values
  vector<ScriptValueP> global_values;
  Context& global_ctx = set->getContext();
  ScriptValueP global_ctx_value = global_ctx.getVariableOpt("global_value");
  for (size_t d = 0 ; d < dims.size() ; ++d) {
    auto& dim = dims[d];
    try {
      ScriptValueP global_value = dim->global_script.invoke(global_ctx);
      global_values.push_back(global_value);
    } catch (ScriptError const& e) {
      handle_error(ScriptError(e.what() + _("\n  in global script for statistics dimension '") + dim->name + _("'")));
      global_values.push_back(script_nil);
    }
  }
  // find script values for each card
  for (size_t i = 0 ; i < set->cards.size() ; ++i) {
    Context& ctx = set->getContext(set->cards[i]);
    GraphElementP e = make_intrusive<GraphElement>(i);
    bool show = true;
    for (size_t d = 0 ; d < dims.size() ; ++d) {
      auto& dim = dims[d];
      ctx.setVariable("global_value", global_values[d]);
      try {
        String value = untag(dim->script.invoke(ctx)->toString());
        e->values.push_back(value);
        if (value.empty() && !dim->show_empty) {
          // don't show this element
          show = false;
          break;
        }
      } catch (ScriptError const& e) {
        handle_error(ScriptError(e.what() + _("\n  in script for statistics dimension '") + dim->name + _("'")));
        show = false;
        break;
      }
    }
    if (show) {
      assert(e->values.size() == dims.size());
      d.elements.push_back(e);
    }
  }
  // restore old global value if any
  if (global_ctx_value) global_ctx.setVariable("global_value", global_ctx_value);
  // split lists
  size_t dim_id = 0;
  FOR_EACH(dim, dims) {
    if (dim->split_list) d.splitList(dim_id);
    ++dim_id;
  }
  // update graph and card list
  graph->setLayout(layout, true);
  graph->setData(d);
  filterCards();
}
void StatsPanel::showLayout(GraphType layout) {
    // make sure we have the right number of data dimensions
    if (dimensions->prefered_dimension_count != dimensionality(layout)) {
      dimensions->restrictDimensions(dimensionality(layout));
      showCategory(&layout); // full update
      return;
    }
  graph->setLayout(layout);
  graph->Refresh(false);
}

void StatsPanel::onGraphSelect(wxCommandEvent&) {
  filterCards();
}

// ----------------------------------------------------------------------------- : Filtering card list

class StatsFilter : public Filter<Card> {
public:
  StatsFilter(GraphData& data, const vector<int> match) {
    data.indices(match, indices);
  }
  void getItems(const vector<CardP>& cards, vector<VoidP>& out) const override {
    FOR_EACH_CONST(idx, indices) {
      out.push_back(cards.at(idx));
    }
  }
  
  vector<size_t> indices; ///< Indices of cards to select
};

void StatsPanel::filterCards() {
  vector<int> selection = graph->getSelectionIndices();
  // all cards until you click on something in the graph
  if (selection.empty()) selection.assign(graph->getData()->axes.size(), -1);
  intrusive_ptr<StatsFilter> filter(new StatsFilter(*graph->getData(), selection));
  card_list->setFilter(filter);
}

// ----------------------------------------------------------------------------- : Events

BEGIN_EVENT_TABLE(StatsPanel, wxPanel)
  EVT_GRAPH_SELECT(wxID_ANY, StatsPanel::onGraphSelect)
END_EVENT_TABLE()

BEGIN_EVENT_TABLE(StatDimensionList, GalleryList)
  EVT_MOTION(StatDimensionList::onMotion)
  EVT_LEAVE_WINDOW(StatDimensionList::onMouseLeave)
END_EVENT_TABLE()

// ----------------------------------------------------------------------------- : Selection

CardP StatsPanel::selectedCard() const {
  if (!isInitialized()) return CardP();
  return card_list->getCard();
}
void StatsPanel::selectCard(const CardP& card) {
  this->card = card;
  if (!isInitialized()) return;
  card_list->setCard(card);
  
}

void StatsPanel::getCardLists(vector<CardListBase*>& out) {
  if (isInitialized()) out.push_back(card_list);
}

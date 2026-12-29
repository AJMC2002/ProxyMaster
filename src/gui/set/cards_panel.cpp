//+----------------------------------------------------------------------------+
//| Description:  Magic Set Editor - Program to make card games                |
//| Copyright:    (C) Twan van Laarhoven and the other MSE developers          |
//| License:      GNU General Public License 2 or later (see file COPYING)     |
//+----------------------------------------------------------------------------+

// ----------------------------------------------------------------------------- : Includes

#include <util/prec.hpp>
#include <gui/set/cards_panel.hpp>
#include <gui/control/image_card_list.hpp>
#include <gui/control/card_back_panel.hpp>
#include <gui/control/card_editor.hpp>
#include <gui/control/card_look_editor.hpp>
#include <gui/control/text_ctrl.hpp>
#include <gui/control/filter_ctrl.hpp>
#include <gui/about_window.hpp> // for HoverButton
#include <gui/add_cards.hpp>
#include <gui/set_symbol_window.hpp>
#include <gui/util.hpp>
#include <data/set.hpp>
#include <data/game.hpp>
#include <data/card.hpp>
#include <data/add_cards_script.hpp>
#include <data/action/set.hpp>
#include <data/field/symbol.hpp>
#include <data/field/text.hpp>
#include <data/stylesheet.hpp>
#include <data/settings.hpp>
#include <util/find_replace.hpp>
#include <util/tagged_string.hpp>
#include <util/window_id.hpp>
#include <wx/splitter.h>
#include <wx/gbsizer.h>
#include <wx/scrolwin.h>
#include <wx/settings.h>

// ----------------------------------------------------------------------------- : CardsPanel

CardsPanel::CardsPanel(Window* parent, int id)
  : SetWindowPanel(parent, id)
{
  // init controls
  editor_scroller = new wxScrolledWindow(this, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxVSCROLL | wxBORDER_NONE);
  editor_scroller->SetScrollRate(0, 12);
  editor          = new CardEditor(editor_scroller, ID_EDITOR);
  focused_editor  = editor;
  link_scroller   = new wxScrolledWindow(this, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxVSCROLL | wxBORDER_NONE);
  link_scroller->SetScrollRate(0, 12);
  link_editor     = new CardEditor(link_scroller, ID_CARD_LINK_EDITOR);
  link_editor->is_focused = false;
  link_select     = new wxButton(link_scroller, ID_CARD_LINK_SELECT, _BUTTON_("link select"), wxDefaultPosition, wxDefaultSize, wxBU_EXACTFIT);
  // one box per possible link slot; slot 0 doubles as the full card editor
  wxFont bold_font = GetFont();
  bold_font.SetWeight(wxFONTWEIGHT_BOLD);
  link_viewers.resize(Card::MAX_LINKS);
  link_relations.resize(Card::MAX_LINKS);
  link_unlinks.resize(Card::MAX_LINKS);
  link_boxes.resize(Card::MAX_LINKS);
  for (int i = 0; i < Card::MAX_LINKS; ++i) {
    link_viewers[i] = new CardViewer(link_scroller, ID_CARD_LINK_VIEWER);
    link_viewers[i]->is_focused = false;
    link_relations[i] = new wxStaticText(link_scroller, wxID_ANY, _(""), wxDefaultPosition, wxDefaultSize, wxST_ELLIPSIZE_END);
    link_relations[i]->SetFont(bold_font);
    link_unlinks[i] = new wxButton(link_scroller, wxID_ANY, _BUTTON_("unlink"), wxDefaultPosition, wxDefaultSize, wxBU_EXACTFIT);
    link_unlinks[i]->Bind(wxEVT_BUTTON, [this, i](wxCommandEvent&) { onUnlink(i); });
  }
  look_editor     = new CardLookEditor(this, ID_CARD_LOOK_EDITOR);
  look_style      = new wxButton(this, ID_CARD_LOOK_STYLE, _BUTTON_("change card frame"));
  look_style->SetToolTip(_HELP_("change card frame"));
  look_style->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) {
    // not directly, because this panel gets hidden
    wxPostEvent(GetParent(), wxCommandEvent(wxEVT_MENU, ID_WINDOW_STYLE));
  });
  look_symbol     = new wxButton(this, ID_CARD_LOOK_SYMBOL, _BUTTON_("change set symbol"));
  look_symbol->SetToolTip(_HELP_("change set symbol"));
  look_symbol->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) {
    if (SymbolValueP symbol = editable_set_symbol(set)) choose_set_symbol(this, set, symbol);
  });
  flip_button = make_card_button(this, ID_CARD_FLIP, _("tool/card_flip"), _TOOLTIP_("flip card"), _HELP_("flip card"));
  rotate_button = make_card_button(this, ID_CARD_ROTATE, _("tool/card_rotate"), _TOOLTIP_("rotate card"), _HELP_("rotate card"));
  Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { flipCard(); }, ID_CARD_FLIP); // there is also one on the back
  Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { rotateCard(); }, ID_CARD_ROTATE);
  card_back = new CardBackPanel(this);
  card_back->Hide();
  splitter        = new wxSplitterWindow(this, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxTAB_TRAVERSAL);
  card_list       = new FilteredImageCardList(splitter, ID_CARD_LIST);
  nodes_panel     = new wxPanel(splitter, wxID_ANY);
  notes           = new TextCtrl(nodes_panel, ID_NOTES, true);
  collapse_notes  = new HoverButton(nodes_panel, ID_COLLAPSE_NOTES, _("collapse"), Color(), false);
  collapse_notes->SetExtraStyle(wxWS_EX_PROCESS_UI_UPDATES);
  filter          = nullptr;
  editor->next_in_tab_order = card_list;
  SetDropTarget(card_list->drop_target);
  card_list->drop_target->on_drop_file = [this](const wxPoint& pos, const String& filename) {
    for (DataEditor* e : {editor, link_editor}) {
      wxPoint editor_pos = e->ScreenToClient(ClientToScreen(pos));
      if (e->IsShownOnScreen() && e->GetClientRect().Contains(editor_pos)) return e->dropFile(editor_pos, filename);
    }
    return false;
  };
  // init sizer for notes panel
  wxSizer* sn = new wxBoxSizer(wxVERTICAL);
    wxSizer* sc = new wxBoxSizer(wxHORIZONTAL);
    sc->Add(new wxStaticText(nodes_panel, wxID_ANY, _LABEL_("card notes")), 1, wxEXPAND);
    sc->Add(collapse_notes, 0, wxALIGN_CENTER | wxRIGHT, 2);
  sn->Add(sc, 0, wxEXPAND, 2);
  sn->Add(notes, 1, wxEXPAND | wxTOP, 4);
  nodes_panel->SetSizer(sn);
  // init splitter
  splitter->SetMinimumPaneSize(GetCharHeight() + 6); // the label of the notes
  splitter->SetSashGravity(1.0);
  splitter->SplitHorizontally(card_list, nodes_panel, -40);
  notes_below_editor = false;
  // init sizer for editors and viewers
  wxSizer* s = new wxBoxSizer(wxHORIZONTAL); // Global Sizer
    s_left = new wxBoxSizer(wxVERTICAL); // Sizer for the selected card, and it's linked cards
      card_and_link = new wxBoxSizer(wxHORIZONTAL);
      s_left->Add(card_and_link);
        card_and_link->Add(editor_scroller, 0, wxEXPAND);
          editor_sizer = new wxBoxSizer(wxVERTICAL);
          editor_sizer->Add(editor);
          editor_scroller->SetSizer(editor_sizer);
          wxSizer* card_buttons = new wxBoxSizer(wxVERTICAL);
          card_buttons->Add(flip_button);
          card_buttons->Add(rotate_button, 0, wxTOP, 4);
          card_and_link->Add(card_buttons, 0, wxLEFT, 4);
          card_and_link->Add(link_scroller, 0, wxEXPAND | wxLEFT, 6);
          link_boxes_sizer = new wxGridBagSizer(); // 2-column grid of link boxes; extra rows scroll
          link_scroller->SetSizer(link_boxes_sizer);
          for (int i = 0; i < Card::MAX_LINKS; ++i) {
            // Box around the linked card, its relation, and buttons to select/unlink.
            wxStaticBoxSizer* link_box = new wxStaticBoxSizer(wxVERTICAL, link_scroller);
            link_boxes[i] = link_box;
            link_boxes_sizer->Add(link_box, wxGBPosition(i / LINK_BOX_COLUMNS, i % LINK_BOX_COLUMNS), wxGBSpan(1, 1));
            wxGridBagSizer* link_grid = new wxGridBagSizer(); // relation label / viewer / editor / buttons for this slot
            link_box->Add(link_grid);
            wxSizer* link_grid_buttons = new wxBoxSizer(wxHORIZONTAL);
            if (i == 0) link_grid_buttons->Add(link_select); // only slot 0 can show the "select" button
            link_grid_buttons->Add(link_unlinks[i], 0, wxLEFT, 4);
            link_grid->Add(link_relations[i], wxGBPosition(0, 0), wxGBSpan(1, 1), wxALIGN_CENTER_VERTICAL | wxLEFT, 4);
            link_grid->Add(link_grid_buttons,  wxGBPosition(0, 1), wxGBSpan(1, 1), wxALIGN_RIGHT);
            link_grid->Add(link_viewers[i],    wxGBPosition(1, 0), wxGBSpan(1, 2));
            if (i == 0) link_grid->Add(link_editor, wxGBPosition(2, 0), wxGBSpan(1, 2)); // shown instead of link_viewers[0] when there's exactly 1 link
            link_box->Show(false); // until a linked card is selected, see selectCard
          }
          look_sizer = new wxBoxSizer(wxVERTICAL);
            look_sizer->Add(look_editor, 0, wxEXPAND);
            wxSizer* look_buttons = new wxBoxSizer(wxHORIZONTAL);
              look_buttons->Add(look_style);
              look_buttons->Add(look_symbol, 0, wxLEFT, 8);
            look_sizer->Add(look_buttons, 0, wxTOP, 8);
          s_left->Add(look_sizer, 0, wxTOP, 8);
              s_left->Add(card_back);
          s->Add(s_left, 0, wxEXPAND | wxRIGHT, 6);
          s->Add(splitter, 1, wxEXPAND);
          SetSizer(s);
          s->SetSizeHints(this);

          menuCard = makeCardMenu();
          menuFormat = FormatTools::makeMenu();
          Bind(wxEVT_IDLE, &CardsPanel::onIdle, this);
}

wxMenu* CardsPanel::makeCardMenu() const {
  auto menu = new wxMenu();
  add_menu_item_tr(menu, ID_CARD_PREV, nullptr, "previous card");
  add_menu_item_tr(menu, ID_CARD_NEXT, nullptr, "next card");
  add_menu_item_tr(menu, ID_CARD_SEARCH, nullptr, "search cards");
  menu->AppendSeparator();
  addAddItems(menu);
  if (set && !set->game->add_cards_scripts.empty()) {
    auto menuScripts = new wxMenu();
    addScriptItems(menuScripts);
    add_menu_item_tr(menu, wxID_ANY, "card_add_multiple", "add cards", wxITEM_NORMAL, menuScripts);
  }
  auto menuImport = new wxMenu();
  add_menu_item_tr(menuImport, ID_CARD_ADD_CSV, nullptr, "add card csv");
  add_menu_item_tr(menuImport, ID_CARD_ADD_JSON, nullptr, "add card json");
  add_menu_item_tr(menu, wxID_ANY, nullptr, "import cards", wxITEM_NORMAL, menuImport);
  menu->AppendSeparator();
  // NOTE: the space prevents wx from making Del an accelerator, otherwise we delete a card when delete is pressed inside the editor
  add_menu_item(menu, ID_CARD_REMOVE, "card_del", _MENU_("remove card") + _(" "), _HELP_("remove card"));
  add_menu_item_tr(menu, ID_CARD_LINK, "card_link", "link card");
  add_menu_item_tr(menu, ID_CARD_AND_LINK_COPY, "card_copy", "copy card and links");
  add_menu_item_tr(menu, ID_CARD_BULK, "card_modify_multiple", "bulk modify");
  menu->AppendSeparator();
  add_menu_item_tr(menu, ID_CARD_FLIP, "card_flip", "flip card");
  add_menu_item_tr(menu, wxID_ANY, "card_rotate", "orientation", wxITEM_NORMAL, makeRotateMenu());
  // This probably belongs in the window menu, but there we can't remove the separator once it is added
  add_menu_item_tr(menu, ID_SELECT_COLUMNS, nullptr, "card_list_columns");
  return menu;
}

wxMenu* CardsPanel::makeAddMenu() const {
  auto menu = new wxMenu();
  addAddItems(menu);
  if (set && !set->game->add_cards_scripts.empty()) {
    menu->AppendSeparator();
    addScriptItems(menu);
  }
  return menu;
}

wxMenu* CardsPanel::makeRotateMenu() {
  auto menu = new wxMenu();
  add_menu_item_tr(menu, ID_CARD_ROTATE_0, "card_rotate_0", "rotate_0", wxITEM_CHECK);
  add_menu_item_tr(menu, ID_CARD_ROTATE_270, "card_rotate_270", "rotate_270", wxITEM_CHECK);
  add_menu_item_tr(menu, ID_CARD_ROTATE_180, "card_rotate_180", "rotate_180", wxITEM_CHECK);
  add_menu_item_tr(menu, ID_CARD_ROTATE_90, "card_rotate_90", "rotate_90", wxITEM_CHECK);
  return menu;
}

void CardsPanel::addAddItems(wxMenu* menu) const {
  add_menu_item_tr(menu, ID_CARD_ADD, "card_add", "add_card");
  if (has_tokens) add_menu_item_tr(menu, ID_CARD_ADD_TOKEN, "card_add_token", "add token");
  add_menu_item_tr(menu, ID_CARD_ADD_DOUBLE, "card_add_double", "add_card_double");
  if (can_look_up_cards(set)) {
    add_menu_item_tr(menu, ID_CARD_LOOK_UP, "card_look_up", "look up cards");
    add_menu_item_tr(menu, ID_CARD_ADD_TOKENS_OF, "card_add_token", "add tokens of card");
  }
}

void CardsPanel::addScriptItems(wxMenu* menu) const {
  int id = ID_ADD_CARDS_MENU_MIN;
  FOR_EACH(script, set->game->add_cards_scripts) {
    menu->Append(id++, script->name, script->description);
  }
}

void CardsPanel::updateCardCounts() {
  if (counts && card_list && set) {
    int total = set->cards.size();
    int selected = card_list->GetSelectedItemCount();
    int filtered = total - card_list->GetItemCount();
    int back = card_list->getHiddenBackFacesCount();

    if (
      selected_cards_count == selected
      &&  filtered_cards_count == filtered
      &&  filtered_back_cards_count == back
      &&  total_cards_count == total
      &&  !counts->GetLabel().empty()
    ) return;

    selected_cards_count = selected;
    filtered_cards_count = filtered;
    filtered_back_cards_count = back;
    total_cards_count = total;

    String selected_string = selected != 1 ?           _TOOL_1_("card counts selecteds", wxString::Format(wxT("%i"), selected)) :
                                                       _TOOL_("card counts selected");
    String filtered_string = filtered > 1 ? _(", ") + _TOOL_1_("card counts hiddens", wxString::Format(wxT("%i"), filtered)) : filtered > 0 ? _(", ") + _TOOL_("card counts hidden")
                                                                                                                                            : _("");
    String back_string =     back > 1     ? _(" ") +   _TOOL_1_("card counts backs", wxString::Format(wxT("%i"), back)) :
                             back > 0     ? _(" ") +   _TOOL_("card counts back") :
                                            _("");
    String total_string = _(", ") + _TOOL_1_("card counts total", wxString::Format(wxT("%i"), total));

    // the spaces keep it apart from the search box
    counts->SetLabel(_("  ") + selected_string + filtered_string + back_string + total_string);
  }
}

void CardsPanel::updateNotesPosition() {
  wxSize card_and_link_size = card_and_link->CalcMin();
  int room_below_editor = card_back->IsShown() ? GetSize().y - card_back->GetBestSize().y - 8
                                               : GetSize().y - card_and_link_size.y - look_sizer->CalcMin().y - 8;
  bool should_be_below = room_below_editor > 100;
  // move?
  if (should_be_below && !notes_below_editor) {
    notes_below_editor = true;
    // move the notes_panel to below the editor, it gets this as its parent
    splitter->Unsplit(nodes_panel);
    nodes_panel->Reparent(this);
    s_left->Add(nodes_panel, 1, wxEXPAND | wxTOP, 6);
    collapse_notes->Hide();
    nodes_panel->Show();
  } else if (!should_be_below && notes_below_editor) {
    notes_below_editor = false;
    // move the notes_panel back to below the card list
    s_left->Detach(nodes_panel);
    nodes_panel->Reparent(splitter);
    collapse_notes->Show();
    splitter->SplitHorizontally(card_list, nodes_panel, -80);
  }
}
bool CardsPanel::notesCollapsed() const {
  return notes->GetSize().y < GetCharHeight();
}
bool CardsPanel::Layout() {
  if (updating_card) return false;
  updateCardZoom();
  updateLinkScrollerCap();
  updateEditorScrollerSize();
  updateNotesPosition();
  return SetWindowPanel::Layout();
}

wxSize CardsPanel::minimumSize() const {
  if (!settings.card_fit_window) return SetWindowPanel::minimumSize();
  // the card gets smaller when there is less room
  return wxSize(680, 300 + look_sizer->CalcMin().y);
}

int CardsPanel::lookHeight() const {
  if (!card_back->IsShown()) front_look_height = look_sizer->CalcMin().y;
  return front_look_height;
}

void CardsPanel::updateCardZoom() {
  if (!set) return;
  // the menus first, the card gets the room that is left
  look_editor->SetMinSize(wxDefaultSize); // otherwise the best size is at least this
  look_editor->InvalidateBestSize();
  const wxSize look_size = look_editor->GetBestSize();
  look_editor->SetMinSize(look_size);
  double zoom = 0;
  if (settings.card_fit_window) {
    // leave enough room for the card list
    const CardP card = card_list->getCard();
    const size_t link_count = card ? card->getLinkedCards(*set).size() : 0;
    const double link_width = link_count == 0 ? 0 : link_count == 1 ? 0.96 : link_count == 2 ? 0.55 : 1.1; // compared to the card itself
    const wxSize size = GetClientSize();
    zoom = fit_zoom(*editor, wxSize(
      int(size.x * (link_count ? 0.62 : 0.45) / (1 + link_width)),
      size.y - lookHeight() - 8));
  }
  editor->setZoom(zoom);
  link_editor->setZoom(zoom);
  for (CardViewer* viewer : link_viewers) viewer->setZoom(zoom);
  if (card_back->IsShown()) card_back->setCardSize(editor->cardSize(zoom > 0 ? zoom : 1.0), GetClientSize().y - 8);
  // the menus are as wide as the card
  look_editor->SetMinSize(wxSize(max(look_size.x, editor->GetBestSize().x), look_size.y));
}

void CardsPanel::updateEditorScrollerSize() {
  wxSize editor_size = editor_sizer->CalcMin(); // the editor's own (unscrolled) size
  if (editor_size.x <= 0 || editor_size.y <= 0) return; // editor isn't sized yet, try again later
  wxSize size = editor_size;
  int available_height = GetClientSize().y - look_sizer->CalcMin().y - 8;
  if (available_height > 0 && editor_size.y > available_height) {
    // too tall to fit
    size.y = available_height;
    size.x += wxSystemSettings::GetMetric(wxSYS_VSCROLL_X, editor_scroller);
  }
  editor_scroller->SetMinSize(size);
}

CardsPanel::~CardsPanel() {
  // delete menus
  delete menuCard;
  delete menuFormat;
}

void CardsPanel::onChangeSet() {
  editor->setSet(set);
  link_editor->setSet(set);
  for (int i = 0; i < Card::MAX_LINKS; ++i) {
    link_viewers[i]->setSet(set);
  }
  notes->setSet(set);
  look_editor->setSet(set);
  card_list->setSet(set);
  updateLinkScrollerCap();

  rebuildUI();
}

void CardsPanel::onPackageListChange() {
  if (set && can_add_tokens(set) != has_tokens) rebuildUI();
}

void CardsPanel::rebuildUI() {
  // The things you can add depend on the game
  has_tokens = can_add_tokens(set);
  wxToolBar* tb = toolbar;
  wxMenuBar* mb = tb ? static_cast<wxFrame*>(GetParent())->GetMenuBar() : nullptr;
  if (tb) {
    destroyUI(tb, mb);
    delete_tools_from(tb, first_tool);
  }
  delete menuCard;
  menuCard = makeCardMenu();
  if (tb) initUI(tb, mb);
}

void CardsPanel::updateLinkScrollerCap() {
  if (link_boxes.size() < (size_t)LINK_BOX_COLUMNS) return;
  // the labels can use the room next to the buttons
  for (size_t i = 0; i < link_relations.size(); ++i) {
    const bool editing = i == 0 && link_editor->IsShown();
    const int card_width = editing ? link_editor->GetBestSize().x : link_viewers[i]->GetBestSize().x;
    const int room = card_width - link_unlinks[i]->GetBestSize().x - (editing ? link_select->GetBestSize().x : 0) - 8;
    // next to a small card a short label is still readable
    const int text_width = link_relations[i]->GetTextExtent(link_relations[i]->GetLabel()).x + 2;
    link_relations[i]->SetMaxSize(wxSize(max(room, min(text_width, 12 * GetCharWidth())), -1));
  }
  wxSize box_size(0, 0);
  for (int i = 0; i < LINK_BOX_COLUMNS; ++i) {
    wxSize s = link_boxes[i]->CalcMin();
    box_size.x = std::max(box_size.x, s.x);
    box_size.y = std::max(box_size.y, s.y);
  }
  if (box_size.x <= 0 || box_size.y <= 0) return; // boxes aren't laid out yet, try again later
  // Reserve extra width for the vertical scrollbar
  int scrollbar_width = wxSystemSettings::GetMetric(wxSYS_VSCROLL_X, link_scroller);
  link_scroller->SetMaxSize(wxSize(box_size.x * LINK_BOX_COLUMNS + scrollbar_width, box_size.y * 2));
}

// ----------------------------------------------------------------------------- : UI

void CardsPanel::initUI(wxToolBar* tb, wxMenuBar* mb) {
  // Toolbar
  toolbar = tb;
  first_tool = tb->GetToolsCount();
  add_tool_tr(tb, ID_CARD_ADD, "card_add", "add_card", false, wxITEM_DROPDOWN);
  tb->SetDropdownMenu(ID_CARD_ADD, makeAddMenu());
  if (has_tokens) add_tool_tr(tb, ID_CARD_ADD_TOKEN, "card_add_token", "add token");
  if (can_look_up_cards(set)) add_tool_tr(tb, ID_CARD_LOOK_UP, "card_look_up", "look up cards");
  tb->AddSeparator();
  add_tool_tr(tb, ID_CARD_REMOVE, "card_del", "remove_card");
  add_tool_tr(tb, ID_CARD_LINK, "card_link", "link_card");
  // Filter/search textbox
  tb->AddSeparator();
  assert(!filter);
  filter = new FilterCtrl(tb, ID_CARD_FILTER, _TOOL_("search cards"), _HELP_("search cards control"));
  filter->setFilter(filter_value);
  tb->AddControl(filter);
  counts = new wxStaticText(tb, ID_CARD_COUNTER, _(""));
  updateCardCounts();
  tb->AddControl(counts);
  tb->Realize();
  format_tools.init(tb, ID_CARD_FILTER);
  // Menus
  mb->Insert(2, menuCard,   _MENU_("cards"));
  mb->Insert(3, menuFormat, _MENU_("format"));
}

void CardsPanel::destroyUI(wxToolBar* tb, wxMenuBar* mb) {
  // The window removes the tools, and with them these controls
  toolbar = nullptr;
  format_tools.destroy();
  counts = nullptr;
  // the card list remains filtered
  filter_value = filter->getFilterString();
  filter = nullptr;
  // Menus
  mb->Remove(3);
  mb->Remove(2);
}

DataEditor* CardsPanel::activeEditor() const {
  int id = focused_control(this);
  return id == ID_EDITOR ? editor : id == ID_CARD_LINK_EDITOR ? link_editor
                                                              : nullptr;
}

void CardsPanel::onIdle(wxIdleEvent& ev) {
  format_tools.update(activeEditor());
  ev.Skip();
}

void CardsPanel::onUpdateUI(wxUpdateUIEvent& ev) {
  if (FormatTools::onUpdateUI(ev, activeEditor())) return;
  switch (ev.GetId()) {
    case ID_CARD_PREV:        ev.Enable(card_list->canSelectPrevious()); break;
    case ID_CARD_NEXT:        ev.Enable(card_list->canSelectNext());     break;
    case ID_CARD_ROTATE_0: case ID_CARD_ROTATE_90: case ID_CARD_ROTATE_180: case ID_CARD_ROTATE_270: {
      StyleSheetSettings& ss = settings.stylesheetSettingsFor(set->stylesheetFor(card_list->getCard()));
      int a = ev.GetId() == ID_CARD_ROTATE_0   ? 0
            : ev.GetId() == ID_CARD_ROTATE_90  ? 90
            : ev.GetId() == ID_CARD_ROTATE_180 ? 180
            :                                    270;
      ev.Check(ss.card_angle() == a);
      break;
    }
    case ID_CARD_REMOVE:        ev.Enable(card_list->canDelete());      break;
    case ID_CARD_FLIP:          ev.Enable((bool)card_list->getCard()); break;
    case ID_CARD_LINK:          ev.Enable(card_list->canLink());        break;
    case ID_CARD_ADD_TOKENS_OF: ev.Enable(card_list->canCopy()); break;
    case ID_CARD_AND_LINK_COPY: ev.Enable(card_list->canCopy());        break;
    case ID_COLLAPSE_NOTES: {
      bool collapse = !notesCollapsed();
      collapse_notes->loadIcon(collapse ? _("collapse") : _("expand"));
      collapse_notes->SetHelpText(collapse ? _HELP_("collapse notes") : _HELP_("expand notes"));
      break;
    }
  }
  updateCardCounts();
}

void CardsPanel::onCommand(int id) {
  switch (id) {
    case ID_CARD_PREV:
      // Note: Forwarded events may cause this to occur even at the top.
      if (card_list->canSelectPrevious()) card_list->selectPrevious();
      break;
    case ID_CARD_NEXT:
      // Note: Forwarded events may cause this to occur even at the bottom.
      if (card_list->canSelectNext()) card_list->selectNext();
      break;
    case ID_CARD_SEARCH:
      filter->focusAndSelect();
      break;
    case ID_CARD_ADD:
      set->actions.addAction(make_unique<AddCardAction>(*set));
      editName();
      break;
    case ID_CARD_ADD_DOUBLE: {
      vector<CardP> cards;
      cards.push_back(make_intrusive<Card>(*set->game));
      cards.push_back(make_intrusive<Card>(*set->game));
      link_faces(*set, cards[0], cards[1]);
      set->actions.addAction(make_unique<AddCardAction>(ADD, *set, cards));
      editName();
      break;
    }
    case ID_CARD_ADD_TOKEN:
      if (CardP token = make_token(this, set)) {
        set->actions.addAction(make_unique<AddCardAction>(ADD, *set, vector<CardP>{token}));
        editName();
      }
      break;
    case ID_CARD_ADD_TOKENS_OF: {
      vector<CardP> cards;
      card_list->getSelection(cards);
      add_tokens_of_cards(this, set, cards);
      break;
    }
    case ID_CARD_LOOK_UP:
      card_list->doLookUp();
      break;
    case ID_CARD_ADD_CSV:
      card_list->doAddCSV();
      break;
    case ID_CARD_ADD_JSON:
      card_list->doAddJSON();
      break;
    case ID_CARD_REMOVE:
      card_list->doDelete();
      break;
    case ID_CARD_LINK:
      card_list->doLink();
      setCard(card_list->getCard(), true);
      break;
    case ID_CARD_LINK_SELECT: {
      setCard(link_editor->getCard(), true);
      break;
    }
    case ID_CARD_AND_LINK_COPY:
      card_list->doCopyCardAndLinkedCards();
      break;
    case ID_CARD_BULK:
      card_list->doBulkModification();
      break;
    case ID_CARD_FLIP:
      flipCard();
      break;
    case ID_CARD_ROTATE:
      rotateCard();
      break;
    case ID_CARD_ROTATE_0: case ID_CARD_ROTATE_90: case ID_CARD_ROTATE_180: case ID_CARD_ROTATE_270: {
      StyleSheetSettings& ss = settings.stylesheetSettingsFor(set->stylesheetFor(card_list->getCard()));
      ss.card_angle.assign(
          id == ID_CARD_ROTATE_0   ? 0
        : id == ID_CARD_ROTATE_90  ? 90
        : id == ID_CARD_ROTATE_180 ? 180
        :                            270
      );
      set->actions.tellListeners(DisplayChangeAction(),true);
      break;
    }
    case ID_SELECT_COLUMNS: {
      card_list->selectColumns();
      break;
    }
    case ID_COLLAPSE_NOTES: {
      bool collapse = !notesCollapsed();
      if (collapse) {
        splitter->SetSashPosition(-1);
        card_list->SetFocus();
      } else {
        splitter->SetSashPosition(-150);
        notes->SetFocus();
      }
      break;
    }
    case ID_CARD_FILTER: {
      // card filter has changed, update the card list
      card_list->setFilter(filter->getFilter<Card>());
      break;
    }
    case ID_INSERT_SYMBOL: {
      focused_editor->SetFocus();
      focused_editor->onCommand(id);
      break;
    }
    default: {
      if (FormatTools::isFormatCommand(id)) {
        if (DataEditor* active = activeEditor()) active->doFormat(id);
      } else if (id >= ID_ADD_CARDS_MENU_MIN && id <= ID_ADD_CARDS_MENU_MAX) {
        // add multiple cards
        if (id - ID_ADD_CARDS_MENU_MIN < set->game->add_cards_scripts.size()) {
          AddCardsScriptP script = set->game->add_cards_scripts.at(id - ID_ADD_CARDS_MENU_MIN);
          script->perform(*set);
        }
        else {
          throw InternalError(_("add cards script ID out of bounds!"));
        }
      }
    }
  }
}

void CardsPanel::flipCard() {
  const CardP card = card_list->getCard();
  if (!card) return;
  if (card_back->IsShown()) {
    showCardBack(false);
    return;
  }
  const pair<CardP, CardP> faces = card->getFrontFaceBackFacePair(*set);
  if (faces.first && faces.second) {
    setCard(faces.first == card ? faces.second : faces.first, true);
  } else {
    showCardBack(true);
  }
}

void CardsPanel::rotateCard() {
  const CardP card = card_list->getCard();
  if (!card) return;
  const StyleSheet& stylesheet = set->stylesheetFor(card);
  StyleSheetSettings& ss = settings.stylesheetSettingsFor(stylesheet);
  set->updateStyles(card, false); // the styles can be those of a linked card with the same frame
  // the ways to turn it such that some of the text can be read
  vector<int> angles = {0};
  FOR_EACH_CONST(style, stylesheet.card_style) {
    if (!style->visible() || !style->fieldP->editable || !dynamic_cast<const TextStyle*>(style.get())) continue;
    const int angle = (360 - (int)lround(style->angle()) % 360) % 360;
    if (find(angles.begin(), angles.end(), angle) == angles.end()) angles.push_back(angle);
  }
  const int now = (int)lround(ss.card_angle());
  if (angles.size() == 1) {
    ss.card_angle.assign((now + 270) % 360);
  } else {
    auto it = find(angles.begin(), angles.end(), now);
    ss.card_angle.assign(it == angles.end() || it + 1 == angles.end() ? 0 : *(it + 1));
  }
  set->actions.tellListeners(DisplayChangeAction(), true);
}

void CardsPanel::showCardBack(bool show) {
  if (card_back->IsShown() == show) return;
  if (show) card_back->open();
  else card_back->save();
  card_back->Show(show);
  selectCard(card_list->getCard()); // shows or hides the front
}

void CardsPanel::saveCardBack() {
  if (card_back->IsShown()) card_back->save();
}
void CardsPanel::reloadCardBack() {
  if (card_back->IsShown()) card_back->reload();
}

void CardsPanel::editName() {
  showCardBack(false);
  editor->updateStyles(false); // to know which fields are visible
  if (editor->selectIdentifying()) editor->SetFocus();
}

void CardsPanel::onUnlink(int index) {
  const CardP& card = card_list->getCard();
  const CardP& linked_card = index == 0 && card->getLinkedCards(*set).size() == 1 ? link_editor->getCard() : link_viewers[index]->getCard();
  card_list->doUnlink(linked_card);
  setCard(card, true);
}

// ----------------------------------------------------------------------------- : Actions

bool CardsPanel::wantsToHandle(const Action&, bool undone) const {
  return false;
}

// ----------------------------------------------------------------------------- : Clipboard

// determine what control to use for clipboard actions
#define CUT_COPY_PASTE(op,return) \
  int id = focused_control(this); \
  if      (id == ID_EDITOR)           { return editor->op();      } \
  else if (id == ID_CARD_LINK_EDITOR) { return link_editor->op(); } \
  else if (id == ID_CARD_LIST)        { return card_list->op();   } \
  else if (id == ID_NOTES)            { return notes->op();       } \
  else                                { return false;             }

bool CardsPanel::canCut()   const { CUT_COPY_PASTE(canCut,   return) }
bool CardsPanel::canCopy()  const { CUT_COPY_PASTE(canCopy,  return) }
void CardsPanel::doCut()          { CUT_COPY_PASTE(doCut,    return (void)) }
void CardsPanel::doCopy()         { CUT_COPY_PASTE(doCopy,   return (void)) }

// always allow pasting cards, even if something else is selected
bool CardsPanel::canPaste() const {
  if (card_list->canPaste()) return true;
  int id = focused_control(this);
  if      (id == ID_EDITOR)           return editor->canPaste();
  else if (id == ID_CARD_LINK_EDITOR) return link_editor->canPaste();
  else if (id == ID_NOTES)            return notes->canPaste();
  else                                return false;
}
void CardsPanel::doPaste() {
  if (card_list->doPaste()) return;
  
  int id = focused_control(this);
  if      (id == ID_EDITOR)           editor->doPaste();
  else if (id == ID_CARD_LINK_EDITOR) link_editor->doPaste();
  else if (id == ID_NOTES)            notes->doPaste();
}

// ----------------------------------------------------------------------------- : Text selection

bool CardsPanel::canSelectAll() const {
  CUT_COPY_PASTE(canSelectAll, return)
}

void CardsPanel::doSelectAll() {
  CUT_COPY_PASTE(doSelectAll, return (void))
}

// ----------------------------------------------------------------------------- : Resetting

bool CardsPanel::canDefaultReset() const {
  const DataEditor* active = activeEditor();
  return active && active->canDefaultReset();
}

void CardsPanel::doDefaultReset() {
  if (DataEditor* active = activeEditor()) active->doDefaultReset();
}

// ----------------------------------------------------------------------------- : Searching

class CardsPanel::SearchFindInfo : public FindInfo {
public:
  SearchFindInfo(CardsPanel& panel, wxFindReplaceData& what) : FindInfo(what), panel(panel) {}
  bool handle(const CardP& card, const TextValueP& value, size_t pos, bool was_selection) override {
    // Select the card
    panel.setCard(card, true);
    return true;
  }
private:
  CardsPanel& panel;
};

class CardsPanel::ReplaceFindInfo : public FindInfo {
public:
  ReplaceFindInfo(CardsPanel& panel, wxFindReplaceData& what) : FindInfo(what), panel(panel) {}
  bool handle(const CardP& card, const TextValueP& value, size_t pos, bool was_selection) override {
    // Select the card
    panel.setCard(card, true);
    // Replace
    if (was_selection) {
      panel.editor->insert(escape(what.GetReplaceString()), _("Replace"));
      return false;
    } else {
      return true;
    }
  }
  bool searchSelection() const override { return true; }
private:
  CardsPanel& panel;
};

bool CardsPanel::doFind(wxFindReplaceData& what) {
  SearchFindInfo find(*this, what);
  return search(find, false);
}
bool CardsPanel::doReplace(wxFindReplaceData& what) {
  ReplaceFindInfo find(*this, what);
  return search(find, false);
}
bool CardsPanel::doReplaceAll(wxFindReplaceData& what) {
  return false; // TODO
}

bool CardsPanel::search(FindInfo& find, bool from_start) {
  showCardBack(false);
  CardP current = card_list->getCard();
  bool include = from_start || !current;
  size_t count = set->cards.size();
  for (size_t i = 0 ; i < count ; ++i) {
    CardP card = set->cards[ find.forward() ? i : count - i - 1 ];
    if (card == current) include = true;
    if (include) {
      editor->setCard(card);
      editor->updateStyles(false);
      if (editor->search(find, from_start || card != current)) {
        // found a card, call handle
        return true;
      }
    }
  }
  // didn't find anything, put editor back in its previous state
  editor->setCard(current);
  return false;
}

// ----------------------------------------------------------------------------- : Selection

CardP CardsPanel::selectedCard() const {
  return card_list->getCard();
}
void CardsPanel::selectCard(const CardP& card) {
  if (!set) return; // we want onChangeSet first

  if (card_back->IsShown() && card != editor->getCard()) {
    // another card starts with its front
    card_back->save();
    card_back->Hide();
  }
  const bool front = !card_back->IsShown();

  updating_card = true;

  card_list->setCard(card);

  editor->setCard(card);
  editor_scroller->Show(card && front); // there is no card after deleting all of them
  link_scroller->Show(front);
  editor->InvalidateBestSize();
  look_editor->showCard(card);
  look_editor->Show(front);
  look_sizer->Show(look_style, card && front, true);
  look_sizer->Show(look_symbol, card && front && editable_set_symbol(set), true);
  flip_button->Show(card && front);
  rotate_button->Show(card && front);
  updateCardZoom();
  vector<pair<CardP, String>> linked_cards = card ? card->getLinkedCards(*set) : vector<pair<CardP, String>>();
  int count = (int)linked_cards.size();

  // when there are exactly 2 linked cards, lay them out vertically (1 column)
  int link_box_columns = (count == 2) ? 1 : LINK_BOX_COLUMNS;
  for (int i = 0; i < Card::MAX_LINKS; ++i) {
    link_boxes_sizer->Detach(link_boxes[i]);
  }
  for (int i = 0; i < Card::MAX_LINKS; ++i) {
    link_boxes_sizer->Add(link_boxes[i], wxGBPosition(i / link_box_columns, i % link_box_columns), wxGBSpan(1, 1));
  }

  for (int i = 0; i < Card::MAX_LINKS; ++i) {
    if (i >= count) {
      // this slot is unused: hide its box, and point its widgets back at the
      // selected card so they don't hang on to a stale/removed linked card
      link_boxes[i]->Show(false);
      if (i == 0) link_editor->setCard(card);
      link_viewers[i]->setCard(card);
      continue;
    }
    link_boxes[i]->Show(true);
    link_relations[i]->SetLabel(linked_cards[i].second);
    link_relations[i]->SetToolTip(linked_cards[i].second);
    if (i == 0 && count == 1) {
      // exactly one linked card: show the full editor instead of a viewer
      link_editor->setCard(linked_cards[0].first);
      link_editor->Show(true);
      link_viewers[0]->Show(false);
      link_select->Show(true);
      link_editor->InvalidateBestSize();
    } else {
      link_viewers[i]->setCard(linked_cards[i].first);
      link_viewers[i]->Show(true);
      if (i == 0) {
        link_editor->Show(false);
        link_select->Show(false);
      }
      link_viewers[i]->InvalidateBestSize();
    }
    link_relations[i]->InvalidateBestSize();
  }

  notes->setValue(card ? &card->notes : nullptr);

  updating_card = false;

  // the number of visible boxes just changed, so recompute the scrollable area
  link_boxes_sizer->Layout();
  link_scroller->FitInside();
  updateLinkScrollerCap();

  Layout();
  editor_scroller->FitInside();
  updateNotesPosition();
  wxCommandEvent ev(EVENT_SIZE_CHANGE, GetId());
  ProcessEvent(ev);
}

void CardsPanel::selectFirstCard() {
  if (!set) return; // we want onChangeSet first
  card_list->selectFirst();
}

void CardsPanel::setCard(const CardP& card, bool event) {
  if (!set) return; // we want onChangeSet first
  card_list->setCard(card, event);
}

void CardsPanel::refreshCard(const CardP& card) {
  if (!set) return; // we want onChangeSet first
  long pos = card_list->findGivenItemPos(card);
  if (pos != -1L) {
    card_list->RefreshItem(pos);
  }
}

void CardsPanel::getCardLists(vector<CardListBase*>& out) {
  out.push_back(card_list);
}

void CardsPanel::setFocusedEditor(DataEditor* editor) {
  focused_editor->is_focused = false;
  focused_editor = editor;
  focused_editor->is_focused = true;
  focused_editor->Refresh();
}

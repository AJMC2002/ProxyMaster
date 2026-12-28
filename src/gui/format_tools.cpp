//+----------------------------------------------------------------------------+
//| Description:  Magic Set Editor - Program to make card games                |
//| Copyright:    (C) Twan van Laarhoven and the other MSE developers          |
//| License:      GNU General Public License 2 or later (see file COPYING)     |
//+----------------------------------------------------------------------------+

// ----------------------------------------------------------------------------- : Includes

#include <util/prec.hpp>
#include <gui/format_tools.hpp>
#include <gui/control/card_editor.hpp>
#include <gui/util.hpp>
#include <data/settings.hpp>
#include <util/window_id.hpp>

// ----------------------------------------------------------------------------- : FormatTools

static const int FORMAT_COMMANDS[] = {ID_FORMAT_BOLD, ID_FORMAT_ITALIC, ID_FORMAT_UNDERLINE, ID_FORMAT_STRIKETHROUGH, ID_FORMAT_FONT,
  ID_FORMAT_COLOR, ID_FORMAT_BULLETPOINT, ID_FORMAT_SYMBOL, ID_FORMAT_REMINDER};

bool FormatTools::isFormatCommand(int id) {
  return find(begin(FORMAT_COMMANDS), end(FORMAT_COMMANDS), id) != end(FORMAT_COMMANDS);
}

wxMenu* FormatTools::makeMenu() {
  const String dark = settings.darkModePrefix();
  auto menu = new wxMenu();
  add_menu_item_tr(menu, ID_FORMAT_BOLD, dark + "bold", "bold", wxITEM_CHECK);
  add_menu_item_tr(menu, ID_FORMAT_ITALIC, dark + "italic", "italic", wxITEM_CHECK);
  add_menu_item_tr(menu, ID_FORMAT_UNDERLINE, dark + "underline", "underline", wxITEM_CHECK);
  add_menu_item_tr(menu, ID_FORMAT_STRIKETHROUGH, dark + "strikethrough", "strikethrough", wxITEM_CHECK);
  menu->AppendSeparator();
  add_menu_item_tr(menu, ID_FORMAT_FONT, dark + "font", "font", wxITEM_CHECK);
  add_menu_item_tr(menu, ID_FORMAT_COLOR, "color_text", "color_text", wxITEM_CHECK);
  menu->AppendSeparator();
  add_menu_item_tr(menu, ID_INSERT_SYMBOL, dark + "symbol", "insert_symbol");
  add_menu_item_tr(menu, ID_FORMAT_SYMBOL, dark + "symbol", "symbols", wxITEM_CHECK);
  add_menu_item_tr(menu, ID_FORMAT_BULLETPOINT, dark + "bullet_point", "bullet_point", wxITEM_CHECK);
  add_menu_item_tr(menu, ID_FORMAT_REMINDER, dark + "reminder", "reminder_text", wxITEM_CHECK);
  return menu;
}

void FormatTools::init(wxToolBar* tb, int after_id) {
  toolbar = tb;
  this->after_id = after_id;
  shown = false;
}

void FormatTools::update(const DataEditor* editor) {
  // Don't change anything while the user is in another window
  if (!toolbar || (!editor && !wxWindow::FindFocus())) return;
  bool show = editor && any_of(begin(FORMAT_COMMANDS), end(FORMAT_COMMANDS), [editor](int id) { return editor->canFormat(id); });
  if (show == shown) return;
  shown = show;
  if (show) {
    const String dark = settings.darkModePrefix();
    int after = after_id == wxID_NONE ? wxNOT_FOUND : toolbar->GetToolPos(after_id);
    int pos = after == wxNOT_FOUND ? (int)toolbar->GetToolsCount() : after + 1;
    add_tool_tr(toolbar, ID_FORMAT_BOLD, dark + "bold", "bold", false, wxITEM_CHECK, pos++);
    add_tool_tr(toolbar, ID_FORMAT_ITALIC, dark + "italic", "italic", false, wxITEM_CHECK, pos++);
    add_tool_tr(toolbar, ID_FORMAT_UNDERLINE, dark + "underline", "underline", false, wxITEM_CHECK, pos++);
    add_tool_tr(toolbar, ID_FORMAT_STRIKETHROUGH, dark + "strikethrough", "strikethrough", false, wxITEM_CHECK, pos++);
    add_tool_tr(toolbar, ID_FORMAT_FONT, dark + "font", "font", false, wxITEM_CHECK, pos++);
    add_tool_tr(toolbar, ID_FORMAT_COLOR, "color_text", "color_text", false, wxITEM_CHECK, pos++);
    add_tool_tr(toolbar, ID_INSERT_SYMBOL, dark + "symbol", "insert_symbol", false, wxITEM_NORMAL, pos++);
    add_tool_tr(toolbar, ID_FORMAT_BULLETPOINT, dark + "bullet_point", "bullet_point", false, wxITEM_CHECK, pos++);
    add_tool_tr(toolbar, ID_FORMAT_REMINDER, dark + "reminder", "reminder_text", false, wxITEM_CHECK, pos++);
  } else {
    for (int id : FORMAT_COMMANDS) toolbar->DeleteTool(id);
    toolbar->DeleteTool(ID_INSERT_SYMBOL);
  }
  toolbar->Realize();
}

bool FormatTools::onUpdateUI(wxUpdateUIEvent& ev, const DataEditor* editor) {
  int id = ev.GetId();
  if (id != ID_INSERT_SYMBOL && !isFormatCommand(id)) return false;
  bool enabled = editor && editor->canFormat(id);
  ev.Enable(enabled);
  if (id != ID_INSERT_SYMBOL) ev.Check(enabled && editor->hasFormat(id));
  return true;
}

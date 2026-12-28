//+----------------------------------------------------------------------------+
//| Description:  Magic Set Editor - Program to make card games                |
//| Copyright:    (C) Twan van Laarhoven and the other MSE developers          |
//| License:      GNU General Public License 2 or later (see file COPYING)     |
//+----------------------------------------------------------------------------+

// ----------------------------------------------------------------------------- : Includes

#include <util/prec.hpp>
#include <gui/set/set_info_panel.hpp>
#include <gui/control/native_look_editor.hpp>
#include <gui/util.hpp>
#include <util/window_id.hpp>

// ----------------------------------------------------------------------------- : SetInfoPanel

SetInfoPanel::SetInfoPanel(Window* parent, int id)
  : SetWindowPanel(parent, id)
{
  // init controls
  editor = new SetInfoEditor(this, ID_EDITOR);
  // init sizer
  wxSizer* s = new wxBoxSizer(wxVERTICAL);
  s->Add(editor, 1, wxEXPAND, 2);
  SetSizer(s);
  s->SetSizeHints(this);
  Bind(wxEVT_IDLE, &SetInfoPanel::onIdle, this);
}

void SetInfoPanel::onChangeSet() {
  editor->setSet(set);
}

// ----------------------------------------------------------------------------- : UI

void SetInfoPanel::initUI(wxToolBar* tb, wxMenuBar* mb) {
  format_tools.init(tb);
  mb->Insert(2, FormatTools::makeMenu(), _MENU_("format"));
  // focus on editor
  editor->SetFocus();
}

void SetInfoPanel::destroyUI(wxToolBar* tb, wxMenuBar* mb) {
  format_tools.destroy();
  delete mb->Remove(2);
}

void SetInfoPanel::onUpdateUI(wxUpdateUIEvent& ev) {
  FormatTools::onUpdateUI(ev, activeEditor());
}

void SetInfoPanel::onCommand(int id) {
  editor->SetFocus(); // for the symbol list
  if (FormatTools::isFormatCommand(id)) editor->doFormat(id);
  else if (id == ID_INSERT_SYMBOL) editor->onCommand(id);
}

DataEditor* SetInfoPanel::activeEditor() const {
  return focused_control(this) == ID_EDITOR ? editor : nullptr;
}

void SetInfoPanel::onIdle(wxIdleEvent& ev) {
  format_tools.update(activeEditor());
  ev.Skip();
}

// ----------------------------------------------------------------------------- : Clipboard

bool SetInfoPanel::canCut()   const { return editor->canCut();   }
bool SetInfoPanel::canCopy()  const { return editor->canCopy();  }
bool SetInfoPanel::canPaste() const { return editor->canPaste(); }
void SetInfoPanel::doCut()          {        editor->doCut();    }
void SetInfoPanel::doCopy()         {        editor->doCopy();   }
void SetInfoPanel::doPaste()        {        editor->doPaste();  }
bool SetInfoPanel::canSelectAll() const { return editor->canSelectAll(); }
void SetInfoPanel::doSelectAll()        { editor->doSelectAll(); }

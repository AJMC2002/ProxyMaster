//+----------------------------------------------------------------------------+
//| Description:  Magic Set Editor - Program to make card games                |
//| Copyright:    (C) Twan van Laarhoven and the other MSE developers          |
//| License:      GNU General Public License 2 or later (see file COPYING)     |
//+----------------------------------------------------------------------------+

// ----------------------------------------------------------------------------- : Includes

#include <util/prec.hpp>
#include <gui/value/symbol.hpp>
#include <gui/symbol/window.hpp>
#include <data/action/value.hpp>
#include <data/settings.hpp>
#include <gui/util.hpp>

// ----------------------------------------------------------------------------- : SymbolValueEditor

IMPLEMENT_VALUE_EDITOR(Symbol)
  , button_down(-2)
{}

void SymbolValueEditor::draw(RotatedDC& dc) {
  SymbolValueViewer::draw(dc);
  // draw helper text if there are no symbols
  if (symbols.empty()) {
    dc.SetFont(wxFont(10,wxFONTFAMILY_SWISS,wxFONTSTYLE_NORMAL,wxFONTWEIGHT_NORMAL));
    dc.SetTextForeground(checker_text_color(nativeLook() && settings.darkMode()));
    String label = nativeLook() ? _LABEL_("no symbol") : _LABEL_("symbol hint"); // there is a button in the native look
    RealSize text_size = dc.GetTextExtent(label);
    RealRect rect = dc.getInternalRect();
    if (nativeLook()) rect.width -= buttonWidth();
    dc.DrawText(label, align_in_rect(ALIGN_MIDDLE_CENTER, text_size, rect));
  }
  if (nativeLook()) {
    dc.SetFont(*wxNORMAL_FONT);
    drawButton(dc, _BUTTON_("edit symbol"));
  }
}
void SymbolValueEditor::drawButton(RotatedDC& dc, const String& text) {
  const RealRect rect(bounding_box.width - buttonWidth(), 0, buttonWidth(), bounding_box.height);
  draw_button(&editor(), dc.getDC(), dc.trRectToBB(rect), false, button_down == 0, true);
  dc.SetTextForeground(wxSystemSettings::GetColour(wxSYS_COLOUR_WINDOWTEXT));
  dc.DrawText(text, align_in_rect(ALIGN_MIDDLE_CENTER, dc.GetTextExtent(text), rect));
}

double SymbolValueEditor::buttonWidth() const {
  return 4 * editor().GetCharHeight();
}

int SymbolValueEditor::findButton(const RealPoint& pos) {
  if (pos.y < 0 || pos.y >= bounding_box.height) return -1;
  return pos.x >= bounding_box.width - buttonWidth() && pos.x < bounding_box.width ? 0 : -1;
}

bool SymbolValueEditor::onLeftDown(const RealPoint& pos, wxMouseEvent&) {
  if (!nativeLook()) return false;
  int button = findButton(pos);
  if (button != button_down) {
    button_down = button;
    parent.redraw(*this);
  }
  return true;
}
bool SymbolValueEditor::onMotion(const RealPoint& pos, wxMouseEvent& ev) {
  if (button_down != -2) {
    int button = findButton(pos);
    if (button != button_down) {
      button_down = button;
      parent.redraw(*this);
    }
  }
  return true;
}

bool SymbolValueEditor::onLeftUp(const RealPoint& pos, wxMouseEvent&) {
  if (!nativeLook()) return false;
  if (button_down == 0) {
    // edit
    button_down = -2;
    parent.redraw(*this);
    editSymbol();
    return true;
  } else {
    button_down = -2;
    return false;
  }
}

bool SymbolValueEditor::onLeftDClick(const RealPoint& pos, wxMouseEvent&) {
  // Use SetWindow as parent? Maybe not, the symbol editor will stay open when mainwindow closes
  editSymbol();
  return true;
}

void SymbolValueEditor::determineSize(bool) {
  if (style().height == 0) style().height = 50;
  bounding_box.height = 50;
}


void SymbolValueEditor::editSymbol() {
  SymbolWindow* wnd = new SymbolWindow(nullptr, getActionPerformer());
  wnd->Show();
}

unique_ptr<ValueActionPerformer> SymbolValueEditor::getActionPerformer() {
  return make_unique<ValueActionPerformer>(valueP(), editor().getCard(), editor().getSetForActions());
}

// ----------------------------------------------------------------------------- : Resetting

void SymbolValueEditor::doDefaultReset() {
  if (!valueP()) return;
  unique_ptr<ResetValueAction<SymbolValue, false>> action = make_unique<ResetValueAction<SymbolValue, false>>(valueP());
  addAction(std::move(action));
}

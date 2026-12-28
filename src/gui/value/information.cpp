//+----------------------------------------------------------------------------+
//| Description:  Magic Set Editor - Program to make card games                |
//| Copyright:    (C) Twan van Laarhoven and the other MSE developers          |
//| License:      GNU General Public License 2 or later (see file COPYING)     |
//+----------------------------------------------------------------------------+

// ----------------------------------------------------------------------------- : Includes

#include <util/prec.hpp>
#include <gui/value/information.hpp>

// ----------------------------------------------------------------------------- : InfoValueEditor

IMPLEMENT_VALUE_EDITOR(Info) {}

void InfoValueEditor::determineSize(bool) {
  // some space above, to separate it from the previous section
  bounding_box.height = editor().GetCharHeight() * 1.3 + 16;
}

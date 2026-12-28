//+----------------------------------------------------------------------------+
//| Description:  Magic Set Editor - Program to make card games                |
//| Copyright:    (C) Twan van Laarhoven and the other MSE developers          |
//| License:      GNU General Public License 2 or later (see file COPYING)     |
//+----------------------------------------------------------------------------+

#pragma once

// ----------------------------------------------------------------------------- : Includes

#include <util/prec.hpp>

class DataEditor;

// ----------------------------------------------------------------------------- : FormatTools

/// The tools and menu for changing the style of text. The tools are only shown while the user is editing text
class FormatTools {
public:
  static wxMenu* makeMenu();

  /// The panel is now shown. The tools go after the tool with the given id, or at the end
  void init(wxToolBar* tb, int after_id = wxID_NONE);
  /// The panel is no longer shown, something else removes the tools
  void destroy() { toolbar = nullptr; }

  /// Show or hide the tools, call this when idle. The editor is the one that has the focus, or null
  void update(const DataEditor* editor);

  /// Update the state of a menu item or tool, returns false if the id is for something else
  static bool onUpdateUI(wxUpdateUIEvent& ev, const DataEditor* editor);
  /// Is this one of the commands that change the style of the text?
  static bool isFormatCommand(int id);

private:
  wxToolBar* toolbar = nullptr;
  int after_id = wxID_NONE;
  bool shown = false;
};

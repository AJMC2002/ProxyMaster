//+----------------------------------------------------------------------------+
//| Description:  Magic Set Editor - Program to make card games                |
//| Copyright:    (C) Twan van Laarhoven and the other MSE developers          |
//| License:      GNU General Public License 2 or later (see file COPYING)     |
//+----------------------------------------------------------------------------+

#pragma once

// ----------------------------------------------------------------------------- : Includes

#include <util/prec.hpp>
#include <data/scryfall.hpp>
#include <gfx/gfx.hpp>
#include <wx/dialog.h>

class MagicSetList;
class WebRequests;

// ----------------------------------------------------------------------------- : OfficialSymbolWindow

/// Choose the symbol of an official Magic set from a list
class OfficialSymbolWindow : public wxDialog {
public:
  OfficialSymbolWindow(Window* parent);
  ~OfficialSymbolWindow();

  /// The chosen symbol
  Image getImage() const;

private:
  WebRequests* requests;
  wxTextCtrl* search;
  MagicSetList* list;
  wxStaticText* status;
  wxButton* ok;
  set<String> loading;              ///< Urls of the symbols that are being downloaded
  bool accept_when_loaded = false; ///< Use the selected symbol as soon as we have it

  void loadSets();
  /// Download the symbols that are visible in the list
  void loadSymbols();
  /// Show the sets that match the search text
  void updateList();
  void moveSelection(int by);
  void accept();
};

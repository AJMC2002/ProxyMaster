//+----------------------------------------------------------------------------+
//| Description:  Magic Set Editor - Program to make card games                |
//| Copyright:    (C) Twan van Laarhoven and the other MSE developers          |
//| License:      GNU General Public License 2 or later (see file COPYING)     |
//+----------------------------------------------------------------------------+

#pragma once

// ----------------------------------------------------------------------------- : Includes

#include <util/prec.hpp>
#include <data/symbol.hpp>
#include <wx/dialog.h>

class wxRadioButton;
class wxStaticBitmap;
DECLARE_POINTER_TYPE(Card);
DECLARE_POINTER_TYPE(Set);
DECLARE_POINTER_TYPE(SymbolValue);
DECLARE_POINTER_TYPE(SymbolVariation);

// ----------------------------------------------------------------------------- : SetSymbolWindow

/// The symbol of a set that the user can change, or null if there is none
SymbolValueP editable_set_symbol(const SetP& set);

/// Let the user choose the symbol of a set, and perform the action to change it
void choose_set_symbol(Window* parent, const SetP& set, const SymbolValueP& value, const CardP& card = CardP());

/// Window for choosing the symbol of a set.
/** The variations of the symbol, for example for the rarities, can be made by the program or can be other pictures */
class SetSymbolWindow : public wxDialog {
public:
  SetSymbolWindow(Window* parent, const SetP& set, const SymbolValueP& value);
  
  /// The chosen symbol, or null for none
  SymbolP getSymbol() const { return symbol; }
  bool isChanged() const { return changed; }
  /// Does the user want to continue in the symbol editor?
  bool wantsToDraw() const { return draw; }
  
private:
  /// The controls for one variation of the symbol
  struct Variation {
    SymbolVariationP variation;
    wxStaticBitmap*  preview = nullptr;
    wxButton*        remove = nullptr; ///< Stop using another picture for this variation
  };
  
  SetP              set;
  SymbolP           symbol;
  Image             picture;        ///< The picture that was chosen for all variations, if we still have it
  bool              changed = false;
  bool              draw = false;
  vector<Variation> variations;
  wxButton*         remove_all;
  wxRadioButton*    recolor, *keep_colors;
  
  /// Ask for a picture, the result is not Ok if there is none
  Image choosePicture();
  /// Ask for an official set, and use its symbol
  Image chooseOfficial();
  /// Use a picture for all variations
  void usePicture(const Image& new_picture);
  /// Use the shape or the colors of the picture
  void onColorChoice();
  /// Use a picture for a single variation
  void setOwnPicture(const String& variation, const Image& new_picture);
  /// Something changed, show it
  void onSymbolChange();
  void updateControls();
};

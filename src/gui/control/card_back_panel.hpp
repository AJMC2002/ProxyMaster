//+----------------------------------------------------------------------------+
//| Description:  Magic Set Editor - Program to make card games                |
//| Copyright:    (C) Twan van Laarhoven and the other MSE developers          |
//| License:      GNU General Public License 2 or later (see file COPYING)     |
//+----------------------------------------------------------------------------+

#pragma once

// ----------------------------------------------------------------------------- : Includes

#include <util/prec.hpp>
#include <data/card_back_files.hpp>
#include <gfx/letters.hpp>
#include <wx/panel.h>
#include <wx/timer.h>

class CardBackPreview;

// ----------------------------------------------------------------------------- : CardBackPanel

/// The other side of the cards, it can be changed with the mouse. This is shown in place of the card editor
class CardBackPanel : public wxPanel {
public:
  explicit CardBackPanel(Window* parent);
  ~CardBackPanel() override;

  /// Read the backs, and download the classic one if it is needed
  void open();
  /// Read the backs again, they can be changed in other windows
  void reload();
  /// Save changes right away, instead of after a while. Returns false if that failed
  bool save();
  /// Draw the back this large, if there is room for it
  void setCardSize(const wxSize& card, int available_height);

private:
  CardBackFiles store;
  CardBackLibrary library{store};
  CardBackImages pictures;
  FontLetterPainter letters;
  wxTimer save_timer;

  CardBackPreview* preview;
  wxChoice* choice;
  wxTextCtrl* text[BACK_LINE_COUNT] = {};
  wxSizer* controls;

  void onSelect();
  void onText(int line);
  void onChange();
  void onEdit();
  void onPicture(const String& filename);
  void onCrop();
  void onRemovePicture();
  void showMenu();
  /// Show the backs in the list, and select the current one
  void updateChoice();
  void updateText();
  /// Remember which back is used
  void storeSelected();
};

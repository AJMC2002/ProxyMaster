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
#include <wx/dialog.h>
#include <wx/timer.h>

class CardBackPreview;
class wxColourPickerCtrl;
class wxSpinCtrl;

// ----------------------------------------------------------------------------- : CardBacksWindow

/// Make and change card backs. All changes are saved right away
class CardBacksWindow : public wxDialog {
public:
  /// Starts with the back with the given id
  CardBacksWindow(Window* parent, const String& id);
  ~CardBacksWindow();

  /// The id of the back that was selected last
  String getSelected() const { return String::FromUTF8(current().id); }

private:
  /// The controls for a line of text
  struct LineControls {
    wxTextCtrl*         text;
    wxChoice*           font;
    wxColourPickerCtrl* color;
    wxSpinCtrl*         size;
    wxButton*           reset;
  };

  CardBackFiles     store;
  CardBackImages    pictures;
  FontLetterPainter letters;
  vector<CardBack>  backs;        ///< The first one is the classic back
  int               selected = 0;
  bool              changed = false;  ///< Does the selected back have to be saved?
  bool              updating = false; ///< Are we changing the controls ourselves?
  wxTimer           save_timer;

  wxListBox*       list;
  wxButton*        remove;
  CardBackPreview* preview;
  wxStaticText*    hint;
  wxTextCtrl*      name;
  LineControls     lines[BACK_LINE_COUNT] = {};
  wxCheckBox*      large_first_letter;
  wxButton*        crop, *replace, *export_image;

  CardBack&       current()       { return backs[selected]; }
  const CardBack& current() const { return backs[selected]; }

  wxSizer* createLine(CardBackLineId id, const String& title, const vector<String>& fonts);
  void select(int index);
  /// Show the values of the selected back in the controls
  void updateControls();
  /// Something was changed in the selected back
  void onChange();
  /// Returns false if that failed, the changes are kept then
  bool save();
  void reload(const std::string& id);

  void addClassic();
  void addPicture();
  void replacePicture();
  void cropPicture();
  void removeSelected();
  void exportImage();
  /// Let the user select a picture, and the part of it to use
  bool choosePicture(String& filename, PictureCrop& crop);
  bool cropPicture(const String& filename, PictureCrop& crop);
};

/// Make sure that the pictures for this back are available, the classic one is downloaded if needed. Shows a message if that fails
bool prepare_card_back(Window* parent, const CardBack& back);

/// Name of a back in a list
String card_back_label(const CardBack& back);

/// Show the window to make and change card backs. Returns the id of the back that was selected last
String show_card_backs_window(Window* parent, const String& id);

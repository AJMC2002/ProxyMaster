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
#include <functional>

class CardBackPreview;
class wxColourPickerCtrl;
class wxSlider;
class wxSpinCtrl;

// ----------------------------------------------------------------------------- : CardBacksWindow

/// Make and change card backs. All changes are saved right away
class CardBacksWindow : public wxDialog {
public:
  /// Starts with the back with the given id
  CardBacksWindow(Window* parent, const String& id);
  ~CardBacksWindow();

  /// The id of the back that was selected last
  String getSelected() const { return String::FromUTF8(library.current().id); }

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
  CardBackLibrary library{store};
  CardBackImages    pictures;
  FontLetterPainter letters;
  bool              updating = false; ///< Are we changing the controls ourselves?
  wxTimer           save_timer;

  wxListBox*       list;
  wxButton*        remove;
  CardBackPreview* preview;
  wxStaticText*    hint;
  wxTextCtrl*      name;
  LineControls     lines[BACK_LINE_COUNT] = {};
  wxCheckBox*      large_first_letter;
  wxStaticBoxSizer* picture_box = nullptr;
  wxButton *choose_picture = nullptr, *crop = nullptr, *remove_picture = nullptr, *export_image;
  wxChoice* blend = nullptr;
  wxSlider* opacity = nullptr;
  wxCheckBox* gems_on_top = nullptr;
  wxSizer* oval_options = nullptr;

  CardBack& current() { return library.current(); }

  wxSizer* createLine(CardBackLineId id, const String& title, const vector<String>& fonts);
  wxSizer* createPictureBox();
  void select(int index);
  /// Show all backs in the list, after one was added or removed
  void updateList();
  /// Show the values of the selected back in the controls
  void updateControls();
  /// Something was changed in the selected back
  void onChange();
  /// Returns false if that failed, the changes are kept then
  bool save();
  /// Do something that can fail with an Error, shows a message if it does. Returns true if it worked
  bool attempt(const std::function<void()>& action);

  void addClassic();
  void addPicture();
  /// Use another picture for the current back, the user can choose one if the filename is empty
  void changePicture(const String& filename);
  void removePicture();
  void cropPicture();
  void removeSelected();
  void exportImage();
};

/// Make sure that the pictures for this back are available, the classic one is downloaded if needed. Shows a message if that fails
bool prepare_card_back(Window* parent, const CardBack& back);

/// Let the user select a picture for a back, if there is no filename yet, and the part of it to use
bool choose_card_back_picture(Window* parent, CardBack& back, String& filename);
/// Let the user select the part of a picture to use for a back
bool crop_card_back_picture(Window* parent, CardBack& back, const String& filename);
/// Use another picture for the current back, or for a new one if that is the classic back. The user can choose one if the filename is empty
bool change_card_back_picture(Window* parent, CardBackLibrary& library, const String& filename);

/// Name of a back in a list
String card_back_label(const CardBack& back);

/// Show the window to make and change card backs. Returns the id of the back that was selected last
String show_card_backs_window(Window* parent, const String& id);

//+----------------------------------------------------------------------------+
//| Description:  Magic Set Editor - Program to make card games                |
//| Copyright:    (C) Twan van Laarhoven and the other MSE developers          |
//| License:      GNU General Public License 2 or later (see file COPYING)     |
//+----------------------------------------------------------------------------+

#pragma once

// ----------------------------------------------------------------------------- : Includes

#include <util/prec.hpp>
#include <gfx/image_slice.hpp>

class ImageSlicePreview;
class ImageSliceSelector;
class wxSpinEvent;
class wxSpinCtrl;
class wxColourPickerCtrl;
class wxColourPickerEvent;
DECLARE_POINTER_TYPE(AlphaMask);

// ----------------------------------------------------------------------------- : ImageSliceWindow

/// Dialog for selecting a slice of an image
class ImageSliceWindow : public wxDialog {
public:
  /// If crop is given then start with that, otherwise with what was used the last time for this image and card
  ImageSliceWindow(Window* parent, const Image& source, const String& filename, const String& cardname, const wxSize& target_size, const AlphaMask& target_mask, const PictureCrop* crop = nullptr);
  
  /// Return the sliced image
  Image getImage() const;
  /// Return the part that was chosen
  PictureCrop getCrop() const { return slice.getCrop(); }

  // --------------------------------------------------- : Previously Used Settings

  static map<String, String> previously_used_settings_path;  // map from cardname to filename
  static map<String, String> previous_results;               // map from cardname to the name of the resulting file in the set
  static map<pair<String, String>, PictureCrop> previously_used_settings_value; // map from filename+cardname pair to settings

  // --------------------------------------------------- : Data
private:
  // The slice we are extracting
  ImageSlice slice;
  String source_path;          ///< The filename of the source image (only used to find previously used settings)
  String card_name;            ///< The identification of the card we're on (only used to find previously used settings)
  // Gui items
  ImageSlicePreview*   preview;
  ImageSliceSelector*  selector;
  wxStaticText*        result_label;
  wxRadioBox*          size, *grid;
  wxSpinCtrl*          top, *left, *width, *height;
  wxCheckBox*          fix_aspect;
  wxCheckBox*          allow_outside;
  wxColourPickerCtrl*  background;
  wxSpinCtrl*          zoom, *zoom_x, *zoom_y;
  wxSizer*             zoom_sizer, *zoom_fixed, *zoom_free;
  wxCheckBox*          sharpen;
  wxSlider*            sharpen_amount;
  bool                 initialized; // is the gui initialized?
  
  // --------------------------------------------------- : Events
  DECLARE_EVENT_TABLE();
  
  void onOk                 (wxCommandEvent&);
  
  void onSize               (wxSizeEvent&);
  
  void onChangeSize         (wxCommandEvent&);
  void onChangeGrid         (wxCommandEvent&);
  void onChangeLeft         (wxCommandEvent&);
  void onChangeTop          (wxCommandEvent&);
  void onChangeWidth        (wxCommandEvent&);
  void onChangeHeight       (wxCommandEvent&);
  void onSelectionCenter    (wxCommandEvent&);
  void onChangeFixAspect    (wxCommandEvent&);
  void onChangeOutside      (wxCommandEvent&);
  void onChangeBackground   (wxColourPickerEvent&);
  void onChangeZoom         (wxSpinEvent&);
  void onChangeZoomX        (wxSpinEvent&);
  void onChangeZoomY        (wxSpinEvent&);
  void onChangeSharpen      (wxCommandEvent&);
  void onChangeSharpenAmount(wxScrollEvent&);
  
  // Something changed in the selector control, update controls and selection displays
  void onSliceChange(wxCommandEvent&);
  
  // --------------------------------------------------- : Updating
  
  // The manual controls were changed
  void onUpdateFromControl(PreferedProperty prefer = PREFER_NONE);
  // Update the values in the controls
  void updateControls();
};


// ----------------------------------------------------------------------------- : ImageSlicePreview

/// A preview of the sliced image
class ImageSlicePreview : public wxControl {
public:
  ImageSlicePreview(Window* parent, int id, ImageSlice& slice, const AlphaMask& mask, const int grid);
  
  /// Notify that the slice was updated
  void update();
  
  int grid;

  // --------------------------------------------------- : Data
private:
  Bitmap bitmap;
  ImageSlice& slice;
  const AlphaMask& mask;
  
  bool mouse_down;
  int mouseX = 0, mouseY = 0;     ///< starting mouse position
  wxRect start_selection; ///< selection in slice at start of dragging
  
  // --------------------------------------------------- : Events
  DECLARE_EVENT_TABLE();
  
  wxSize getBestSliceSize() const;
  wxSize DoGetBestSize() const override;
  
  void onLeftDown(wxMouseEvent&);
  void onLeftUp  (wxMouseEvent&);
  void onMotion  (wxMouseEvent&);
  void onLoseCapture(wxMouseCaptureLostEvent&);
  
  void onPaint(wxPaintEvent&);
  void draw(DC& dc);
};

// ----------------------------------------------------------------------------- : ImageSliceSelector

// A overview of the slicing of the image, allows to select the sliced area
class ImageSliceSelector : public wxControl {
public:
  ImageSliceSelector(Window* parent, int id, ImageSlice& slice);
  
  /// Notify that the slice was updated
  void update();
  
  // --------------------------------------------------- : Data
private:
  ImageSlice& slice;
  Bitmap bitmap, bitmap_no_sel;  ///< Bitmaps showing selection
  
  bool mouse_down;
  int mouseX = 0, mouseY = 0;      ///< starting mouse position
  int dragX = 0,  dragY = 0;      ///< corner that is being dragged
  wxRect start_selection;    ///< selection in slice at start of dragging
  wxRect view;               ///< Part of the source that is visible, larger than the source if the selection can be outside it
  double scale = 0.0;        ///< Amount the source image is scaled to fit in this control
  wxPoint origin;            ///< Position of the top left corner of the source image in this control
  static const int border = 8;
  
  // --------------------------------------------------- : Events
  DECLARE_EVENT_TABLE();
  
  void onLeftDown(wxMouseEvent&);
  void onLeftUp  (wxMouseEvent&);
  void onMotion  (wxMouseEvent&);
  void onLoseCapture(wxMouseCaptureLostEvent&);
  
  void onPaint(wxPaintEvent&);
  void onSize(wxSizeEvent&);
  
  // Is the mouse on a (scale) handle?
  bool onHandle(const wxMouseEvent& ev, int dx, int dy) const;
  // Is the mouse on any handle?
  bool onAnyHandle(const wxMouseEvent& ev, int* dxOut, int* dyOut) const;
  // Return the position of a handle, dx,dy in {-1,0,1}
  wxPoint handlePos(int dx, int dy) const;
  
  void draw(DC& dc);
  // Draw a handle, dx and dy indicate the side, can be {-1,0,1}
  void drawHandle(DC& dc, int dx, int dy);
  void createBitmap();
  /// Determine view, scale and origin
  void updateView();
  /// Convert a rectangle in the source image to coordinates in this control
  wxRect toControl(const wxRect& r) const;
  
  
};


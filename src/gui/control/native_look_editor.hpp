//+----------------------------------------------------------------------------+
//| Description:  Magic Set Editor - Program to make card games                |
//| Copyright:    (C) Twan van Laarhoven and the other MSE developers          |
//| License:      GNU General Public License 2 or later (see file COPYING)     |
//+----------------------------------------------------------------------------+

#pragma once

// ----------------------------------------------------------------------------- : Includes

#include <util/prec.hpp>
#include <gui/control/card_editor.hpp>
#include <set>

DECLARE_POINTER_TYPE(ExportTemplate);

// ----------------------------------------------------------------------------- : NativeLookEditor

/// A data editor with a platform native look
class NativeLookEditor : public DataEditor {
public:
  NativeLookEditor(Window* parent, int id, long style = wxBORDER_THEME);
  
  /// Uses a native look
  bool nativeLook() const override { return true; }
  Rotation getRotation() const override;
  
  void draw(DC& dc) override;
  void drawViewer(RotatedDC& dc, ValueViewer& v) override;
  
protected:
  // Best size doesn't really matter, as long as it is not too small
  wxSize DoGetBestSize() const override;
  void onInit() override;
  
  /// Resize the viewers so they match with this control
  virtual void resizeViewers();
  /// Where to draw the label of a viewer, relative to its bounding box
  virtual RealPoint labelPosition(const ValueViewer& v) const;
  /// How much room is there for the label? Longer ones are shortened
  virtual double labelWidth(const ValueViewer& v) const;
  /// Set the height of everything together, call this after resizing the viewers
  void updateScrollbar(int height);
  /// Move the child controls of the viewers to the current scroll position
  void moveControls();
  /// Space before the text of section headers
  virtual int headerIndent() const { return 0; }
  
private:
  static const int margin = 8; ///< Space around everything
  static const int vspace = 6; ///< Space between the boxes
  static const int label_margin = 12;
  int              label_width = 0;
  
  int cached_thumb_pos = 0;
  int cached_scroll = 0;
  
  DECLARE_EVENT_TABLE();
  
  void onSize(wxSizeEvent&);
  void onScroll(wxScrollWinEvent&);
  void onMouseWheel(wxMouseEvent&);
  void scrollTo(int direction, int pos);
};


// ----------------------------------------------------------------------------- : SetInfoEditor

/// Editor for set.data
class SetInfoEditor : public NativeLookEditor {
public:
  SetInfoEditor(Window* parent, int id, long style = wxBORDER_THEME);
  
  Package& getStylePackage() const override;
protected:
  void onChangeSet() override;
};

// ----------------------------------------------------------------------------- : StylingEditor

/// Editor for styling data
class StylingEditor : public NativeLookEditor {
public:
  StylingEditor(Window* parent, int id, long style = wxBORDER_THEME);
  
  /// Show the styling for given stylesheet in the editor
  void showStylesheet(const StyleSheetP& stylesheet);
  /// Show the styling for given card
  void showCard(const CardP& card);
  /// Only show the options that contain all these words
  void setOptionFilter(const String& filter);
  /// Also show the options for fine tuning?
  void showAll(bool all);
protected:
  void onChangeSet() override;
  void onInit() override;
  void resizeViewers() override;
  void drawViewer(RotatedDC& dc, ValueViewer& v) override;
  int headerIndent() const override;
private:
  DECLARE_EVENT_TABLE();
  
  bool             all = false;
  vector<String>   filter_words;  ///< In lower case
  std::set<String> open_sections; ///< Names of the headers that have the options below them shown
  
  void onLeftDown(wxMouseEvent&);
  /// Does this field match the filter?
  bool matchesFilter(const Field& field) const;
  /// Determine which options are hidden, because their section is closed or because of the filter
  void updateHidden();
};

// ----------------------------------------------------------------------------- : ExportOptionsEditor

/// Editor for export options
class ExportOptionsEditor : public NativeLookEditor {
public:
  ExportOptionsEditor(Window* parent, int id, long style = wxBORDER_THEME);
  
  /// Show the options for given export template
  void showExport(const ExportTemplateP& export_template);
  
  Package& getStylePackage() const override;
private:
  ExportTemplateP export_template;
};


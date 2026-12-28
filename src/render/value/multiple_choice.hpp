//+----------------------------------------------------------------------------+
//| Description:  Magic Set Editor - Program to make card games                |
//| Copyright:    (C) Twan van Laarhoven and the other MSE developers          |
//| License:      GNU General Public License 2 or later (see file COPYING)     |
//+----------------------------------------------------------------------------+

#pragma once

// ----------------------------------------------------------------------------- : Includes

#include <util/prec.hpp>
#include <render/value/viewer.hpp>
#include <data/field/multiple_choice.hpp>

// ----------------------------------------------------------------------------- : MultipleChoiceValueViewer

/// Viewer that displays a multiple choice value
class MultipleChoiceValueViewer : public ValueViewer {
public:
  DECLARE_VALUE_VIEWER(MultipleChoice) : ValueViewer(parent,style), item_height(0) {}
  
  bool prepare(RotatedDC& dc) override;
  void draw(RotatedDC& dc) override;
  void onStyleChange(int) override;
protected:
  double item_height; ///< Height of a single item, or 0 if non uniform
  /// Are all choices shown with a checkbox? In the native look a long list takes up too much space, that is a menu instead
  bool isChecklist() const;
private:
  /// Draw the selected choices as text on a single line
  void drawSummary(RotatedDC& dc);
  void drawChoice(RotatedDC& dc, RealPoint& pos, const String& choice, bool active = true);
};


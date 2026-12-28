//+----------------------------------------------------------------------------+
//| Description:  Magic Set Editor - Program to make card games                |
//| Copyright:    (C) Twan van Laarhoven and the other MSE developers          |
//| License:      GNU General Public License 2 or later (see file COPYING)     |
//+----------------------------------------------------------------------------+

#pragma once

// ----------------------------------------------------------------------------- : Includes

#include <util/prec.hpp>
#include <gui/control/native_look_editor.hpp>

// ----------------------------------------------------------------------------- : CardLookEditor

/// Menus with a label for the colors and other choices on a card.
/** On the card itself these are hard to find, because they look like a part of the frame */
class CardLookEditor : public NativeLookEditor {
public:
  CardLookEditor(Window* parent, int id);
  
  void showCard(const CardP& card);
  
  /// Show all choices instead of only the most important ones?
  void showAll(bool all);
  /// Are there choices that are only shown after showAll(true)?
  bool hasMore() const { return has_more; }
  
protected:
  void onChangeSet() override;
  void onAction(const Action&, bool undone) override;
  void resizeViewers() override;
  RealPoint labelPosition(const ValueViewer& v) const override;
  double labelWidth(const ValueViewer& v) const override;
  wxSize DoGetBestSize() const override;
  
private:
  static const int COLUMNS = 3;
  static const int MAX_VISIBLE_ROWS = 3; ///< Scroll when there are more, to leave room for the card
  
  bool             all = false;
  bool             has_more = false;
  bool             update_pending = false;
  vector<FieldP>   fields; ///< The fields that are shown, in order
  /// Styles for the fields. Not those of the stylesheet, because they are for a position on the card
  IndexMap<FieldP,StyleP> styles;
  
  /// Determine which fields to show for the current card
  vector<FieldP> chooseFields();
  /// Changing a value can show or hide other fields
  void updateFields();
  /// Show no card at all
  void clear();
  int rowCount() const;
  double boxHeight() const;
  double rowHeight() const;
};

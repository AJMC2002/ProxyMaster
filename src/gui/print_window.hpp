//+----------------------------------------------------------------------------+
//| Description:  Magic Set Editor - Program to make card games                |
//| Copyright:    (C) Twan van Laarhoven and the other MSE developers          |
//| License:      GNU General Public License 2 or later (see file COPYING)     |
//+----------------------------------------------------------------------------+

#pragma once

// ----------------------------------------------------------------------------- : Includes

#include <util/prec.hpp>
#include <util/reflect.hpp>
#include <util/real_point.hpp>
#include <gui/card_select_window.hpp>
#include <data/set.hpp>
#include <data/settings.hpp>
#include <data/stylesheet.hpp>

DECLARE_POINTER_TYPE(Set);
DECLARE_POINTER_TYPE(PrintJob);

// ----------------------------------------------------------------------------- : Job

class PrintJob : public IntrusivePtrBase<PrintJob> {
public:
  PrintJob(const SetP& set, const vector<CardP>& cards)
    : set(set), cards(cards)
    , spacing(settings.print_spacing), bleed(settings.print_bleed), cutter_lines(settings.print_cutter_lines), card_back(settings.print_card_back) {
    default_size_mm.width  = set->stylesheet->card_width  * 25.4 / set->stylesheet->card_dpi;
    default_size_mm.height = set->stylesheet->card_height * 25.4 / set->stylesheet->card_dpi;

    threshold_top = 0.75 * default_size_mm.width;
    threshold_bottom = 0.1;
    threshold_size = RealSize(0.03 * default_size_mm.width, 0.03 * default_size_mm.height);
  }
  
  SetP set;
  vector<CardP> cards;      ///< Cards selected by the user for print, multiple times if there should be more copies
  double spacing;           ///< Space between cards in millimetres
  double bleed;             ///< Size of the bleed edge in millimetres
  CutterLinesType cutter_lines;
  String card_back;         ///< Id of the back to print on the other side of the paper, or empty for none
  RealSize default_size_mm; ///< Size of a card with the default stylesheet in millimetres, without bleed

  // align cards that are at most this far appart in millimeters
  double threshold_top;
  // consider cards that are this close to already be aligned
  double threshold_bottom;
  // snap cards that are within this to the default size
  RealSize threshold_size;

  struct CardLayout {
    CardLayout(const CardP& card, const RealSize& size_mm, const RealSize& size_px, double bleed_size_px, Radians rotation)
    : card(card), size_mm(size_mm), size_px(size_px), bleed_size_px(bleed_size_px), rot(rotation) {}

    CardP card;
    RealSize size_mm;
    RealSize size_px;
    double bleed_size_px;
    Radians rot;
    RealSize pos;
    CardP other_face; ///< For double faced cards: what to print on the other side of the paper instead of the card back
  };

  /// Lay out the cards on pages of the given size, this can be done again for another size
  void init(const RealSize& page_size);

  RealSize page_size;                      ///< Size of a page in millimetres
  vector<vector<CardLayout>> card_layouts; ///< Sizes of the cards, from widest to narrowest. The two faces of a card are kept together
  vector<vector<CardLayout>> page_layouts; ///< The CardLayout grouped by page
  vector<RealSize> page_margins;           ///< The empty space on the sides of the pages
  bool cards_too_big = false;              ///< Are there cards that don't fit on a page? They are not printed

  /// Number of cards on all pages together
  size_t cardCount() const;
  /// Number of pages, also counting those for the backs
  size_t pageCount() const { return page_layouts.size() * (card_back.empty() ? 1 : 2); }

  /// Calculate the width and height of a card in millimeters
  CardLayout measure_card(const CardP& card);

private:
  // calculate the width and height of each card in millimeters
  void measure_cards();
  // calculate where the cards go on the pages
  void layout_cards();
  // if two cards are almost aligned, align them
  void align_cards();
  // center the cards on the middle of each page
  void center_cards();
};

// ----------------------------------------------------------------------------- : Printing

/// Let the user choose cards and settings, and then print the cards
void print_set(Window* parent, const SetP& set, const ExportCardSelectionChoices& choices);

/// Let the user choose cards and settings, and then show a print preview
void print_preview(Window* parent, const SetP& set, const ExportCardSelectionChoices& choices);

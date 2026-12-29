//+----------------------------------------------------------------------------+
//| Description:  Magic Set Editor - Program to make card games                |
//| Copyright:    (C) Twan van Laarhoven and the other MSE developers          |
//| License:      GNU General Public License 2 or later (see file COPYING)     |
//+----------------------------------------------------------------------------+

// ----------------------------------------------------------------------------- : Includes

#include <util/prec.hpp>
#include <gui/print_window.hpp>
#include <gui/card_backs_window.hpp>
#include <gui/card_select_window.hpp>
#include <gui/util.hpp>
#include <data/set.hpp>
#include <data/card.hpp>
#include <data/card_back_files.hpp>
#include <data/stylesheet.hpp>
#include <render/card/viewer.hpp>
#include <gfx/gfx.hpp>
#include <wx/display.h>
#include <wx/paper.h>
#include <wx/print.h>
#include <wx/spinctrl.h>
#include <unordered_map>
#include <unordered_set>
#ifdef __GLIBC__
  #include <langinfo.h>
  #include <locale.h>
#endif

// ----------------------------------------------------------------------------- : Layout

void PrintJob::init(const RealSize& page_size) {
  this->page_size = page_size;
  card_layouts.clear();
  page_layouts.clear();
  page_margins.clear();
  cards_too_big = false;
  if (cards.empty()) return;
  measure_cards();
  layout_cards();
  align_cards();
  center_cards();
}

size_t PrintJob::cardCount() const {
  size_t count = 0;
  FOR_EACH_CONST(page_layout, page_layouts) count += page_layout.size();
  return count;
}

void PrintJob::measure_cards() {
  unordered_map<CardP, int> copies;
  FOR_EACH(card, cards) copies[card]++;
  unordered_set<CardP> already_measured_cards;
  FOR_EACH(card, cards) {
    if (!already_measured_cards.insert(card).second) continue;
    vector<CardLayout> faces;
    int count = copies[card];
    pair<CardP, CardP> front_back = card->getFrontFaceBackFacePair(*set); // we assume that if you want to print one side, you also want to print the other, so we look for it in the entire set instead of just the given cards
    const CardP& other_face = front_back.first == card ? front_back.second : front_back.first;
    if (other_face && already_measured_cards.insert(other_face).second) {
      faces.push_back(measure_card(front_back.first));
      const CardLayout back_face = measure_card(front_back.second);
      const RealSize& front_size = faces.back().size_mm;
      // the other face must fit in the same place on the other side of the paper
      const bool fits = back_face.size_mm.width < front_size.width + 0.01 && back_face.size_mm.height < front_size.height + 0.01;
      if (!card_back.empty() && fits) faces.back().other_face = front_back.second;
      else faces.push_back(back_face);
      count = max(count, copies[other_face]);
    } else {
      faces.push_back(measure_card(card));
    }
    card_layouts.insert(card_layouts.end(), count, faces);
  }
  // put the widest cards first, and otherwise keep the order of the set
  std::stable_sort(card_layouts.begin(), card_layouts.end(), [](const vector<CardLayout>& a, const vector<CardLayout>& b) {
    return a.front().size_mm.width > b.front().size_mm.width;
  });
}
PrintJob::CardLayout PrintJob::measure_card(const CardP& card) {
  // initial measure
  const StyleSheet& stylesheet = set->stylesheetFor(card);
  RealSize size_mm(stylesheet.card_width * 25.4 / stylesheet.card_dpi, stylesheet.card_height * 25.4 / stylesheet.card_dpi);
  RealSize size_px(stylesheet.card_width,                              stylesheet.card_height);
  // check if we need to rotate to align best to default card height
  Radians rotation = 0.0;
  if (abs(size_mm.width - default_size_mm.height) < abs(size_mm.height - default_size_mm.height)) {
    swap(size_mm.width, size_mm.height);
    swap(size_px.width, size_px.height);
    rotation = rad90;
  }
  // snap to default_size_mm if we are close
  if (abs(size_mm.width  - default_size_mm.width)  < threshold_size.width)  size_mm.width  = default_size_mm.width;
  if (abs(size_mm.height - default_size_mm.height) < threshold_size.height) size_mm.height = default_size_mm.height;
  // add bleed
  double bleed_size_px = 0.0;
  if (!almost_equal(bleed, 0.0)) {
    bleed_size_px = stylesheet.card_dpi * bleed / 25.4;
    size_mm = RealSize(size_mm.width + 2 * bleed, size_mm.height + 2 * bleed);
    size_px = RealSize(size_px.width + 2 * bleed_size_px, size_px.height + 2 * bleed_size_px);
  }
  return CardLayout(card, size_mm, size_px, bleed_size_px, rotation);
}

void PrintJob::layout_cards() {
  page_layouts.push_back(vector<CardLayout>());
  double row_top = 0.0, row_height = 0.0, row_width = 0.0;
  vector<bool> already_laidout(card_layouts.size(), false);
  size_t remaining = card_layouts.size();
  while (true) {
    // try to find a card that will fit on the current row, together with its other face
    for (size_t i = 0; i < card_layouts.size(); ++i) {
      if (already_laidout[i]) continue;
      vector<CardLayout>& faces = card_layouts[i];
      double width = -spacing, height = 0.0;
      FOR_EACH(layout, faces) {
        width += layout.size_mm.width + spacing;
        height = max(height, layout.size_mm.height);
      }
      if (width  + row_width >= page_size.width)  continue;
      if (height + row_top   >= page_size.height) continue;
      // the card fits
      FOR_EACH(layout, faces) {
        layout.pos.width  = row_width;
        layout.pos.height = row_top;
        page_layouts.back().push_back(layout);
        // move to next spot on the row
        row_width += layout.size_mm.width + spacing;
      }
      row_height = max(row_height, height + spacing);
      already_laidout[i] = true;
      if (--remaining == 0) return;
      goto continue_outer;
    }
    // no card fits
    if (row_top == 0.0 && row_height == 0.0 && row_width == 0.0) {
      // none of the remaining cards can fit on an empty page, return
      page_layouts.pop_back();
      cards_too_big = true;
      return;
    }
    if (row_height == 0.0 && row_width == 0.0) {
      // none of the remaining cards can fit on an empty row, create a new page
      page_layouts.push_back(vector<CardLayout>());
      row_top = 0.0;
      continue;
    }
    // none of the remaining cards can fit on this row, create a new row
    row_top += row_height;
    row_width = row_height = 0.0;
  continue_outer:;
  }
}

void PrintJob::align_cards() {
  // for each page
  for (int p = 0; p < page_layouts.size(); ++p) {
    vector<CardLayout>& page_layout = page_layouts[p];
    // for each card on the page
    for (int max = 0, j = 0; j < page_layout.size(); ++max, ++j) {
      if (max > 100) {
        queue_message(MESSAGE_WARNING, _("DEBUG: large amount of iterations when aligning cards for print"));
        break;
      }
      double x = page_layout[j].pos.width;
      double y = page_layout[j].pos.height;
      // if another card is almost aligned
      for (size_t i = 0; i < page_layout.size(); ++i) {
        if (i == j) continue;
        double difference = page_layout[i].pos.width - x;
        if (threshold_bottom < difference && difference <= threshold_top) {
          // get the card, and all cards to the right on the same row
          vector<int> cards;
          cards.push_back(j);
          for (int h = 0; h < page_layout.size(); ++h) {
            if (h == j) continue;
            double difference_x =     page_layout[h].pos.width  - x;
            double difference_y = abs(page_layout[h].pos.height - y);
            if (difference_y < threshold_bottom && difference_x > threshold_bottom) {
              cards.push_back(h);
            }
          }
          // check if all these cards can be moved to the right
          bool can_move = true;
          for (int h = 0; h < cards.size(); ++h) {
            if (page_layout[cards[h]].pos.width + page_layout[cards[h]].size_mm.width + difference > page_size.width) {
              can_move = false;
              break;
            }
          }
          // move the cards
          if (can_move) {
            for (int h = 0; h < cards.size(); ++h) {
              page_layout[cards[h]].pos.width += difference;
            }
            j = -1; // restart, new cards may be in range now
            goto continue_outer;
          }
        }
      }
    continue_outer:;
    }
  }
}

void PrintJob::center_cards() {
  for (int p = 0; p < page_layouts.size(); ++p) {
    vector<CardLayout>& page_layout = page_layouts[p];
    RealSize page_margin(0.0, 0.0);
    for (size_t i = 0; i < page_layout.size(); ++i) {
      double width  = page_layout[i].pos.width  + page_layout[i].size_mm.width;
      double height = page_layout[i].pos.height + page_layout[i].size_mm.height;
      if (page_margin.width  < width)  page_margin.width  = width;
      if (page_margin.height < height) page_margin.height = height;
    }
    page_margin.width  = (page_size.width  - page_margin.width)  / 2;
    page_margin.height = (page_size.height - page_margin.height) / 2;
    page_margins.push_back(page_margin);
    for (size_t i = 0; i < page_layout.size(); ++i) {
      page_layout[i].pos.width  += page_margin.width;
      page_layout[i].pos.height += page_margin.height;
    }
  }
}

// ----------------------------------------------------------------------------- : Printout

/// The size of the paper, GetPageSizeMM is rounded to whole millimeters
static RealSize page_size_mm(const wxPrintout& printout) {
  int width, height, ppi_x, ppi_y;
  printout.GetPageSizePixels(&width, &height);
  printout.GetPPIPrinter(&ppi_x, &ppi_y);
  return RealSize(width * 25.4 / ppi_x, height * 25.4 / ppi_y);
}

/// A printout object specifying how to print a specified set of cards
class CardsPrintout : public wxPrintout {
public:
  CardsPrintout(PrintJobP const& job);
  /// Number of pages, and something else I don't understand...
  void GetPageInfo(int* pageMin, int* pageMax, int* pageFrom, int* pageTo) override;
  /// Again, 'number of pages', strange wx interface
  bool HasPage(int page) override;
  /// Determine the layout
  void OnPreparePrinting() override;
  /// Print a page
  bool OnPrintPage(int page) override;
  
private:
  PrintJobP job; ///< Cards to print
  DataViewer viewer;
  RealSize printer_px_per_mm;
  // The last drawn card, copies of a card come directly after each other
  CardP last_card;
  Bitmap last_bitmap;
  
  int pageCount() {
    return (int)job->pageCount();
  }
  
  /// Draw cutter lines in the page margins, corresponding to the edges of cards
  void drawCutterLines(DC& dc, PrintJobP& job, int page);
  static constexpr double CUTTER_LINE_SIZE_MM = 8.0;
  /// Draw cards according to their CardLayout info
  void drawCards      (DC& dc, PrintJobP& job, int page);
  void drawCard       (DC& dc, const PrintJob::CardLayout& card_layout);
  /// Draw the other side of a page. The paper is turned over like the page of a book
  void drawBacks      (DC& dc, int sheet);
  Image  back_image;  ///< The card back
  Bitmap back_bitmap; ///< The same at the size of the last card
};

/// Repeat the pixels on the edge of an image to make it larger
static Image extend_edges(const Image& image, int border) {
  const int width = image.GetWidth(), height = image.GetHeight();
  Image out(width + 2 * border, height + 2 * border, false);
  Byte* to = out.GetData();
  for (int y = 0; y < out.GetHeight(); ++y) {
    for (int x = 0; x < out.GetWidth(); ++x, to += 3) {
      const int from_x = min(width - 1, max(0, x - border)), from_y = min(height - 1, max(0, y - border));
      std::copy_n(image.GetData() + 3 * ((size_t)from_y * width + from_x), 3, to);
    }
  }
  return out;
}

CardsPrintout::CardsPrintout(PrintJobP const& job)
  : job(job)
{
  viewer.setSet(job->set);
}

void CardsPrintout::GetPageInfo(int* page_min, int* page_max, int* page_from, int* page_to) {
  *page_from = *page_min = 1;
  *page_to   = *page_max = pageCount();
}

bool CardsPrintout::HasPage(int page) {
  return page >= 1 && page <= pageCount(); // page number is 1 based
}

void CardsPrintout::OnPreparePrinting() {
  // The user can choose another paper size in the print dialog
  job->init(page_size_mm(*this));
  if (job->cards_too_big) queue_message(MESSAGE_WARNING, _ERROR_("cards bigger than page"));
}

bool CardsPrintout::OnPrintPage(int page) {
  if (!HasPage(page)) return false;
  DC& dc = *GetDC();
  // page size in pixels
  int page_width_px, page_height_px;
  dc.GetSize(&page_width_px, &page_height_px);
  // scale factor (pixels per mm)
  printer_px_per_mm = RealSize(page_width_px / job->page_size.width, page_height_px / job->page_size.height);
  if (!job->card_back.empty()) {
    // each sheet has two pages
    const int sheet = (page + 1) / 2;
    if (page % 2 == 0) {
      drawBacks(dc, sheet);
      return true;
    }
    page = sheet;
  }
  // print the cards that belong on this page
  if (job->cutter_lines != CUTTER_NONE) drawCutterLines(dc, job, page);
  drawCards(dc, job, page);
  return true;
}

void CardsPrintout::drawCards(DC& dc, PrintJobP& job, int page) {
  FOR_EACH(card_layout, job->page_layouts[page - 1]) {
    drawCard(dc, card_layout);
  }
  dc.SetDeviceOrigin(0, 0);
}
void CardsPrintout::drawBacks(DC& dc, int sheet) {
  if (!back_image.IsOk()) back_image = render_card_back(job->card_back);
  FOR_EACH_CONST(card_layout, job->page_layouts[sheet - 1]) {
    const RealSize pos(job->page_size.width - card_layout.pos.width - card_layout.size_mm.width, card_layout.pos.height);
    if (card_layout.other_face) {
      PrintJob::CardLayout other = job->measure_card(card_layout.other_face);
      // in the middle, if the faces don't have the same size
      other.pos.width  = pos.width  + (card_layout.size_mm.width  - other.size_mm.width)  / 2;
      other.pos.height = pos.height + (card_layout.size_mm.height - other.size_mm.height) / 2;
      drawCard(dc, other);
      continue;
    }
    if (!back_image.IsOk()) continue;
    const int width = lround(printer_px_per_mm.width * card_layout.size_mm.width), height = lround(printer_px_per_mm.height * card_layout.size_mm.height);
    if (!back_bitmap.IsOk() || back_bitmap.GetWidth() != width || back_bitmap.GetHeight() != height) {
      const int bleed = lround(printer_px_per_mm.width * job->bleed);
      const int inner_width = max(1, width - 2 * bleed), inner_height = max(1, height - 2 * bleed);
      const bool wide = inner_width > inner_height;
      Image image = wide ? resample(back_image, inner_height, inner_width).Rotate90() : resample(back_image, inner_width, inner_height);
      if (bleed > 0) image = extend_edges(image, bleed);
      back_bitmap = Bitmap(image);
    }
    dc.SetDeviceOrigin(int(printer_px_per_mm.width * pos.width), int(printer_px_per_mm.height * pos.height));
    dc.DrawBitmap(back_bitmap, 0, 0);
  }
  dc.SetDeviceOrigin(0, 0);
}

void CardsPrintout::drawCard(DC& dc, const PrintJob::CardLayout& card_layout) {
  // upscale to printer dpi
  RealPoint scale(printer_px_per_mm.width  * card_layout.size_mm.width  / card_layout.size_px.width,
                  printer_px_per_mm.height * card_layout.size_mm.height / card_layout.size_px.height);
  int bleed = lround(card_layout.bleed_size_px * scale.x);
  int width = lround(card_layout.size_px.width * scale.x), height = lround(card_layout.size_px.height * scale.y);
  dc.SetDeviceOrigin(int(printer_px_per_mm.width * card_layout.pos.width), int(printer_px_per_mm.height * card_layout.pos.height));
  if (card_layout.card == last_card && last_bitmap.GetWidth() == width && last_bitmap.GetHeight() == height) {
    dc.DrawBitmap(last_bitmap, 0, 0);
    return;
  }
  // render card to its own dc
  wxBitmap buffer(width, height, 32);
  wxMemoryDC bufferDC;
  bufferDC.SelectObject(buffer);
  clearDC(bufferDC,*wxWHITE_BRUSH);
  RotatedDC rdc(bufferDC, card_layout.rot, RealRect(0, 0, card_layout.size_px.width, card_layout.size_px.height), scale.x, QUALITY_AA, ROTATION_ATTACH_TOP_LEFT);
  if (is_rad90(card_layout.rot)) bufferDC.SetDeviceOrigin(bleed, height - width - 1 - bleed); // I don't understand why this is needed
  else bufferDC.SetDeviceOrigin(bleed, bleed);
  viewer.setCard(card_layout.card);
  viewer.draw(rdc, *wxWHITE);
  bufferDC.SetDeviceOrigin(0,0);
  /// add print bleed edge
  if (bleed > 0) {
    // otherwise the white corners would still be visible after cutting
    color_rounded_corners(bufferDC, wxRect(bleed, bleed, width - 2 * bleed - 1, height - 2 * bleed - 1));
    auto left_rect = wxRect(bleed + 1, bleed, bleed, height - 2 * bleed);
    Image left_border = bufferDC.GetAsBitmap(&left_rect).ConvertToImage();
    bufferDC.DrawBitmap(left_border.Mirror(true), 0, bleed);
    auto right_rect = wxRect(width - 2 * bleed - 1, bleed, bleed, height - 2 * bleed);
    Image right_border = bufferDC.GetAsBitmap(&right_rect).ConvertToImage();
    bufferDC.DrawBitmap(right_border.Mirror(true), width - bleed - 1, bleed);
    auto top_rect = wxRect(0, bleed + 1, width, bleed);
    Image top_border = bufferDC.GetAsBitmap(&top_rect).ConvertToImage();
    bufferDC.DrawBitmap(top_border.Mirror(false), 0, 0);
    auto bottom_rect = wxRect(0, height - 2 * bleed - 1, width, bleed);
    Image bottom_border = bufferDC.GetAsBitmap(&bottom_rect).ConvertToImage();
    bufferDC.DrawBitmap(bottom_border.Mirror(false), 0, height - bleed - 1);
  }
  // render card dc to page dc
  bufferDC.SelectObject(wxNullBitmap);
  dc.DrawBitmap(buffer, 0, 0);
  last_card = card_layout.card;
  last_bitmap = buffer;
}

void CardsPrintout::drawCutterLines(DC& dc, PrintJobP& job, int page) {
  const vector<PrintJob::CardLayout>& page_layouts = job->page_layouts[page - 1];
  const RealSize& page_margin = job->page_margins[page - 1];
  double page_width = job->page_size.width, page_height = job->page_size.height;
  wxPen pen(wxColour(0, 0, 0), 2, wxPENSTYLE_SOLID);
  pen.SetQuality(wxPEN_QUALITY_HIGH);
  dc.SetPen(pen);
  // vertical
  int v_bleed = printer_px_per_mm.width * job->bleed;
  for (size_t i = 0; i < page_layouts.size(); ++i) {
    double left_line  = page_layouts[i].pos.width;
    double right_line = left_line + page_layouts[i].size_mm.width;
    bool draw_left_line  = true;
    bool draw_right_line = true;
    if (job->cutter_lines == CUTTER_NO_INTERSECTION) {
      // check if another card is in the way of this cutter line
      for (int j = 0; j < page_layouts.size(); ++j) {
        if (i == j) continue;
        double other_left_line = page_layouts[j].pos.width;
        double other_right_line = other_left_line + page_layouts[j].size_mm.width;
        if (draw_left_line  && left_line  - other_left_line > job->threshold_bottom && other_right_line - left_line  > job->threshold_bottom) {
          draw_left_line = false;
          if (!draw_right_line) break;
        }
        if (draw_right_line && right_line - other_left_line > job->threshold_bottom && other_right_line - right_line > job->threshold_bottom) {
          draw_right_line = false;
          if (!draw_left_line) break;
        }
      }
    }
    if (draw_left_line) {
      int left = printer_px_per_mm.width * left_line;
      dc.DrawLine(wxPoint(left  + v_bleed, 0.0),
                  wxPoint(left  + v_bleed, printer_px_per_mm.height * CUTTER_LINE_SIZE_MM));
      dc.DrawLine(wxPoint(left  + v_bleed, printer_px_per_mm.height * page_height),
                  wxPoint(left  + v_bleed, printer_px_per_mm.height * (page_height - CUTTER_LINE_SIZE_MM)));
    }
    if (draw_right_line) {
      int right = printer_px_per_mm.width * right_line;
      dc.DrawLine(wxPoint(right - v_bleed, 0.0),
                  wxPoint(right - v_bleed, printer_px_per_mm.height * CUTTER_LINE_SIZE_MM));
      dc.DrawLine(wxPoint(right - v_bleed, printer_px_per_mm.height * page_height),
                  wxPoint(right - v_bleed, printer_px_per_mm.height * (page_height - CUTTER_LINE_SIZE_MM)));
    }
  }
  // horizontal
  int h_bleed = printer_px_per_mm.height * job->bleed;
  for (size_t i = 0; i < page_layouts.size(); ++i) {
    double top_line  = page_layouts[i].pos.height;
    double bottom_line = top_line + page_layouts[i].size_mm.height;
    bool draw_top_line  = true;
    bool draw_bottom_line = true;
    if (job->cutter_lines == CUTTER_NO_INTERSECTION) {
      // check if another card is in the way of this cutter line
      for (int j = 0; j < page_layouts.size(); ++j) {
        if (i == j) continue;
        double other_top_line = page_layouts[j].pos.height;
        double other_bottom_line = other_top_line + page_layouts[j].size_mm.height;
        if (draw_top_line    && top_line    - other_top_line > job->threshold_bottom && other_bottom_line - top_line    > job->threshold_bottom) {
          draw_top_line = false;
          if (!draw_bottom_line) break;
        }
        if (draw_bottom_line && bottom_line - other_top_line > job->threshold_bottom && other_bottom_line - bottom_line > job->threshold_bottom) {
          draw_bottom_line = false;
          if (!draw_top_line) break;
        }
      }
    }
    if (draw_top_line) {
      int top = printer_px_per_mm.height * top_line;
      dc.DrawLine(wxPoint(0.0,                                                          top    + h_bleed),
                  wxPoint(printer_px_per_mm.width * CUTTER_LINE_SIZE_MM,                top    + h_bleed));
      dc.DrawLine(wxPoint(printer_px_per_mm.width * page_width,                         top    + h_bleed),
                  wxPoint(printer_px_per_mm.width * (page_width - CUTTER_LINE_SIZE_MM), top    + h_bleed));
    }
    if (draw_bottom_line) {
      int bottom = printer_px_per_mm.height * bottom_line;
      dc.DrawLine(wxPoint(0.0,                                                          bottom - h_bleed),
                  wxPoint(printer_px_per_mm.width * CUTTER_LINE_SIZE_MM,                bottom - h_bleed));
      dc.DrawLine(wxPoint(printer_px_per_mm.width * page_width,                         bottom - h_bleed),
                  wxPoint(printer_px_per_mm.width * (page_width - CUTTER_LINE_SIZE_MM), bottom - h_bleed));
    }
  }
}

// ----------------------------------------------------------------------------- : Test page

/// Prints a ruler and the outline of a card, to check that the printer doesn't change the size
class TestPagePrintout : public wxPrintout {
public:
  TestPagePrintout(const RealSize& card_size_mm)
    : wxPrintout(_TITLE_("test page")), card_size_mm(card_size_mm) {}
  void GetPageInfo(int* page_min, int* page_max, int* page_from, int* page_to) override {
    *page_min = *page_max = *page_from = *page_to = 1;
  }
  bool OnPrintPage(int page) override;
  
private:
  RealSize card_size_mm;
  static constexpr int RULER_SIZE_MM = 100;
};

bool TestPagePrintout::OnPrintPage(int) {
  DC& dc = *GetDC();
  RealSize page = page_size_mm(*this);
  double px_per_mm = dc.GetSize().GetWidth() / page.width;
  auto px = [px_per_mm](double mm) { return (int)lround(mm * px_per_mm); };
  // text of 4mm high, the size in points depends on the kind of dc
  wxFont font = *wxNORMAL_FONT;
  dc.SetFont(font);
  font.SetFractionalPointSize(font.GetFractionalPointSize() * px(4) / max(1, dc.GetCharHeight()));
  dc.SetFont(font);
  dc.SetTextForeground(*wxBLACK);
  dc.SetPen(wxPen(*wxBLACK, max(1, px(0.2))));
  dc.SetBrush(*wxTRANSPARENT_BRUSH);
  // outline of a card
  double left = (page.width - card_size_mm.width) / 2, top = 40;
  wxRect card(px(left), px(top), px(card_size_mm.width), px(card_size_mm.height));
  dc.DrawRectangle(card);
  dc.DrawLabel(_LABEL_("test page card"), card, wxALIGN_CENTER);
  // ruler
  left = (page.width - RULER_SIZE_MM) / 2;
  top += card_size_mm.height + 25;
  dc.DrawLine(px(left), px(top), px(left + RULER_SIZE_MM), px(top));
  for (int i = 0; i <= RULER_SIZE_MM; ++i) {
    double size = i % 10 == 0 ? 6 : i % 5 == 0 ? 4 : 2;
    dc.DrawLine(px(left + i), px(top), px(left + i), px(top - size));
    if (i % 10 == 0) {
      wxRect label(px(left + i - 5), px(top - 12), px(10), px(5));
      dc.DrawLabel(String::Format(_("%d"), i), label, wxALIGN_CENTER);
    }
  }
  dc.DrawLabel(_LABEL_("test page ruler"), wxRect(0, px(top + 6), px(page.width), px(30)), wxALIGN_CENTER_HORIZONTAL | wxALIGN_TOP);
  return true;
}

// ----------------------------------------------------------------------------- : Paper and print dialog

/// The paper sizes that can be chosen, in the order of PrintPaperType, starting from PRINT_PAPER_A4
static const wxPaperSize PRINT_PAPERS[] = {wxPAPER_A4, wxPAPER_LETTER};

/// The paper size to start with
static PrintPaperType default_paper() {
  if (settings.print_paper != PRINT_PAPER_SYSTEM) return settings.print_paper;
  #ifdef __GLIBC__
    // ask for the locale from the environment, the app itself doesn't switch to it
    if (locale_t system_locale = newlocale(LC_PAPER_MASK, "", nullptr)) {
      // the value is stored in the pointer itself
      int height = (int)reinterpret_cast<intptr_t>(nl_langinfo_l(_NL_PAPER_HEIGHT, system_locale));
      freelocale(system_locale);
      if (height == 279) return PRINT_PAPER_LETTER;
    }
  #endif
  return PRINT_PAPER_A4;
}

static wxPrintPaperType& paper_type(PrintPaperType paper) {
  return *wxThePrintPaperDatabase->FindPaperType(PRINT_PAPERS[paper - PRINT_PAPER_A4]);
}

/// Settings for the print dialog
/** Page numbers have to be set explicitly, because they start at 0 by default with GTK.
 *  Then there would be an extra page before the first one, and the last page would not be printed.
 */
static wxPrintDialogData make_print_dialog_data(PrintPaperType paper) {
  wxPrintDialogData data;
  data.SetMinPage(1);
  data.SetMaxPage(9999); // the actual number of pages is only known after the paper size has been chosen
  data.GetPrintData().SetPaperId(paper_type(paper).GetId());
  return data;
}

/// Show the print dialog, and print. Remembers the paper size if the user changes it there
static void print(Window* parent, wxPrintout& printout, PrintPaperType paper) {
  wxPrintDialogData data = make_print_dialog_data(paper);
  wxPrinter printer(&data);
  if (!printer.Print(parent, &printout, true)) return;
  wxPaperSize used = printer.GetPrintDialogData().GetPrintData().GetPaperId();
  if (used == wxPAPER_A4)     settings.print_paper = PRINT_PAPER_A4;
  if (used == wxPAPER_LETTER) settings.print_paper = PRINT_PAPER_LETTER;
}

// ----------------------------------------------------------------------------- : PrintWindow

/// Window to choose which cards to print, and how
class PrintWindow : public ExportWindowBase {
public:
  /// 'preview' determines which one of the print and preview buttons is the default
  PrintWindow(Window* parent, const SetP& set, const ExportCardSelectionChoices& choices, bool preview);
  
  void storeSettings() const;
  
protected:
  void update() override;
  
private:
  wxChoice*         paper;
  wxSpinCtrlDouble* spacing;
  wxSpinCtrlDouble* bleed;
  wxChoice*         cutter;
  wxChoice*         card_back;
  vector<String>    card_back_ids; ///< In the order of the choices, the first is for no back
  
  String getCardBack() const { return card_back_ids[max(0, card_back->GetSelection())]; }
  void updateCardBacks(const String& selected);
  PrintPaperType getPaper() const { return (PrintPaperType)(PRINT_PAPER_A4 + paper->GetSelection()); }
};

PrintWindow::PrintWindow(Window* parent, const SetP& set, const ExportCardSelectionChoices& choices, bool preview)
  : ExportWindowBase(parent, _TITLE_("select cards print"), set, choices)
{
  allow_copies = true;
  // controls
  paper = new wxChoice(this, wxID_ANY);
  for (int i = PRINT_PAPER_A4; i <= PRINT_PAPER_LETTER; ++i) {
    wxSize size = paper_type((PrintPaperType)i).GetSize(); // in tenths of a mm
    paper->Append(String::Format(i == PRINT_PAPER_A4 ? _("A4 (%d \u00D7 %d mm)") : _("Letter (%d \u00D7 %d mm)"), (size.x + 5) / 10, (size.y + 5) / 10));
  }
  paper->SetSelection(default_paper() - PRINT_PAPER_A4);
  spacing = new wxSpinCtrlDouble(this, wxID_ANY, _(""), wxDefaultPosition, wxDefaultSize, wxSP_ARROW_KEYS, 0.0, 10.0, settings.print_spacing, 0.5);
  bleed   = new wxSpinCtrlDouble(this, wxID_ANY, _(""), wxDefaultPosition, wxDefaultSize, wxSP_ARROW_KEYS, 0.0, 10.0, settings.print_bleed,   0.5);
  spacing->SetDigits(2);
  bleed->SetDigits(2);
  cutter  = new wxChoice(this, wxID_ANY);
  cutter->Append(_LABEL_("cutter lines all"));
  cutter->Append(_LABEL_("cutter lines no intersect"));
  cutter->Append(_LABEL_("cutter lines none"));
  cutter->SetSelection((int)settings.print_cutter_lines);
  card_back = new wxChoice(this, wxID_ANY);
  updateCardBacks(settings.print_card_back);
  wxButton* edit_backs = new wxButton(this, wxID_ANY, _BUTTON_("edit card backs"));
  wxButton* test_page  = new wxButton(this, wxID_ANY, _BUTTON_("print test page"));
  wxButton* preview_btn = new wxButton(this, wxID_PREVIEW, _BUTTON_("print preview"));
  // layout
  wxSizer* s = new wxBoxSizer(wxVERTICAL);
    wxSizer* s2 = new wxBoxSizer(wxHORIZONTAL);
      s2->Add(Create(_LABEL_("select cards print")), 1, wxEXPAND | wxALL, 8);
      wxSizer* s3 = new wxStaticBoxSizer(wxVERTICAL, this, _TITLE_("settings"));
        s3->Add(new wxStaticText(this, wxID_ANY, _LABEL_("paper print")), 0, wxALL, 4);
        s3->Add(paper, 0, wxEXPAND | (wxALL & ~wxTOP), 4);
        s3->Add(new wxStaticText(this, wxID_ANY, _LABEL_("spacing print")), 0, wxALL, 4);
        s3->Add(spacing, 0, wxEXPAND | (wxALL & ~wxTOP), 4);
        s3->Add(new wxStaticText(this, wxID_ANY, _LABEL_("bleed print")), 0, wxALL, 4);
        s3->Add(bleed, 0, wxEXPAND | (wxALL & ~wxTOP), 4);
        s3->Add(new wxStaticText(this, wxID_ANY, _LABEL_("cutter lines print")), 0, wxALL, 4);
        s3->Add(cutter, 0, wxEXPAND | (wxALL & ~wxTOP), 4);
        s3->Add(new wxStaticText(this, wxID_ANY, _LABEL_("card back print")), 0, wxALL, 4);
        wxSizer* s6 = new wxBoxSizer(wxHORIZONTAL);
          s6->Add(card_back, 1, wxALIGN_CENTER_VERTICAL | wxRIGHT, 4);
          s6->Add(edit_backs, 0, wxALIGN_CENTER_VERTICAL);
        s3->Add(s6, 0, wxEXPAND | (wxALL & ~wxTOP), 4);
        s3->Add(new wxStaticText(this, wxID_ANY, _LABEL_("card back print help")), 0, wxALL & ~wxTOP, 4);
      s2->Add(s3, 1, wxEXPAND | (wxALL & ~wxLEFT), 8);
    s->Add(s2, 1, wxEXPAND);
    wxSizer* s4 = new wxStaticBoxSizer(wxHORIZONTAL, this, _LABEL_("print size"));
      s4->Add(new wxStaticText(this, wxID_ANY, _LABEL_("print size help")), 1, wxALIGN_CENTER_VERTICAL | wxALL, 4);
      s4->Add(test_page, 0, wxALIGN_CENTER_VERTICAL | wxALL, 4);
    s->Add(s4, 0, wxEXPAND | (wxALL & ~wxTOP), 8);
    wxSizer* s5 = new wxBoxSizer(wxHORIZONTAL);
      s5->Add(preview_btn, 0, wxALIGN_CENTER_VERTICAL);
      s5->Add(CreateButtonSizer(wxOK | wxCANCEL), 1, wxALIGN_CENTER_VERTICAL);
    s->Add(s5, 0, wxEXPAND | (wxALL & ~wxTOP), 8);
  wxButton* print_btn = wxDynamicCast(FindWindow(wxID_OK), wxButton);
  print_btn->SetLabel(_BUTTON_("print"));
  SetSizer(s);
  PrintWindow::update();
  (preview ? preview_btn : print_btn)->SetDefault();
  (preview ? preview_btn : print_btn)->SetFocus();
  // events
  paper  ->Bind(wxEVT_CHOICE,         [this](wxCommandEvent&)    { update(); });
  spacing->Bind(wxEVT_SPINCTRLDOUBLE, [this](wxSpinDoubleEvent&) { update(); });
  bleed  ->Bind(wxEVT_SPINCTRLDOUBLE, [this](wxSpinDoubleEvent&) { update(); });
  card_back->Bind(wxEVT_CHOICE,      [this](wxCommandEvent&)    { update(); });
  edit_backs->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) {
    updateCardBacks(show_card_backs_window(this, getCardBack()));
    update();
  });
  preview_btn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { EndModal(wxID_PREVIEW); });
  test_page->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) {
    TestPagePrintout printout(PrintJob(this->set, {}).default_size_mm);
    print(this, printout, getPaper());
    if (settings.print_paper != PRINT_PAPER_SYSTEM) paper->SetSelection(settings.print_paper - PRINT_PAPER_A4);
    update();
  });
}

void PrintWindow::updateCardBacks(const String& selected) {
  card_back->Clear();
  card_back->Append(_LABEL_("no card back"));
  card_back_ids = {String()};
  card_back->SetSelection(0);
  CardBackFiles store;
  FOR_EACH_CONST(back, all_card_backs(store)) {
    const String id = String::FromUTF8(back.id);
    card_back->Append(card_back_label(back));
    card_back_ids.push_back(id);
    if (id == selected) card_back->SetSelection((int)card_back_ids.size() - 1);
  }
}

void PrintWindow::update() {
  ExportWindowBase::update();
  // How many pages are needed?
  PrintJob job(set, *cards);
  job.spacing = spacing->GetValue();
  job.bleed   = bleed->GetValue();
  job.card_back = getCardBack();
  wxSize size = paper_type(getPaper()).GetSize(); // in tenths of a mm
  job.init(RealSize(size.x / 10.0, size.y / 10.0));
  String label = _LABEL_2_("printed card count", String::Format(_("%d"), (int)job.cardCount()), String::Format(_("%d"), (int)job.pageCount()));
  if (job.cards_too_big) label += _("\n") + _ERROR_("cards bigger than page");
  card_count->SetLabel(label);
  // Is there something to print?
  if (wxWindow* btn = FindWindow(wxID_OK))      btn->Enable(!job.page_layouts.empty());
  if (wxWindow* btn = FindWindow(wxID_PREVIEW)) btn->Enable(!job.page_layouts.empty());
  if (GetSizer()) GetSizer()->SetSizeHints(this);
}

void PrintWindow::storeSettings() const {
  settings.print_paper        = getPaper();
  settings.print_spacing      = spacing->GetValue();
  settings.print_bleed        = bleed->GetValue();
  settings.print_cutter_lines = (CutterLinesType)cutter->GetSelection();
  settings.print_card_back    = getCardBack();
}

// ----------------------------------------------------------------------------- : Printing

/// Show the preview window
static void show_preview(Window* parent, const SetP& set, const vector<CardP>& cards) {
  wxPrintDialogData data = make_print_dialog_data(settings.print_paper);
  wxPrintPreview* preview = new wxPrintPreview(
    // the preview can be printed on another paper size, so don't share the job
    new CardsPrintout(make_intrusive<PrintJob>(set, cards)),
    new CardsPrintout(make_intrusive<PrintJob>(set, cards)),
    &data // this is copied
  );
  wxPreviewFrame* frame = new wxPreviewFrame(preview, parent, _TITLE_("print preview"));
  frame->Initialize();
  // make a whole page fit on the screen, leave some space for the toolbar and status bar
  int screen_height = wxDisplay(parent).GetClientArea().GetHeight() - 150;
  double page_height = paper_type(settings.print_paper).GetSize().y / 254.0 * wxDisplay::GetStdPPI().y;
  int zoom = max(10, min(100, (int)(screen_height / page_height * 20) * 5)); // the zoom control has steps of 5%
  frame->GetControlBar()->SetZoomControl(zoom);
  preview->SetZoom(zoom);
  frame->Maximize(true);
  frame->Show();
}

static void show_print_window(Window* parent, const SetP& set, const ExportCardSelectionChoices& choices, bool preview) {
  PrintWindow wnd(parent, set, choices, preview);
  int result = wnd.ShowModal();
  if (result != wxID_OK && result != wxID_PREVIEW) return; // cancel
  wnd.storeSettings();
  if (!settings.print_card_back.empty()) {
    CardBackFiles store;
    if (!prepare_card_back(parent, find_card_back(store, settings.print_card_back.utf8_string()))) return;
  }
  if (result == wxID_PREVIEW) {
    show_preview(parent, set, wnd.getSelection());
  } else {
    CardsPrintout printout(make_intrusive<PrintJob>(set, wnd.getSelection()));
    print(parent, printout, settings.print_paper);
  }
}

void print_preview(Window* parent, const SetP& set, const ExportCardSelectionChoices& choices) {
  show_print_window(parent, set, choices, true);
}
void print_set(Window* parent, const SetP& set, const ExportCardSelectionChoices& choices) {
  show_print_window(parent, set, choices, false);
}

//+----------------------------------------------------------------------------+
//| Description:  Magic Set Editor - Program to make card games                |
//| Copyright:    (C) Twan van Laarhoven and the other MSE developers          |
//| License:      GNU General Public License 2 or later (see file COPYING)     |
//+----------------------------------------------------------------------------+

// ----------------------------------------------------------------------------- : Includes

#include <util/prec.hpp>
#include <render/value/multiple_choice.hpp>
#include <render/value/choice.hpp>
#include <render/card/viewer.hpp>
#include <gui/util.hpp>

// ----------------------------------------------------------------------------- : MultipleChoiceValueViewer

IMPLEMENT_VALUE_VIEWER(MultipleChoice);

bool MultipleChoiceValueViewer::isChecklist() const {
  const int MAX_NATIVE_ITEMS = 6;
  return (style().render_style & RENDER_CHECKLIST) && !(nativeLook() && field().choices->lastId() > MAX_NATIVE_ITEMS);
}

bool MultipleChoiceValueViewer::prepare(RotatedDC& dc) {
  if (nativeLook() || style().render_style & (RENDER_CHECKLIST | RENDER_LIST)) return false;
  return prepare_choice_viewer(dc, *this, style(), value().value());
}

void MultipleChoiceValueViewer::draw(RotatedDC& dc) {
  drawFieldBorder(dc);
  if (style().render_style & RENDER_HIDDEN) return;
  RealPoint pos = align_in_rect(style().alignment, RealSize(0,0), dc.getInternalRect());
  // render background
  if (nativeLook()) {
    dc.SetBrush(wxSystemSettings::GetColour(wxSYS_COLOUR_WINDOW));
    dc.SetPen(*wxTRANSPARENT_PEN);
    dc.DrawRectangle(RealRect(0, 0, dc.getWidth(), dc.getHeight()));
  }
  // selected choices
  vector<String> selected;
  value().get(selected);
  if (isChecklist()) {
    // render all choices
    int end = field().choices->lastId();
    vector<String>::iterator select_it = selected.begin();
    for (int i = 0 ; i < end ; ++i) {
      String choice = field().choices->choiceName(i);
      bool active = select_it != selected.end() && *select_it == choice;
      if (active) select_it++;
      drawChoice(dc, pos, choice, active);
    }
  } else if (nativeLook()) {
    drawSummary(dc);
  } else if (style().render_style & RENDER_LIST) {
    // render only selected choices
    FOR_EACH(choice, selected) {
      drawChoice(dc, pos, choice);
    }
  } else {
    draw_choice_viewer(dc, *this, style(), value().value());
  }
}

void MultipleChoiceValueViewer::drawSummary(RotatedDC& dc) {
  vector<String> selected;
  value().get(selected);
  String text;
  for (const String& choice : selected) {
    if (!text.empty()) text += _(", ");
    text += tr(getStylePackage(), choice, text.empty() ? capitalize_sentence : identity);
  }
  if (text.empty()) text = _LABEL_("none");
  dc.SetFont(*wxNORMAL_FONT);
  dc.SetTextForeground(wxSystemSettings::GetColour(wxSYS_COLOUR_WINDOWTEXT));
  const int room = (int)dc.getWidth() - wxSystemSettings::GetMetric(wxSYS_VSCROLL_X) - 4; // not below the drop down arrow
  text = wxControl::Ellipsize(text, dc.getDC(), wxELLIPSIZE_END, max(1, room));
  dc.DrawText(text, align_in_rect(ALIGN_MIDDLE_LEFT, dc.GetTextExtent(text), dc.getInternalRect()) + RealSize(1, 0));
}

void MultipleChoiceValueViewer::drawChoice(RotatedDC& dc, RealPoint& pos, const String& choice, bool active) {
  RealSize size; size.height = item_height;
  if (style().render_style & RENDER_CHECKLIST) {
    wxRect rect = dc.trRectToBB(RealRect(pos + RealSize(1,1), RealSize(item_height-2, item_height-2)));
    // the checkbox of the system, but not on cards, there it should look the same everywhere
    draw_checkbox(nativeLook() ? dynamic_cast<wxWindow*>(&parent) : nullptr, dc.getDC(), rect, active);
    size = add_horizontal(size, RealSize(item_height, item_height));
  }
  if (style().render_style & RENDER_IMAGE) {
    map<String,ScriptableImage>::iterator it = style().choice_images.find(canonical_name_form(choice));
    if (it != style().choice_images.end() && it->second.isReady()) {
      // TODO: caching
      GeneratedImage::Options options(0,0, &getStylePackage(), &getLocalPackage());
      options.zoom = dc.getZoom();
      options.angle = dc.getAngle();
      Image image = it->second.generate(options);
      ImageCombine combine = it->second.combine();
      // TODO : alignment?
      dc.DrawPreRotatedImage(image, RealRect(pos.x + size.width, pos.y, options.width, options.height), combine == COMBINE_DEFAULT ? style().combine : combine);
      size = add_horizontal(size, dc.trInvS(RealSize(options.width,options.height)));
    }
  }
  if (style().render_style & RENDER_TEXT) {
    // draw text
    FontRef& font = style().font;
    Color font_color = font.color;
    RealSize margin(0, 0);
    if (nativeLook()) {
      font.color = wxSystemSettings::GetColour(wxSYS_COLOUR_WINDOWTEXT);
      margin = RealSize(1., 0);
    }
    String text = tr(getStylePackage(), choice, capitalize_sentence);
    dc.SetFont(font,1);
    RealSize text_size = dc.GetTextExtent(text);
    RealPoint text_pos = align_in_rect(ALIGN_MIDDLE_LEFT, text_size, RealRect(pos.x + size.width + 1, pos.y, 0,size.height)) + margin;
    dc.DrawTextWithShadowOrStroke(text, font, text_pos);
    size = add_horizontal(size, text_size);
    if (nativeLook()) font.color = font_color;
  }
  // next position
  pos = move_in_direction(style().direction, pos, size, style().spacing);
}

void MultipleChoiceValueViewer::onStyleChange(int changes) {
  if (changes & CHANGE_MASK) style().image.clearCache();
  ValueViewer::onStyleChange(changes);
}

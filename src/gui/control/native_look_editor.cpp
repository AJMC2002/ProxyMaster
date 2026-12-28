//+----------------------------------------------------------------------------+
//| Description:  Magic Set Editor - Program to make card games                |
//| Copyright:    (C) Twan van Laarhoven and the other MSE developers          |
//| License:      GNU General Public License 2 or later (see file COPYING)     |
//+----------------------------------------------------------------------------+

// ----------------------------------------------------------------------------- : Includes

#include <util/prec.hpp>
#include <gui/control/native_look_editor.hpp>
#include <gui/value/editor.hpp>
#include <gui/util.hpp>
#include <data/stylesheet.hpp>
#include <data/export_template.hpp>
#include <data/field/multiple_choice.hpp>
#include <data/field/text.hpp>
#include <data/field/information.hpp>
#include <data/settings.hpp>
#include <wx/renderer.h>
#include <wx/tokenzr.h>

// ----------------------------------------------------------------------------- : NativeLookEditor

NativeLookEditor::NativeLookEditor(Window* parent, int id, long style)
  : DataEditor(parent, id, style)
{}

Rotation NativeLookEditor::getRotation() const {
  int dx = CanScroll(wxHORIZONTAL) ? GetScrollPos(wxHORIZONTAL) : 0;
  int dy = CanScroll(wxVERTICAL) ? GetScrollPos(wxVERTICAL) : 0;
  return Rotation(0, RealRect(RealPoint(-dx,-dy),GetClientSize()));
}

void NativeLookEditor::draw(DC& dc) {
  RotatedDC rdc(dc, getRotation(), QUALITY_LOW);
  DataViewer::draw(rdc, window_background_color());
}
void NativeLookEditor::drawViewer(RotatedDC& dc, ValueViewer& v) {
  if (!shouldDraw(v)) return;
  ValueEditor* e = v.getEditor();
  if (!e || e->drawLabel()) {
    // draw control border and box
    draw_control_box(this, dc.getDC(), dc.getExternalRect().grow(ValueViewer::NATIVE_BOX_PADDING + 1), current_editor == e, e != nullptr);
    // draw label
    dc.SetFont(*wxNORMAL_FONT);
    dc.SetTextForeground(wxSystemSettings::GetColour(wxSYS_COLOUR_BTNTEXT));
    dc.DrawText(wxControl::Ellipsize(v.getField()->caption.get(), dc.getDC(), wxELLIPSIZE_END, max(1, (int)labelWidth(v))), labelPosition(v));
  }
  // draw viewer
  v.draw(dc);
}

RealPoint NativeLookEditor::labelPosition(const ValueViewer& v) const {
  return RealPoint(margin - v.bounding_box.x, 1);
}

double NativeLookEditor::labelWidth(const ValueViewer&) const {
  return label_width;
}

/// Fields don't get wider than what is useful for what you type in them
static double max_box_width(const Field& field) {
  if (auto text = dynamic_cast<const TextField*>(&field)) return text->multi_line ? 640 : 400;
  if (dynamic_cast<const MultipleChoiceField*>(&field)) return 640;
  return 320;
}

void NativeLookEditor::resizeViewers() {
  // size stuff
  const int padding = ValueViewer::NATIVE_BOX_PADDING + 1; // includes the border
  double y = margin;
  int w, h;
  GetClientSize(&w, &h);
  const double default_height = 17;
  // Determine label width
  {
    label_width = 0;
    wxClientDC dc(this);
    dc.SetFont(*wxNORMAL_FONT);
    FOR_EACH(v, viewers) {
      if (v->hidden) continue;
      ValueEditor* e = v->getEditor();
      if (!e || e->drawLabel()) {
        // width of the label string
        int w;
        Style& s = *v->getStyle();
        dc.GetTextExtent(s.fieldP->caption.get(), &w, nullptr);
        label_width = max(label_width, w + label_margin);
      }
    }
  }
  // Set editor sizes
  FOR_EACH(v, viewers) {
    StyleP s = v->getStyle();
    ValueEditor* e = v->getEditor();
    if (e) e->onShow(!v->hidden);
    if (v->hidden) continue;
    const bool has_box = !e || e->drawLabel();
    const int box_padding = has_box ? padding : 0;
    v->bounding_box.x = margin + (has_box ? label_width : headerIndent()) + box_padding;
    v->bounding_box.y = y + box_padding;
    v->bounding_box.width = w - v->bounding_box.x - margin - box_padding;
    if (has_box) v->bounding_box.width = min(v->bounding_box.width, max_box_width(*v->getField()));
    v->bounding_box.height = s->height() == 0 ? default_height : s->height();
    if (e) e->determineSize();
    y += v->bounding_box.height + 2 * box_padding + vspace;
  }
  updateScrollbar((int)(y - vspace + margin));
}

void NativeLookEditor::updateScrollbar(int height) {
  const wxSize size = GetClientSize();
  SetVirtualSize(size.x, height);
  if (CanScroll(wxVERTICAL)) {
    cached_scroll = max(0, min(cached_scroll, height - size.y));
    const int old_scroll = GetScrollPos(wxVERTICAL);
    SetScrollbar(wxVERTICAL, cached_scroll, size.y, height);
    if (GetScrollPos(wxVERTICAL) != old_scroll) moveControls();
  }
}

void NativeLookEditor::onInit() {
  DataEditor::onInit();
  // this also shows/hides the controls (scrollbar) of the viewers
  resizeViewers();
}

wxSize NativeLookEditor::DoGetBestSize() const {
  return wxSize(200, 200);
}
void NativeLookEditor::onSize(wxSizeEvent& ev) {
  resizeViewers();
  Refresh(false);
}
void NativeLookEditor::onScroll(wxScrollWinEvent& ev) {
  if (ev.GetOrientation() == wxVERTICAL) {
    int y      = GetScrollPos(wxVERTICAL);
    int page   = GetClientSize().y;  // view size
    // determine new y offset
    // NOTE: can't use case, these are not constants
    if        (ev.GetEventType() == wxEVT_SCROLLWIN_TOP) {
      y = 0;
    } else if (ev.GetEventType() == wxEVT_SCROLLWIN_BOTTOM) {
      y = numeric_limits<int>::max();
    } else if (ev.GetEventType() == wxEVT_SCROLLWIN_LINEUP) {
      y = y - 10;
    } else if (ev.GetEventType() == wxEVT_SCROLLWIN_LINEDOWN) {
      y = y + 10;
    } else if (ev.GetEventType() == wxEVT_SCROLLWIN_PAGEUP) {
      y = y - page;
    } else if (ev.GetEventType() == wxEVT_SCROLLWIN_PAGEDOWN) {
      y = y + page;
    } else if (ev.GetEventType() == wxEVT_SCROLLWIN_THUMBTRACK) {
      y = ev.GetPosition();
      cached_thumb_pos = y;
    } else if (ev.GetEventType() == wxEVT_SCROLLWIN_THUMBRELEASE) {
      // THUMBRELEASE GetPosition() was giving the thumb's original position, *prior to* all the preceding THUMBTRACK events,
      // not its position at time of release
      y = cached_thumb_pos;
    }
    
    scrollTo(wxVERTICAL, y);
  }
}
void NativeLookEditor::onMouseWheel(wxMouseEvent& ev) {
  // send scroll event to field under cursor
  FOR_EACH_EDITOR_REVERSE { // find high z index fields first
    RealPoint pos = mousePoint(ev, *v);
    if (v->isVisible() && v->containsPoint(pos) && v->getField()->editable) {
      bool scrolled = e->onMouseWheel(pos, ev);
      if (scrolled) return;
      break;
    }
  }
  // scroll entire window
  int toScroll = 10 * ev.GetWheelRotation() * ev.GetLinesPerAction() / ev.GetWheelDelta(); // note: up is positive
  int y = GetScrollPos(wxVERTICAL);
  scrollTo(wxVERTICAL, y - toScroll);
}

void NativeLookEditor::moveControls() {
  FOR_EACH(v, viewers) {
    ValueEditor* e = v->getEditor();
    if (e && !v->hidden) e->determineSize();
  }
}

void NativeLookEditor::scrollTo(int direction, int pos) {
  if (direction == wxVERTICAL) {
    int y      = GetScrollPos(wxVERTICAL);
    int height = GetVirtualSize().y; // height
    int page   = GetClientSize().y;  // view size
    int bottom = max(0, height - page);
    pos = max(0, min(bottom, pos));
    if (pos != y) {
      SetScrollPos(wxVERTICAL, pos);
      cached_scroll = pos;

      moveControls();
    }
    // redraw
    onChange();
    Update();
  }
}

BEGIN_EVENT_TABLE(NativeLookEditor, DataEditor)
  EVT_SIZE        (NativeLookEditor::onSize)
  EVT_SCROLLWIN   (NativeLookEditor::onScroll)
  EVT_MOUSEWHEEL  (NativeLookEditor::onMouseWheel)
END_EVENT_TABLE()


// ----------------------------------------------------------------------------- : SetInfoEditor

SetInfoEditor::SetInfoEditor(Window* parent, int id, long style)
  : NativeLookEditor(parent, id, style | wxVSCROLL)
{}

void SetInfoEditor::onChangeSet() {
  setStyles(set->stylesheet, set->stylesheet->set_info_style);
  setData(set->data);
}

Package& SetInfoEditor::getStylePackage() const {
  return DataEditor::getStylePackage();
  // TODO: Use the game
  //return getGame();
}

// ----------------------------------------------------------------------------- : StylingEditor

StylingEditor::StylingEditor(Window* parent, int id, long style)
  : NativeLookEditor(parent, id, style | wxVSCROLL)
{}

void StylingEditor::showStylesheet(const StyleSheetP& stylesheet) {
  setStyles(stylesheet, stylesheet->styling_style);
  setData(set->stylingDataFor(*stylesheet));
}
void StylingEditor::showCard(const CardP& card) {
  StyleSheetP stylesheet = set->stylesheetForP(card);
  setStyles(stylesheet, stylesheet->styling_style);
  setData(set->stylingDataFor(card));
}

void StylingEditor::onChangeSet() {
  showStylesheet(set->stylesheet);
}

static bool is_header(const ValueViewer& v) {
  return dynamic_cast<const InfoField*>(v.getField().get());
}

void StylingEditor::onInit() {
  // The text fields are for fine tuning, put them below the other options of the section
  auto header = [](const ValueViewerP& v) { return is_header(*v); };
  auto is_choice = [](const ValueViewerP& v) { return !dynamic_cast<const TextField*>(v->getField().get()); };
  for (auto begin = viewers.begin(); begin != viewers.end(); ) {
    auto end = find_if(begin, viewers.end(), header);
    stable_partition(begin, end, is_choice);
    begin = end == viewers.end() ? end : end + 1;
  }
  NativeLookEditor::onInit();
}

void StylingEditor::setOptionFilter(const String& filter) {
  filter_words.clear();
  wxStringTokenizer words(filter.Lower(), _(" "));
  while (words.HasMoreTokens()) filter_words.push_back(words.GetNextToken());
  resizeViewers();
  redraw(true);
}

void StylingEditor::showAll(bool new_all) {
  all = new_all;
  resizeViewers();
  redraw(true);
}

/// Text fields without a header are for fine tuning, don't bother people with those until they use one
static bool is_fine_tuning(const ValueViewer& v) {
  auto value = dynamic_cast<const TextValue*>(v.getValue().get());
  return value && value->value().empty();
}

bool StylingEditor::matchesFilter(const Field& field) const {
  String text = field.caption.get() + _(" ") + field.description.get();
  if (auto choice = dynamic_cast<const ChoiceField*>(&field)) {
    for (int i = 0; i < choice->choices->lastId(); ++i) text += _(" ") + choice->choices->choiceName(i);
  }
  text.MakeLower();
  return all_of(filter_words.begin(), filter_words.end(), [&](const String& word) { return text.Contains(word); });
}

void StylingEditor::updateHidden() {
  ValueViewer* header = nullptr;
  FOR_EACH(v, viewers) {
    if (is_header(*v)) {
      header = v.get();
      v->hidden = true; // unless there is something in this section
    } else if (!filter_words.empty()) {
      v->hidden = !matchesFilter(*v->getField());
      if (header && !v->hidden) header->hidden = false;
    } else {
      v->hidden = header ? !open_sections.count(header->getField()->name) : !all && is_fine_tuning(*v);
      if (header) header->hidden = false;
    }
  }
  if (current_viewer && current_viewer->hidden) select(nullptr);
}

void StylingEditor::resizeViewers() {
  updateHidden();
  NativeLookEditor::resizeViewers();
}

int StylingEditor::headerIndent() const {
  return GetCharHeight() + 4; // room for the arrow
}

void StylingEditor::drawViewer(RotatedDC& dc, ValueViewer& v) {
  NativeLookEditor::drawViewer(dc, v);
  if (is_header(v) && shouldDraw(v)) {
    const int size = GetCharHeight();
    const wxRect box = dc.getExternalRect();
    const bool open = !filter_words.empty() || open_sections.count(v.getField()->name);
    wxRendererNative::Get().DrawTreeItemButton(this, dc.getDC(), wxRect(box.x - size - 4, box.GetBottom() - size - 2, size, size), open ? wxCONTROL_EXPANDED : 0);
  }
}

void StylingEditor::onLeftDown(wxMouseEvent& ev) {
  const RealPoint pos = getRotation().trInv(RealPoint(ev.GetX(), ev.GetY()));
  FOR_EACH(v, viewers) {
    if (is_header(*v) && v->isVisible() && filter_words.empty() && pos.y >= v->bounding_box.top() && pos.y < v->bounding_box.bottom()) {
      const String& name = v->getField()->name;
      if (!open_sections.erase(name)) open_sections.insert(name);
      resizeViewers();
      redraw(true);
      return;
    }
  }
  ev.Skip();
}

BEGIN_EVENT_TABLE(StylingEditor, NativeLookEditor)
  EVT_LEFT_DOWN(StylingEditor::onLeftDown)
END_EVENT_TABLE()

// ----------------------------------------------------------------------------- : ExportOptionsEditor

ExportOptionsEditor::ExportOptionsEditor(Window* parent, int id, long style)
  : NativeLookEditor(parent, id, style | wxVSCROLL)
{}

void ExportOptionsEditor::showExport(const ExportTemplateP& export_template) {
  this->export_template = export_template;
  setStyles(set->stylesheet, export_template->option_style);
  setData(settings.exportOptionsFor(*export_template));
}

Package& ExportOptionsEditor::getStylePackage() const {
  return *export_template;
}

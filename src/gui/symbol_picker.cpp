//+----------------------------------------------------------------------------+
//| Description:  Magic Set Editor - Program to make card games                |
//| Copyright:    (C) Twan van Laarhoven and the other MSE developers          |
//| License:      GNU General Public License 2 or later (see file COPYING)     |
//+----------------------------------------------------------------------------+

// ----------------------------------------------------------------------------- : Includes

#include <util/prec.hpp>
#include <gui/symbol_picker.hpp>
#include <gui/util.hpp>
#include <wx/dcbuffer.h>
#include <wx/textdlg.h>

// ----------------------------------------------------------------------------- : Layout constants

const int IMAGE_SIZE = 20;
const int CELL_SIZE = IMAGE_SIZE + 8;
const int MARGIN = 6;
const int GROUP_GAP = 10; // between groups in the same row
const int MIN_COLUMNS = 16;
const int MIN_LABELED_COLUMNS = 12; // after the label

/// Is an image hard to see on a background? For example black symbols in dark mode
static bool low_contrast(const Image& image, const Color& background) {
  const Byte* rgb = image.GetData();
  const Byte* alpha = image.HasAlpha() ? image.GetAlpha() : nullptr;
  int background_total = background.Red() + background.Green() + background.Blue();
  double visible = 0, total = 0;
  for (int i = 0; i < image.GetWidth() * image.GetHeight(); ++i) {
    double a = alpha ? alpha[i] : 255;
    if (abs(rgb[3 * i] + rgb[3 * i + 1] + rgb[3 * i + 2] - background_total) > 3 * 64) visible += a;
    total += a;
  }
  return visible < 0.33 * total;
}

// ----------------------------------------------------------------------------- : SymbolPicker

SymbolPicker::SymbolPicker(Window* parent, function<void(const String&)> insert)
  : wxPopupWindow(parent, wxBORDER_NONE)
  , top(wxGetTopLevelParent(parent))
  , description_top(0)
  , selected(NO_SELECTION)
  , mouse_down(false)
  , insert(std::move(insert)) {
  SetBackgroundStyle(wxBG_STYLE_PAINT);
  Bind(wxEVT_PAINT, &SymbolPicker::onPaint, this);
  Bind(wxEVT_MOTION, &SymbolPicker::onMotion, this);
  Bind(wxEVT_LEAVE_WINDOW, &SymbolPicker::onLeave, this);
  Bind(wxEVT_LEFT_DOWN, &SymbolPicker::onLeftDown, this);
  Bind(wxEVT_LEFT_DCLICK, &SymbolPicker::onLeftDown, this); // the second of two fast clicks
  Bind(wxEVT_LEFT_UP, &SymbolPicker::onLeftUp, this);
  // the window doesn't move along with its parent
  top->Bind(wxEVT_MOVE, &SymbolPicker::onCloseEvent, this);
  top->Bind(wxEVT_SIZE, &SymbolPicker::onCloseEvent, this);
  top->Bind(wxEVT_MENU_OPEN, &SymbolPicker::onCloseEvent, this);
  parent->Bind(wxEVT_MOUSEWHEEL, &SymbolPicker::onCloseEvent, this);
}

SymbolPicker::~SymbolPicker() {
  top->Unbind(wxEVT_MOVE, &SymbolPicker::onCloseEvent, this);
  top->Unbind(wxEVT_SIZE, &SymbolPicker::onCloseEvent, this);
  top->Unbind(wxEVT_MENU_OPEN, &SymbolPicker::onCloseEvent, this);
  GetParent()->Unbind(wxEVT_MOUSEWHEEL, &SymbolPicker::onCloseEvent, this);
}

void SymbolPicker::show(SymbolFont& font, Context& ctx, const wxRect& next_to, bool select_first) {
  // some symbols are drawn in the color of the text around them
  ctx.setVariable(_("active_color"), to_script(Color(wxSystemSettings::GetColour(wxSYS_COLOUR_WINDOWTEXT))));
  wxSize size = layout(font.insertableSymbols(ctx, IMAGE_SIZE));
  if (items.empty()) return;
  selected = select_first ? 0 : NO_SELECTION;
  mouse_down = false;
  SetClientSize(size);
  Move(findPosition(GetSize(), next_to));
  tooltips.start(GetParent());
  Show();
  Refresh(false);
}

void SymbolPicker::hide() {
  if (IsShown()) Hide();
  tooltips.stop();
}

// ----------------------------------------------------------------------------- : Layout

wxSize SymbolPicker::layout(const vector<InsertableSymbolGroup>& groups) {
  items.clear();
  labels.clear();
  wxClientDC dc(this);
  dc.SetFont(*wxNORMAL_FONT);
  int text_height = dc.GetCharHeight();
  // the labels are in a column on the left
  int label_width = 0;
  FOR_EACH_CONST(group, groups) {
    label_width = max(label_width, dc.GetTextExtent(group.label).x);
  }
  if (label_width) label_width += GROUP_GAP;
  // add groups from left to right
  int x = MARGIN, y = MARGIN;
  int right = MARGIN + max(MIN_COLUMNS * CELL_SIZE, label_width + MIN_LABELED_COLUMNS * CELL_SIZE);
  Color background = wxSystemSettings::GetColour(wxSYS_COLOUR_WINDOW);
  bool dark = background.Red() + background.Green() + background.Blue() < 3 * 128;
  String label;
  FOR_EACH_CONST(group, groups) {
    // measure
    vector<int> widths;
    int group_width = 0;
    FOR_EACH_CONST(symbol, group.symbols) {
      String text = symbol.code.empty() ? _("...") : symbol.code;
      widths.push_back(symbol.image.Ok() ? CELL_SIZE : max(CELL_SIZE, dc.GetTextExtent(text).x + 8));
      group_width += widths.back();
    }
    // on a new row?
    int start = MARGIN + (group.label.empty() && labels.empty() ? 0 : label_width);
    if (!items.empty()) {
      if (group.label != label || x + GROUP_GAP + group_width > right) {
        x = start;
        y += CELL_SIZE;
      } else {
        x += GROUP_GAP;
      }
    } else {
      x = start;
    }
    if (!group.label.empty() && (labels.empty() || group.label != label)) {
      labels.push_back({wxPoint(MARGIN, y + (CELL_SIZE - text_height) / 2), group.label});
    }
    label = group.label;
    // add items
    for (size_t i = 0; i < group.symbols.size(); ++i) {
      const InsertableSymbol& symbol = group.symbols[i];
      if (x > start && x + widths[i] > right) {
        x = start;
        y += CELL_SIZE;
      }
      Item item;
      item.rect = wxRect(x, y, widths[i], CELL_SIZE);
      item.text = symbol.code.empty() ? _("...") : symbol.code;
      item.code = symbol.code;
      item.name = symbol.name;
      item.prompt = symbol.prompt;
      if (symbol.image.Ok()) {
        item.bitmap = Bitmap(symbol.image);
        item.light_background = dark && low_contrast(symbol.image, background);
      }
      items.push_back(item);
      x += widths[i];
    }
  }
  // description at the bottom
  description_top = y + CELL_SIZE + MARGIN;
  return wxSize(right + MARGIN, description_top + text_height + 2 * MARGIN);
}

wxPoint SymbolPicker::findPosition(const wxSize& size, const wxRect& next_to) const {
  // Stay inside the main window if possible. The position of the screen is not known on wayland.
  wxRect area(top->ClientToScreen(wxPoint(0, 0)), top->GetClientSize());
  wxRect avoid(GetParent()->ClientToScreen(next_to.GetPosition()), next_to.GetSize());
  avoid.Inflate(4);
  int max_x = max(area.x, area.x + area.width - size.x);
  int max_y = max(area.y, area.y + area.height - size.y);
  if (avoid.x + avoid.width <= max_x) {
    return wxPoint(avoid.x + avoid.width, min(avoid.y, max_y)); // to the right
  } else if (avoid.y + avoid.height <= max_y) {
    return wxPoint(min(avoid.x, max_x), avoid.y + avoid.height); // below
  } else if (avoid.x - size.x >= area.x) {
    return wxPoint(avoid.x - size.x, min(avoid.y, max_y)); // to the left
  } else {
    return wxPoint(min(avoid.x, max_x), max(area.y, avoid.y - size.y)); // above
  }
}

// ----------------------------------------------------------------------------- : Selection

void SymbolPicker::select(size_t item) {
  if (item == selected) return;
  selected = item;
  Refresh(false);
}

bool SymbolPicker::selectRow(int dir) {
  const wxRect& from = items[selected].rect;
  int from_x = from.x + from.width / 2;
  size_t best = NO_SELECTION;
  int best_dx = 0, best_dy = 0;
  for (size_t i = 0; i < items.size(); ++i) {
    const wxRect& to = items[i].rect;
    int dy = (to.y - from.y) * dir;
    int dx = abs(to.x + to.width / 2 - from_x);
    if (dy <= 0) continue;
    if (best == NO_SELECTION || dy < best_dy || (dy == best_dy && dx < best_dx)) {
      best = i;
      best_dx = dx;
      best_dy = dy;
    }
  }
  if (best == NO_SELECTION) return false;
  select(best);
  return true;
}

size_t SymbolPicker::itemAt(const wxPoint& pos) const {
  for (size_t i = 0; i < items.size(); ++i) {
    if (items[i].rect.Contains(pos)) return i;
  }
  return NO_SELECTION;
}

void SymbolPicker::pick(size_t item) {
  if (item >= items.size()) return;
  String code = items[item].code;
  if (code.empty()) {
    hide(); // otherwise it could be on top of the dialog
    code = wxGetTextFromUser(items[item].prompt, items[item].name, _(""), top);
    GetParent()->SetFocus();
    if (code.empty()) return; // cancelled
  }
  insert(code);
}

// ----------------------------------------------------------------------------- : Drawing

void SymbolPicker::onPaint(wxPaintEvent&) {
  wxAutoBufferedPaintDC dc(this);
  wxSize size = GetClientSize();
  Color text_color = wxSystemSettings::GetColour(wxSYS_COLOUR_WINDOWTEXT);
  Color line_color = lerp(wxSystemSettings::GetColour(wxSYS_COLOUR_WINDOW), text_color, 0.4);
  dc.SetPen(line_color);
  dc.SetBrush(wxSystemSettings::GetColour(wxSYS_COLOUR_WINDOW));
  dc.DrawRectangle(0, 0, size.x, size.y);
  dc.SetFont(*wxNORMAL_FONT);
  dc.SetTextForeground(text_color);
  FOR_EACH_CONST(label, labels) {
    dc.DrawText(label.text, label.pos);
  }
  for (size_t i = 0; i < items.size(); ++i) {
    const Item& item = items[i];
    if (i == selected) {
      dc.SetPen(*wxTRANSPARENT_PEN);
      dc.SetBrush(wxSystemSettings::GetColour(wxSYS_COLOUR_HIGHLIGHT));
      dc.DrawRectangle(item.rect);
    }
    if (item.light_background) {
      dc.SetPen(*wxTRANSPARENT_PEN);
      dc.SetBrush(wxColour(210, 210, 210));
      dc.DrawRoundedRectangle(wxRect(item.rect).Deflate(2), 3);
    }
    if (item.bitmap.Ok()) {
      dc.DrawBitmap(item.bitmap, item.rect.x + (item.rect.width - item.bitmap.GetWidth()) / 2,
        item.rect.y + (item.rect.height - item.bitmap.GetHeight()) / 2, true);
    } else {
      dc.SetTextForeground(i == selected ? wxSystemSettings::GetColour(wxSYS_COLOUR_HIGHLIGHTTEXT) : wxColour(text_color));
      dc.DrawLabel(item.text, item.rect, wxALIGN_CENTER);
      dc.SetTextForeground(text_color);
    }
  }
  // describe the selected symbol
  dc.SetPen(line_color);
  dc.DrawLine(0, description_top, size.x, description_top);
  String description = _LABEL_("insert symbol");
  if (selected != NO_SELECTION) {
    const Item& item = items[selected];
    if (item.name.empty()) description = item.code;
    else if (item.code.empty()) description = item.name;
    else description = item.name + _(" (") + item.code + _(")");
  }
  dc.DrawText(description, MARGIN, description_top + MARGIN);
}

// ----------------------------------------------------------------------------- : Events

bool SymbolPicker::onCharInParent(wxKeyEvent& ev) {
  if (!IsShown()) return false;
  int key = ev.GetKeyCode();
  if (key == WXK_ESCAPE) {
    hide();
    return true;
  }
  if (ev.HasAnyModifiers()) return false;
  if (selected == NO_SELECTION) {
    if (key != WXK_DOWN) return false; // for the text
    select(0);
    return true;
  }
  switch (key) {
    case WXK_LEFT:
      if (selected > 0) select(selected - 1);
      return true;
    case WXK_RIGHT:
      if (selected + 1 < items.size()) select(selected + 1);
      return true;
    case WXK_UP:
      if (!selectRow(-1)) select(NO_SELECTION); // back to the text
      return true;
    case WXK_DOWN:
      selectRow(1);
      return true;
    case WXK_RETURN:
    case WXK_NUMPAD_ENTER:
      pick(selected);
      return true;
    default:
      return false;
  }
}

void SymbolPicker::onMotion(wxMouseEvent& ev) {
  select(itemAt(ev.GetPosition()));
}

void SymbolPicker::onLeave(wxMouseEvent&) {
  select(NO_SELECTION);
}

void SymbolPicker::onLeftDown(wxMouseEvent&) {
  mouse_down = true;
}

void SymbolPicker::onLeftUp(wxMouseEvent& ev) {
  if (!mouse_down) return;
  mouse_down = false;
  pick(itemAt(ev.GetPosition()));
}

void SymbolPicker::onCloseEvent(wxEvent& ev) {
  hide();
  ev.Skip();
}

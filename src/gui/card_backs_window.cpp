//+----------------------------------------------------------------------------+
//| Description:  Magic Set Editor - Program to make card games                |
//| Copyright:    (C) Twan van Laarhoven and the other MSE developers          |
//| License:      GNU General Public License 2 or later (see file COPYING)     |
//+----------------------------------------------------------------------------+

// ----------------------------------------------------------------------------- : Includes

#include <util/prec.hpp>
#include <gui/card_backs_window.hpp>
#include <data/settings.hpp>
#include <gfx/generated_image.hpp>
#include <gui/image_slice_window.hpp>
#include <gui/packages_window.hpp>
#include <gui/util.hpp>
#include <util/error.hpp>
#include <util/file_utils.hpp>
#include <wx/clrpicker.h>
#include <wx/dcbuffer.h>
#include <wx/filename.h>
#include <wx/fontenum.h>
#include <wx/spinctrl.h>
#include <wx/statline.h>

const int SAVE_DELAY = 800; // milliseconds

// ----------------------------------------------------------------------------- : Downloading

bool prepare_card_back(Window* parent, const CardBack& back) {
  if (!back.classic || classic_card_back_available()) return true;
  PackagesProgressDialog progress(parent, 0, 1);
  progress.SetTitle(_TITLE_("card backs"));
  progress.setOverall(0, _LABEL_("downloading classic back"));
  try {
    const bool ok = download_classic_card_back([&](long long done, long long total) {
      return progress.setDetail(done, total, _LABEL_("connecting updates"));
    });
    progress.finish();
    return ok;
  } catch (const Error& e) {
    progress.finish();
    wxMessageBox(_ERROR_("can't download classic back") + _("\n\n") + e.what(), _TITLE_("card backs"), wxOK | wxICON_ERROR, parent);
    return false;
  }
}

String card_back_label(const CardBack& back) {
  return back.id == CLASSIC_BACK_ID ? _LABEL_("classic card back") : String::FromUTF8(back.name);
}

// ----------------------------------------------------------------------------- : CardBackPreview

/// Shows a card back, the text can be dragged
class CardBackPreview : public wxPanel {
public:
  CardBackPreview(Window* parent, CardBackPictures& pictures, LetterPainter& letters, const std::function<void()>& on_move)
    : wxPanel(parent, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxBORDER_NONE | wxFULL_REPAINT_ON_RESIZE)
    , renderer(pictures, letters), on_move(on_move) {
    SetBackgroundStyle(wxBG_STYLE_PAINT);
    SetMinSize(wxSize(CARD_BACK_WIDTH / 2, CARD_BACK_HEIGHT / 2));
    Bind(wxEVT_PAINT, [this](wxPaintEvent&) { paint(); });
    Bind(wxEVT_LEFT_DOWN, &CardBackPreview::onLeftDown, this);
    Bind(wxEVT_LEFT_UP, [this](wxMouseEvent&) { stopDragging(); });
    Bind(wxEVT_MOUSE_CAPTURE_LOST, [this](wxMouseCaptureLostEvent&) { dragging = nullptr; });
    Bind(wxEVT_MOTION, &CardBackPreview::onMotion, this);
  }

  void setBack(CardBack* new_back) {
    stopDragging();
    back = new_back;
    update();
  }
  void update() {
    bitmap = wxBitmap();
    Refresh(false);
  }

private:
  CardBackRenderer renderer;
  std::function<void()> on_move;
  CardBack* back = nullptr;
  wxBitmap bitmap;
  CardBackPlaces places = {}; ///< In pixels of the bitmap
  CardBackLine* dragging = nullptr;
  wxPoint drag_start;
  int start_x = 0, start_y = 0;

  /// Where the card is drawn
  wxRect cardRect() const {
    const wxSize size = GetClientSize();
    const double scale = min(size.x / (double)CARD_BACK_WIDTH, size.y / (double)CARD_BACK_HEIGHT);
    const int width = max(1, (int)(CARD_BACK_WIDTH * scale)), height = max(1, (int)(CARD_BACK_HEIGHT * scale));
    return wxRect((size.x - width) / 2, (size.y - height) / 2, width, height);
  }

  void paint() {
    wxAutoBufferedPaintDC dc(this);
    dc.SetBackground(wxBrush(GetBackgroundColour()));
    dc.Clear();
    if (!back) return;
    const wxRect rect = cardRect();
    const double pixels = GetContentScaleFactor();
    const PixelSize size = {(int)lround(rect.width * pixels), (int)lround(rect.height * pixels)};
    if (!bitmap.IsOk() || bitmap.GetWidth() != size.width || bitmap.GetHeight() != size.height) {
      const Image image = raster_to_image(renderer.render(*back, size, &places));
      if (!image.IsOk()) {
        dc.SetPen(wxSystemSettings::GetColour(wxSYS_COLOUR_GRAYTEXT));
        dc.SetBrush(*wxTRANSPARENT_BRUSH);
        dc.DrawRoundedRectangle(rect, rect.width * 0.05);
        dc.SetFont(GetFont());
        dc.SetTextForeground(GetForegroundColour());
        dc.DrawLabel(_LABEL_("card back not available"), rect, wxALIGN_CENTER);
        return;
      }
      bitmap = wxBitmap(image);
      bitmap.SetScaleFactor(pixels);
    }
    dc.DrawBitmap(bitmap, rect.GetPosition());
  }

  /// The line of text at a position, if there is one that can be moved
  CardBackLine* findLine(const wxPoint& pos) {
    if (!back || back->id == CLASSIC_BACK_ID || !bitmap.IsOk()) return nullptr;
    const wxPoint origin = cardRect().GetPosition();
    const double pixels = GetContentScaleFactor();
    const int x = (int)((pos.x - origin.x) * pixels), y = (int)((pos.y - origin.y) * pixels);
    for (int i = BACK_LINE_COUNT - 1; i >= 0; --i) {
      const PixelRect& r = places[i];
      if (r.width > 0 && wxRect(r.x, r.y, r.width, r.height).Inflate(4).Contains(x, y)) return &back->lines[i];
    }
    return nullptr;
  }

  void onLeftDown(wxMouseEvent& ev) {
    dragging = findLine(ev.GetPosition());
    if (!dragging) return;
    drag_start = ev.GetPosition();
    start_x = dragging->move_x;
    start_y = dragging->move_y;
    CaptureMouse();
  }

  void onMotion(wxMouseEvent& ev) {
    if (!dragging) {
      SetCursor(findLine(ev.GetPosition()) ? wxCursor(wxCURSOR_SIZING) : wxNullCursor);
      return;
    }
    const double units = 1000.0 / cardRect().width;
    const wxPoint delta = ev.GetPosition() - drag_start;
    dragging->move_x = min(1000, max(-1000, start_x + (int)lround(delta.x * units)));
    dragging->move_y = min(1400, max(-1400, start_y + (int)lround(delta.y * units)));
    update();
    on_move();
  }

  void stopDragging() {
    dragging = nullptr;
    if (HasCapture()) ReleaseMouse();
  }
};

// ----------------------------------------------------------------------------- : CardBacksWindow

/// The fonts that can be used, those of the Magic templates that look like the lettering of real cards are first
static vector<String> available_fonts() {
  wxArrayString names = wxFontEnumerator::GetFacenames();
  names.Sort();
  vector<String> fonts;
  for (const Char* name : {_("Beleren Small Caps"), _("Beleren"), _("MagicMedieval"), _("ModMatrix"), _("Matrix")}) {
    if (names.Index(name) != wxNOT_FOUND) fonts.push_back(name);
  }
  FOR_EACH_CONST(name, names) {
    if (!name.StartsWith(_("@")) && find(fonts.begin(), fonts.end(), name) == fonts.end()) fonts.push_back(name);
  }
  return fonts;
}

CardBacksWindow::CardBacksWindow(Window* parent, const String& id)
  : wxDialog(parent, wxID_ANY, _TITLE_("card backs"), wxDefaultPosition, wxDefaultSize, wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER) {
  // init controls
  list = new wxListBox(this, wxID_ANY, wxDefaultPosition, wxSize(200, -1));
  wxButton* add_classic = new wxButton(this, wxID_ANY, _BUTTON_("new classic back"));
  wxButton* add_picture = new wxButton(this, wxID_ANY, _BUTTON_("new picture back"));
  remove = new wxButton(this, wxID_ANY, _BUTTON_("delete card back"));
  preview = new CardBackPreview(this, pictures, letters, [this] { onChange(); });
  hint = new wxStaticText(this, wxID_ANY, String(), wxDefaultPosition, wxDefaultSize, wxST_NO_AUTORESIZE | wxALIGN_CENTRE_HORIZONTAL);
  hint->SetMinSize(wxSize(-1, 2 * GetCharHeight() + 4));
  name = new wxTextCtrl(this, wxID_ANY);
  large_first_letter = new wxCheckBox(this, wxID_ANY, _LABEL_("large first letter"));
  crop = new wxButton(this, wxID_ANY, _BUTTON_("crop card back"));
  replace = new wxButton(this, wxID_ANY, _BUTTON_("replace card back picture"));
  export_image = new wxButton(this, wxID_ANY, _BUTTON_("export card back"));
  const vector<String> fonts = available_fonts();
  // init sizer
  wxSizer* s = new wxBoxSizer(wxVERTICAL);
    wxSizer* s2 = new wxBoxSizer(wxHORIZONTAL);
      wxSizer* s3 = new wxBoxSizer(wxVERTICAL);
        s3->Add(list, 1, wxEXPAND | wxBOTTOM, 8);
        s3->Add(add_classic, 0, wxEXPAND | wxBOTTOM, 4);
        s3->Add(add_picture, 0, wxEXPAND | wxBOTTOM, 4);
        s3->Add(remove, 0, wxEXPAND);
      s2->Add(s3, 0, wxEXPAND | wxRIGHT, 12);
      wxSizer* s4 = new wxBoxSizer(wxVERTICAL);
        s4->Add(preview, 1, wxEXPAND | wxBOTTOM, 8);
        s4->Add(hint, 0, wxEXPAND);
      s2->Add(s4, 1, wxEXPAND | wxRIGHT, 12);
      wxSizer* s5 = new wxBoxSizer(wxVERTICAL);
        s5->Add(new wxStaticText(this, wxID_ANY, _LABEL_("card back name")), 0, wxBOTTOM, 4);
        s5->Add(name, 0, wxEXPAND | wxBOTTOM, 8);
        s5->Add(createLine(BACK_TITLE, _LABEL_("card back title"), fonts), 0, wxEXPAND | wxBOTTOM, 8);
        s5->Add(createLine(BACK_SUBTITLE, _LABEL_("card back subtitle"), fonts), 0, wxEXPAND | wxBOTTOM, 8);
        s5->Add(createLine(BACK_FOOTER, _LABEL_("card back footer"), fonts), 0, wxEXPAND | wxBOTTOM, 8);
        s5->AddStretchSpacer();
        wxSizer* s6 = new wxBoxSizer(wxHORIZONTAL);
          s6->Add(crop, 1, wxRIGHT | wxRESERVE_SPACE_EVEN_IF_HIDDEN, 4);
          s6->Add(replace, 1, wxRESERVE_SPACE_EVEN_IF_HIDDEN);
        s5->Add(s6, 0, wxEXPAND);
      s2->Add(s5, 0, wxEXPAND);
    s->Add(s2, 1, wxEXPAND | wxALL, 12);
    wxSizer* s7 = new wxBoxSizer(wxHORIZONTAL);
      s7->Add(export_image);
      s7->AddStretchSpacer();
      wxButton* close = new wxButton(this, wxID_CLOSE);
      s7->Add(close);
    s->Add(s7, 0, wxEXPAND | (wxALL & ~wxTOP), 12);
  SetSizerAndFit(s);
  SetEscapeId(wxID_CLOSE);
  close->SetDefault();
  CentreOnParent();
  // events
  list->Bind(wxEVT_LISTBOX, [this](wxCommandEvent&) { if (list->GetSelection() != wxNOT_FOUND) select(list->GetSelection()); });
  add_classic->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { addClassic(); });
  add_picture->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { addPicture(); });
  remove->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { removeSelected(); });
  crop->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { cropPicture(); });
  replace->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { replacePicture(); });
  export_image->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { exportImage(); });
  name->Bind(wxEVT_TEXT, [this](wxCommandEvent&) {
    if (updating) return;
    current().name = name->GetValue().utf8_string();
    list->SetString(selected, name->GetValue());
    onChange();
  });
  large_first_letter->Bind(wxEVT_CHECKBOX, [this](wxCommandEvent&) {
    current().large_first_letter = large_first_letter->GetValue();
    onChange();
  });
  save_timer.Bind(wxEVT_TIMER, [this](wxTimerEvent&) { save(); });
  reload(id.utf8_string());
}

CardBacksWindow::~CardBacksWindow() {
  save();
}

wxSizer* CardBacksWindow::createLine(CardBackLineId id, const String& title, const vector<String>& fonts) {
  LineControls& c = lines[id];
  wxStaticBoxSizer* box = new wxStaticBoxSizer(wxVERTICAL, this, title);
  Window* parent = box->GetStaticBox();
  c.text = new wxTextCtrl(parent, wxID_ANY);
  c.font = new wxChoice(parent, wxID_ANY, wxDefaultPosition, wxSize(180, -1));
  wxArrayString names;
  names.Alloc(fonts.size());
  FOR_EACH_CONST(font, fonts) names.Add(font);
  c.font->Append(names);
  c.color = new wxColourPickerCtrl(parent, wxID_ANY);
  c.size = new wxSpinCtrl(parent, wxID_ANY, String(), wxDefaultPosition, wxDefaultSize, wxSP_ARROW_KEYS, 20, 400, 100);
  c.reset = new wxButton(parent, wxID_ANY, _BUTTON_("reset card back line"));
  c.font->SetToolTip(_LABEL_("card back font"));
  c.color->SetToolTip(_LABEL_("card back color"));
  c.size->SetToolTip(_LABEL_("card back text size"));
  box->Add(c.text, 0, wxEXPAND | wxALL, 4);
  wxSizer* row = new wxBoxSizer(wxHORIZONTAL);
    row->Add(c.font, 1, wxRIGHT, 4);
    row->Add(c.color, 0);
  box->Add(row, 0, wxEXPAND | (wxALL & ~wxTOP), 4);
  wxSizer* row2 = new wxBoxSizer(wxHORIZONTAL);
    row2->Add(new wxStaticText(parent, wxID_ANY, _LABEL_("card back size")), 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 4);
    row2->Add(c.size, 0, wxRIGHT, 4);
    row2->Add(new wxStaticText(parent, wxID_ANY, _("%")), 0, wxALIGN_CENTER_VERTICAL);
    row2->AddStretchSpacer();
    row2->Add(c.reset, 0);
  box->Add(row2, 0, wxEXPAND | (wxALL & ~wxTOP), 4);
  if (id == BACK_TITLE) {
    large_first_letter->Reparent(parent);
    box->Add(large_first_letter, 0, (wxALL & ~wxTOP), 4);
  }
  // events
  c.text->Bind(wxEVT_TEXT, [this, id](wxCommandEvent&) {
    if (updating) return;
    current().lines[id].text = lines[id].text->GetValue().utf8_string();
    onChange();
  });
  c.font->Bind(wxEVT_CHOICE, [this, id](wxCommandEvent&) {
    current().lines[id].font = lines[id].font->GetStringSelection().utf8_string();
    onChange();
  });
  c.color->Bind(wxEVT_COLOURPICKER_CHANGED, [this, id](wxColourPickerEvent& ev) {
    const wxColour color = ev.GetColour();
    current().lines[id].color = {color.Red(), color.Green(), color.Blue()};
    onChange();
  });
  c.size->Bind(wxEVT_SPINCTRL, [this, id](wxSpinEvent& ev) {
    if (updating) return;
    current().lines[id].size = ev.GetPosition();
    onChange();
  });
  c.reset->Bind(wxEVT_BUTTON, [this, id](wxCommandEvent&) {
    const CardBack normal = current().classic ? classic_card_back() : picture_card_back();
    current().lines[id] = normal.lines[id];
    if (id == BACK_TITLE) current().large_first_letter = normal.large_first_letter;
    updateControls();
    onChange();
  });
  return box;
}

void CardBacksWindow::select(int index) {
  if (!save()) {
    list->SetSelection(selected);
    return;
  }
  selected = index;
  list->SetSelection(index);
  updateControls();
  preview->setBack(&current());
}

void CardBacksWindow::updateControls() {
  updating = true;
  const CardBack& back = current();
  const bool editable = back.id != CLASSIC_BACK_ID;
  name->ChangeValue(String::FromUTF8(back.name));
  name->Enable(editable);
  for (int i = 0; i < BACK_LINE_COUNT; ++i) {
    const CardBackLine& line = back.lines[i];
    LineControls& c = lines[i];
    c.text->ChangeValue(String::FromUTF8(line.text));
    const String font = String::FromUTF8(line.font);
    if (!c.font->SetStringSelection(font)) c.font->SetSelection(c.font->Append(font)); // not installed
    c.color->SetColour(wxColour(line.color.r, line.color.g, line.color.b));
    c.size->SetValue(line.size);
    for (wxWindow* control : {(wxWindow*)c.text, (wxWindow*)c.font, (wxWindow*)c.color, (wxWindow*)c.size, (wxWindow*)c.reset}) control->Enable(editable);
  }
  large_first_letter->SetValue(back.large_first_letter);
  large_first_letter->Enable(editable);
  remove->Enable(editable);
  crop->Show(!back.classic);
  replace->Show(!back.classic);
  hint->SetLabel(editable ? _LABEL_("card back move hint") : _LABEL_("card back classic hint"));
  hint->Wrap(preview->GetSize().x);
  Layout();
  updating = false;
}

void CardBacksWindow::onChange() {
  changed = true;
  save_timer.StartOnce(SAVE_DELAY);
  preview->update();
}

bool CardBacksWindow::save() {
  save_timer.Stop();
  if (!changed) return true;
  try {
    store.save(current());
    changed = false;
  } catch (const Error& e) {
    handle_error(e);
  }
  return !changed;
}

void CardBacksWindow::reload(const std::string& id) {
  preview->setBack(nullptr); // it has a pointer to the old one
  backs = all_card_backs(store);
  selected = 0;
  list->Clear();
  for (size_t i = 0; i < backs.size(); ++i) {
    list->Append(card_back_label(backs[i]));
    if (backs[i].id == id) selected = (int)i;
  }
  select(selected);
}

// ----------------------------------------------------------------------------- : CardBacksWindow : Actions

void CardBacksWindow::addClassic() {
  if (!save()) return;
  CardBack back = classic_card_back();
  if (!prepare_card_back(this, back)) return;
  back.id.clear();
  back.name = unused_card_back_name(backs, _LABEL_("new card back").utf8_string());
  try {
    store.save(back);
  } catch (const Error& e) {
    handle_error(e);
  }
  reload(back.id);
  lines[BACK_TITLE].text->SetFocus();
  lines[BACK_TITLE].text->SelectAll();
}

void CardBacksWindow::addPicture() {
  if (!save()) return;
  String filename;
  CardBack back = picture_card_back();
  if (!choosePicture(filename, back.crop)) return;
  back.name = unused_card_back_name(backs, wxFileName(filename).GetName().utf8_string());
  try {
    store.setPicture(back, filename.utf8_string());
  } catch (const Error& e) {
    store.remove(back); // it has no picture
    handle_error(e);
  }
  reload(back.id);
}

void CardBacksWindow::replacePicture() {
  if (!save()) return;
  String filename;
  CardBack back = current();
  if (!choosePicture(filename, back.crop)) return;
  try {
    store.setPicture(back, filename.utf8_string());
    current() = back;
  } catch (const Error& e) {
    handle_error(e);
  }
  preview->update();
}

void CardBacksWindow::cropPicture() {
  if (cropPicture(CardBackFiles::pictureFile(current()), current().crop)) onChange();
}

bool CardBacksWindow::choosePicture(String& filename, PictureCrop& crop) {
  wxFileDialog dlg(this, _TITLE_("open image file"), settings.default_image_dir, String(), image_file_types(), wxFD_OPEN | wxFD_FILE_MUST_EXIST);
  if (dlg.ShowModal() != wxID_OK) return false;
  filename = dlg.GetPath();
  settings.default_image_dir = wxPathOnly(filename);
  return cropPicture(filename, crop);
}

bool CardBacksWindow::cropPicture(const String& filename, PictureCrop& crop) {
  Image image;
  if (!wxFileExists(filename) || !image_load_file(image, filename)) {
    wxMessageBox(_ERROR_("can't load image"), _TITLE_("card backs"), wxOK | wxICON_ERROR, this);
    return false;
  }
  const AlphaMask no_mask;
  ImageSliceWindow window(this, image, filename, _("card back/") + getSelected(), wxSize(CARD_BACK_WIDTH, CARD_BACK_HEIGHT), no_mask, &crop);
  if (window.ShowModal() != wxID_OK) return false;
  crop = window.getCrop();
  return true;
}

void CardBacksWindow::removeSelected() {
  const String question = _LABEL_1_("delete card back question", String::FromUTF8(current().name));
  if (wxMessageBox(question, _TITLE_("card backs"), wxYES_NO | wxNO_DEFAULT | wxICON_QUESTION, this) != wxYES) return;
  save_timer.Stop();
  changed = false;
  try {
    store.remove(current());
  } catch (const Error& e) {
    handle_error(e);
  }
  reload(selected > 1 ? backs[selected - 1].id : std::string(CLASSIC_BACK_ID));
}

void CardBacksWindow::exportImage() {
  save();
  if (!prepare_card_back(this, current())) return;
  wxFileDialog dlg(this, _TITLE_("save image"), settings.default_export_dir, clean_filename(String::FromUTF8(current().name)) + _(".png"),
                   _("PNG images (*.png)|*.png|JPEG images (*.jpg)|*.jpg"), wxFD_SAVE | wxFD_OVERWRITE_PROMPT);
  if (dlg.ShowModal() != wxID_OK) return;
  settings.default_export_dir = wxPathOnly(dlg.GetPath());
  const String filename = add_extension(dlg.GetPath(), dlg.GetFilterIndex() == 1 ? _(".jpg") : _(".png"));
  Image image = render_card_back(current());
  bool ok = image.IsOk();
  if (ok) {
    image.SetOption(wxIMAGE_OPTION_RESOLUTIONUNIT, wxIMAGE_RESOLUTION_INCHES);
    image.SetOption(wxIMAGE_OPTION_RESOLUTIONX, 600);
    image.SetOption(wxIMAGE_OPTION_RESOLUTIONY, 600);
    image.SetOption(wxIMAGE_OPTION_QUALITY, 95);
    ok = image.SaveFile(filename);
  }
  if (!ok) wxMessageBox(_ERROR_1_("can't save card back", filename), _TITLE_("card backs"), wxOK | wxICON_ERROR, this);
  preview->update();
}

String show_card_backs_window(Window* parent, const String& id) {
  prepare_card_back(parent, classic_card_back()); // without it the window can still be used for other pictures
  CardBacksWindow window(parent, id);
  window.ShowModal();
  return window.getSelected();
}

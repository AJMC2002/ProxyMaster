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
#include <gui/control/card_back_preview.hpp>
#include <gui/image_slice_window.hpp>
#include <gui/packages_window.hpp>
#include <gui/util.hpp>
#include <util/error.hpp>
#include <util/file_utils.hpp>
#include <wx/clrpicker.h>
#include <wx/filename.h>
#include <wx/fontenum.h>
#include <wx/slider.h>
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

// ----------------------------------------------------------------------------- : Pictures

bool choose_card_back_picture(Window* parent, CardBack& back, String& filename) {
  if (filename.empty()) {
    wxFileDialog dlg(parent, _TITLE_("open image file"), settings.default_image_dir, String(), image_file_types(), wxFD_OPEN | wxFD_FILE_MUST_EXIST);
    if (dlg.ShowModal() != wxID_OK) return false;
    filename = dlg.GetPath();
    settings.default_image_dir = wxPathOnly(filename);
  }
  return crop_card_back_picture(parent, back, filename);
}

bool crop_card_back_picture(Window* parent, CardBack& back, const String& filename) {
  Image image;
  if (!wxFileExists(filename) || !image_load_file(image, filename)) {
    wxMessageBox(_ERROR_("can't load image"), _TITLE_("card backs"), wxOK | wxICON_ERROR, parent);
    return false;
  }
  const AlphaMask no_mask;
  const PixelSize size = card_back_picture_size(back, {CARD_BACK_WIDTH, CARD_BACK_HEIGHT});
  ImageSliceWindow window(parent, image, filename, _("card back/") + String::FromUTF8(back.id), wxSize(size.width, size.height), no_mask, &back.crop);
  if (window.ShowModal() != wxID_OK) return false;
  back.crop = window.getCrop();
  return true;
}

bool change_card_back_picture(Window* parent, CardBackLibrary& library, const String& chosen) {
  String filename = chosen;
  CardBack back = library.current();
  back.crop = PictureCrop();
  if (back.classic) back.crop.background.a = 0; // the leather is behind it
  if (!choose_card_back_picture(parent, back, filename)) return false;
  try {
    if (library.canChange()) library.setPicture(filename.utf8_string(), back.crop);
    else library.add(back, _LABEL_("new card back").utf8_string(), filename.utf8_string());
    return true;
  } catch (const Error& e) {
    handle_error(e);
    return false;
  }
}

String card_back_label(const CardBack& back) {
  return back.id == CLASSIC_BACK_ID ? _LABEL_("classic card back") : String::FromUTF8(back.name);
}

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
  preview = new CardBackPreview(this, library, pictures, letters, {[this] { onChange(); }, [this](const String& filename) { changePicture(filename); }, [] {}});
  preview->SetMinSize(wxSize(440, 440 * CARD_BACK_HEIGHT / CARD_BACK_WIDTH));
  hint = new wxStaticText(this, wxID_ANY, String(), wxDefaultPosition, wxDefaultSize, wxST_NO_AUTORESIZE | wxALIGN_CENTRE_HORIZONTAL);
  hint->SetMinSize(wxSize(-1, 2 * GetCharHeight() + 4));
  name = new wxTextCtrl(this, wxID_ANY);
  large_first_letter = new wxCheckBox(this, wxID_ANY, _LABEL_("large first letter"));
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
        s5->Add(createPictureBox(), 0, wxEXPAND);
        s2->Add(s5, 0, wxEXPAND);
        preview->setTextFields({lines[BACK_TITLE].text, lines[BACK_SUBTITLE].text, lines[BACK_FOOTER].text});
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
        export_image->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { exportImage(); });
        name->Bind(wxEVT_TEXT, [this](wxCommandEvent&) {
          if (updating) return;
          current().name = name->GetValue().utf8_string();
          list->SetString((int)library.selectedIndex(), name->GetValue());
          onChange();
        });
        large_first_letter->Bind(wxEVT_CHECKBOX, [this](wxCommandEvent&) {
          current().large_first_letter = large_first_letter->GetValue();
          onChange();
        });
        save_timer.Bind(wxEVT_TIMER, [this](wxTimerEvent&) { save(); });
        library.load(id.utf8_string());
        updateList();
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

wxSizer* CardBacksWindow::createPictureBox() {
  picture_box = new wxStaticBoxSizer(wxVERTICAL, this, _LABEL_("card back picture"));
  Window* parent = picture_box->GetStaticBox();
  choose_picture = new wxButton(parent, wxID_ANY, _BUTTON_("choose card back picture"));
  crop = new wxButton(parent, wxID_ANY, _BUTTON_("crop card back"));
  remove_picture = new wxButton(parent, wxID_ANY, _BUTTON_("remove card back picture"));
  opacity = new wxSlider(parent, wxID_ANY, 100, 0, 100);
  blend = new wxChoice(parent, wxID_ANY);
  blend->Append(_LABEL_("blend normal")); // in the same order as PictureBlend
  blend->Append(_LABEL_("blend overlay"));
  blend->Append(_LABEL_("blend multiply"));
  gems_on_top = new wxCheckBox(parent, wxID_ANY, _LABEL_("gems on top"));
  wxSizer* s = new wxBoxSizer(wxHORIZONTAL);
  s->Add(choose_picture, 1, wxRIGHT, 4);
  s->Add(crop, 0, wxRIGHT, 4);
  s->Add(remove_picture, 0);
  picture_box->Add(s, 0, wxEXPAND | wxALL, 4);
  oval_options = new wxBoxSizer(wxVERTICAL);
  wxFlexGridSizer* s2 = new wxFlexGridSizer(2, 4, 8);
  s2->AddGrowableCol(1);
  s2->Add(new wxStaticText(parent, wxID_ANY, _LABEL_("card back opacity")), 0, wxALIGN_CENTER_VERTICAL);
  s2->Add(opacity, 1, wxEXPAND);
  s2->Add(new wxStaticText(parent, wxID_ANY, _LABEL_("card back blend")), 0, wxALIGN_CENTER_VERTICAL);
  s2->Add(blend, 1, wxEXPAND);
  oval_options->Add(s2, 0, wxEXPAND | wxBOTTOM, 4);
  oval_options->Add(gems_on_top);
  picture_box->Add(oval_options, 0, wxEXPAND | (wxALL & ~wxTOP), 4);
  // events
  choose_picture->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { changePicture(String()); });
  crop->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { cropPicture(); });
  remove_picture->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { removePicture(); });
  opacity->Bind(wxEVT_SLIDER, [this](wxCommandEvent&) {
    current().opacity = opacity->GetValue();
    onChange();
  });
  blend->Bind(wxEVT_CHOICE, [this](wxCommandEvent&) {
    current().blend = (PictureBlend)blend->GetSelection();
    onChange();
  });
  gems_on_top->Bind(wxEVT_CHECKBOX, [this](wxCommandEvent&) {
    current().gems_on_top = gems_on_top->GetValue();
    onChange();
  });
  return picture_box;
}

void CardBacksWindow::select(int index) {
  attempt([&] { library.select(index); });
  list->SetSelection((int)library.selectedIndex());
  updateControls();
  preview->update();
}

void CardBacksWindow::updateList() {
  list->Clear();
  FOR_EACH_CONST(back, library.all()) list->Append(card_back_label(back));
  list->SetSelection((int)library.selectedIndex());
  updateControls();
  preview->update();
}

void CardBacksWindow::updateControls() {
  updating = true;
  const CardBack& back = current();
  const bool editable = library.canChange();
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
  const bool has_picture = !back.picture.empty();
  picture_box->GetStaticBox()->SetLabel(back.classic ? _LABEL_("card back oval picture") : _LABEL_("card back picture"));
  opacity->SetValue(back.opacity);
  blend->SetSelection(back.blend);
  gems_on_top->SetValue(back.gems_on_top);
  choose_picture->Enable(editable);
  crop->Enable(editable && has_picture);
  remove_picture->Enable(editable && has_picture);
  for (wxWindow* control : {(wxWindow*)opacity, (wxWindow*)blend, (wxWindow*)gems_on_top}) control->Enable(editable && has_picture);
  // there is nothing behind a picture of the whole back
  remove_picture->Show(back.classic);
  oval_options->ShowItems(back.classic);
  hint->SetLabel(editable ? _LABEL_("card back move hint") : _LABEL_("card back classic hint"));
  hint->Wrap(preview->GetSize().x);
  Layout();
  updating = false;
}

void CardBacksWindow::onChange() {
  library.change();
  save_timer.StartOnce(SAVE_DELAY);
  preview->update();
}

bool CardBacksWindow::save() {
  save_timer.Stop();
  return attempt([&] { library.save(); });
}

bool CardBacksWindow::attempt(const std::function<void()>& action) {
  try {
    action();
    return true;
  } catch (const Error& e) {
    handle_error(e);
    return false;
  }
}

// ----------------------------------------------------------------------------- : CardBacksWindow : Actions

void CardBacksWindow::addClassic() {
  if (!save() || !prepare_card_back(this, classic_card_back())) return;
  attempt([&] { library.add(classic_card_back(), _LABEL_("new card back").utf8_string()); });
  updateList();
  lines[BACK_TITLE].text->SetFocus();
  lines[BACK_TITLE].text->SelectAll();
}

void CardBacksWindow::addPicture() {
  if (!save()) return;
  String filename;
  CardBack back = picture_card_back();
  if (!choose_card_back_picture(this, back, filename)) return;
  attempt([&] { library.add(back, wxFileName(filename).GetName().utf8_string(), filename.utf8_string()); });
  updateList();
}

void CardBacksWindow::changePicture(const String& filename) {
  if (save() && change_card_back_picture(this, library, filename)) updateList();
}

void CardBacksWindow::removePicture() {
  if (!save()) return;
  attempt([&] { library.removePicture(); });
  choose_picture->SetFocus(); // the other buttons are disabled now, a disabled button would keep the keyboard
  updateControls();
  preview->update();
}

void CardBacksWindow::cropPicture() {
  if (crop_card_back_picture(this, current(), CardBackFiles::pictureFile(current()))) onChange();
}

void CardBacksWindow::removeSelected() {
  const String question = _LABEL_1_("delete card back question", String::FromUTF8(current().name));
  if (wxMessageBox(question, _TITLE_("card backs"), wxYES_NO | wxNO_DEFAULT | wxICON_QUESTION, this) != wxYES) return;
  save_timer.Stop();
  attempt([&] { library.remove(); });
  updateList();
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

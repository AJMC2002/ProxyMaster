//+----------------------------------------------------------------------------+
//| Description:  Magic Set Editor - Program to make card games                |
//| Copyright:    (C) Twan van Laarhoven and the other MSE developers          |
//| License:      GNU General Public License 2 or later (see file COPYING)     |
//+----------------------------------------------------------------------------+

// ----------------------------------------------------------------------------- : Includes

#include <util/prec.hpp>
#include <gui/set_symbol_window.hpp>
#include <gui/add_cards.hpp>
#include <gui/packages_window.hpp>
#include <gui/symbol/window.hpp>
#include <gui/util.hpp>
#include <data/action/value.hpp>
#include <data/card.hpp>
#include <data/field/symbol.hpp>
#include <data/format/image_to_symbol.hpp>
#include <data/scryfall.hpp>
#include <data/set.hpp>
#include <data/settings.hpp>
#include <data/stylesheet.hpp>
#include <gfx/gfx.hpp>
#include <render/symbol/filter.hpp>
#include <util/file_utils.hpp>
#include <util/rotation.hpp>
#include <util/version.hpp>
#include <wx/bmpbndl.h>
#include <wx/radiobut.h>
#include <wx/statbmp.h>

// ----------------------------------------------------------------------------- : Choosing

void choose_set_symbol(Window* parent, const SetP& set, const SymbolValueP& value, const CardP& card) {
  SetSymbolWindow window(parent, set, value);
  if (window.ShowModal() != wxID_OK) return;
  if (window.isChanged()) {
    LocalFileName filename;
    if (window.getSymbol()) {
      filename = set->newFileName(value->fieldP->name, _(".mse-symbol")); // a new unique name in the package
      set->writeFile(filename.toStringForKey(), window.getSymbol(), file_version_symbol);
    }
    auto action = value_action(value, filename);
    action->setCard(card);
    set->actions.addAction(std::move(action));
  }
  if (window.wantsToDraw()) {
    (new SymbolWindow(nullptr, make_unique<ValueActionPerformer>(value, card, set)))->Show();
  }
}

// ----------------------------------------------------------------------------- : Pictures

static Image load_symbol_picture(const String& filename) {
  Image image;
  #ifdef wxHAS_SVG
  if (filename.Lower().EndsWith(_(".svg"))) {
    const wxSize size(512, 512);
    const wxBitmapBundle bundle = wxBitmapBundle::FromSVGFile(filename, size);
    if (bundle.IsOk()) image = bundle.GetBitmap(size).ConvertToImage();
  } else
  #endif
  image_load_file(image, filename);
  if (!image.Ok()) {
    queue_message(MESSAGE_ERROR, _ERROR_("can't load image"));
    return Image();
  }
  if (image.HasMask() && !image.HasAlpha()) image.InitAlpha();
  return trim_symbol_picture(image);
}

/// The variations of a symbol that can be seen on the cards of a set
static vector<SymbolVariationP> symbol_variations(Set& set, const FieldP& field) {
  vector<SymbolVariationP> out;
  auto add = [&](StyleSheet& stylesheet) {
    auto style = dynamic_pointer_cast<SymbolStyle>(stylesheet.styleFor(field));
    if (!style) return;
    FOR_EACH(variation, style->variations) {
      const String& name = variation->name;
      // the watermark has no colors, and the others look like the normal version of that rarity
      if (name == _("watermark") || name.StartsWith("old") || name.StartsWith("inverted")) continue;
      if (none_of(out.begin(), out.end(), [&](const SymbolVariationP& v) { return v->name == name; })) out.push_back(variation);
    }
  };
  add(*set.stylesheet);
  FOR_EACH(card, set.cards) add(*set.stylesheetForP(card));
  return out;
}

// ----------------------------------------------------------------------------- : SetSymbolWindow

SetSymbolWindow::SetSymbolWindow(Window* parent, const SetP& set, const SymbolValueP& value)
  : wxDialog(parent, wxID_ANY, _TITLE_("set symbol"))
  , set(set)
{
  if (!value->filename.empty()) {
    try {
      symbol = set->readFile<SymbolP>(value->filename);
      if (SymbolPictureP p = symbol->ownPictureFor(String())) picture = p->image();
    } catch (const Error& e) {
      handle_error(e);
    }
  }
  // init controls
  wxButton* choose = new wxButton(this, wxID_ANY, _BUTTON_("symbol picture"));
  choose->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { usePicture(choosePicture()); });
  wxButton* official = nullptr;
  if (can_look_up_cards(set)) {
    official = new wxButton(this, wxID_ANY, _BUTTON_("official symbol"));
    official->SetToolTip(_HELP_("official symbol"));
    official->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { usePicture(downloadPicture()); });
  }
  wxButton* draw_button = new wxButton(this, wxID_ANY, _BUTTON_("draw symbol"));
  draw_button->SetToolTip(_HELP_("draw symbol"));
  draw_button->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) {
    draw = true;
    EndModal(wxID_OK);
  });
  remove_all  = new wxButton(this, wxID_ANY, _BUTTON_("remove symbol"));
  remove_all->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) {
    symbol = SymbolP();
    picture = Image();
    onSymbolChange();
  });
  recolor     = new wxRadioButton(this, wxID_ANY, _BUTTON_("recolor symbol"), wxDefaultPosition, wxDefaultSize, wxRB_GROUP);
  keep_colors = new wxRadioButton(this, wxID_ANY, _BUTTON_("keep symbol colors"));
  recolor    ->Bind(wxEVT_RADIOBUTTON, [this](wxCommandEvent&) { onColorChoice(); });
  keep_colors->Bind(wxEVT_RADIOBUTTON, [this](wxCommandEvent&) { onColorChoice(); });
  // init sizers
  wxSizer* s = new wxBoxSizer(wxVERTICAL);
    wxSizer* s2 = new wxBoxSizer(wxHORIZONTAL);
      s2->Add(choose);
      if (official) s2->Add(official, 0, wxLEFT, 8);
      s2->Add(draw_button, 0, wxLEFT, 8);
      s2->AddStretchSpacer();
      s2->Add(remove_all, 0, wxLEFT, 24);
    s->Add(s2, 0, wxEXPAND | wxALL, 12);
    s->Add(recolor,     0, wxLEFT | wxRIGHT, 12);
    s->Add(keep_colors, 0, wxLEFT | wxRIGHT, 12);
    wxStaticBoxSizer* s3 = new wxStaticBoxSizer(wxVERTICAL, this, _LABEL_("symbol variations"));
      wxWindow* box = s3->GetStaticBox();
      wxFlexGridSizer* s4 = new wxFlexGridSizer(4, 12, 12);
      FOR_EACH_CONST(variation, symbol_variations(*set, value->fieldP)) {
        const String name = variation->name;
        Variation v;
        v.variation = variation;
        v.preview = new wxStaticBitmap(box, wxID_ANY, wxNullBitmap);
        v.remove  = new wxButton(box, wxID_ANY, _BUTTON_("remove own symbol picture"));
        v.remove->SetToolTip(_HELP_("remove own symbol picture"));
        v.remove->Bind(wxEVT_BUTTON, [this, name](wxCommandEvent&) {
          symbol->setPicture(name, SymbolPictureP());
          onSymbolChange();
        });
        wxButton* own = new wxButton(box, wxID_ANY, _BUTTON_("own symbol picture"));
        own->SetToolTip(_HELP_("own symbol picture"));
        own->Bind(wxEVT_BUTTON, [this, name](wxCommandEvent&) { setOwnPicture(name, choosePicture()); });
        wxSizer* s5 = new wxBoxSizer(wxVERTICAL);
          s5->Add(new wxStaticText(box, wxID_ANY, capitalize_sentence(name)));
          s5->Add(v.preview, 0, wxTOP, 4);
        s4->Add(s5);
        wxSizer* s6 = new wxBoxSizer(wxVERTICAL);
          s6->Add(own, 0, wxEXPAND);
          s6->Add(v.remove, 0, wxEXPAND | wxTOP | wxRESERVE_SPACE_EVEN_IF_HIDDEN, 4);
        s4->Add(s6, 0, wxALIGN_BOTTOM);
        variations.push_back(v);
      }
      s3->Add(s4, 1, wxEXPAND | wxALL, 8);
    s->Add(s3, 1, wxEXPAND | wxALL, 12);
    s->Add(CreateButtonSizer(wxOK | wxCANCEL), 0, wxEXPAND | (wxALL & ~wxTOP), 12);
  updateControls();
  SetSizerAndFit(s);
  CentreOnParent();
}

Image SetSymbolWindow::choosePicture() {
  wxFileDialog dialog(this, _TITLE_("open image file"), settings.default_symbol_dir, _(""),
    _LABEL_("image files") + _("|*.svg;*.png;*.jpg;*.jpeg;*.webp;*.bmp;*.gif;*.tif;*.tiff"), wxFD_OPEN | wxFD_FILE_MUST_EXIST);
  if (dialog.ShowModal() != wxID_OK) return Image();
  settings.default_symbol_dir = wxPathOnly(dialog.GetPath());
  return load_symbol_picture(dialog.GetPath());
}

Image SetSymbolWindow::downloadPicture() {
  const String code = wxGetTextFromUser(_LABEL_("official set code"), _TITLE_("official symbol"), String(), this).Trim().Trim(false);
  // not in a DownloadDirectory, there can only be one of those and it is used while downloading
  const String temp = code.empty() ? String() : wxFileName::CreateTempFileName(_("mse-symbol"));
  if (temp.empty()) return Image();
  const String svg = temp + _(".svg");
  Image image;
  PackagesProgressDialog progress(this, 0, 1);
  progress.SetTitle(_TITLE_("official symbol"));
  try {
    const bool ok = download_set_symbol(code, svg, [&](long long, long long) {
      return progress.setDetail(0, -1, _LABEL_("connecting updates"));
    });
    if (ok && wxFileExists(svg)) image = load_symbol_picture(svg);
    else if (ok) queue_message(MESSAGE_ERROR, _ERROR_1_("no such set", code));
  } catch (const Error& e) {
    handle_error(e);
  }
  progress.finish();
  remove_file(temp);
  if (wxFileExists(svg)) remove_file(svg);
  return image;
}

void SetSymbolWindow::usePicture(const Image& new_picture) {
  if (!new_picture.Ok()) return;
  SymbolP new_symbol = picture_to_symbol(new_picture);
  if (!new_symbol) {
    queue_message(MESSAGE_ERROR, _ERROR_("no shape in picture"));
    return;
  }
  // the pictures for single variations are still used
  if (symbol) new_symbol->pictures = symbol->pictures;
  symbol = new_symbol;
  picture = new_picture;
  onColorChoice();
}

void SetSymbolWindow::onColorChoice() {
  if (!symbol || !picture.Ok()) return;
  symbol->setPicture(String(), keep_colors->GetValue() ? make_intrusive<SymbolPicture>(String(), picture) : SymbolPictureP());
  onSymbolChange();
}

void SetSymbolWindow::setOwnPicture(const String& variation, const Image& new_picture) {
  if (!new_picture.Ok()) return;
  if (!symbol) symbol = default_symbol();
  symbol->setPicture(variation, make_intrusive<SymbolPicture>(variation, new_picture));
  onSymbolChange();
}

void SetSymbolWindow::onSymbolChange() {
  changed = true;
  updateControls();
}

void SetSymbolWindow::updateControls() {
  remove_all->Enable((bool)symbol);
  // without the picture we don't know its colors
  recolor    ->Enable(picture.Ok());
  keep_colors->Enable(picture.Ok());
  if (symbol) (symbol->ownPictureFor(String()) ? keep_colors : recolor)->SetValue(true);
  const SymbolP shown = symbol ? symbol : default_symbol();
  const wxSize size(96, 72);
  FOR_EACH(v, variations) {
    const Image image = render_symbol(shown, *v.variation, size.x - 12, size.y - 12);
    Bitmap bitmap(size.x, size.y);
    {
      wxMemoryDC dc(bitmap);
      const RealRect rect(0, 0, size.x, size.y);
      RotatedDC rdc(dc, 0, rect, 1, QUALITY_LOW);
      draw_checker(rdc, rect); // always light, because cards are too
      dc.DrawBitmap(Bitmap(image), (size.x - image.GetWidth()) / 2, (size.y - image.GetHeight()) / 2, true);
    }
    v.preview->SetBitmap(bitmap);
    v.remove->Show(symbol && symbol->ownPictureFor(v.variation->name));
  }
}

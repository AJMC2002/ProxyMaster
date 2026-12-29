//+----------------------------------------------------------------------------+
//| Description:  Magic Set Editor - Program to make card games                |
//| Copyright:    (C) Twan van Laarhoven and the other MSE developers          |
//| License:      GNU General Public License 2 or later (see file COPYING)     |
//+----------------------------------------------------------------------------+

// ----------------------------------------------------------------------------- : Includes

#include <util/prec.hpp>
#include <gui/value/image.hpp>
#include <gui/image_slice_window.hpp>
#include <data/format/clipboard.hpp>
#include <data/action/value.hpp>
#include <data/card.hpp>
#include <data/settings.hpp>
#include <data/stylesheet.hpp>
#include <util/window_id.hpp>
#include <wx/clipbrd.h>
#include <gui/util.hpp>

// ----------------------------------------------------------------------------- : ImageValueEditor

IMPLEMENT_VALUE_EDITOR(Image) {}

// ----------------------------------------------------------------------------- : Drawing

void ImageValueEditor::draw(RotatedDC& dc) {
  if (!nativeLook()) {
    ImageValueViewer::draw(dc);
    return;
  }
  // in the UI (styling or set field) show a preview of the image
  drawFieldBorder(dc);
  RealRect rect = dc.getInternalRect();
  draw_checker(dc, rect, settings.darkMode()); // shows transparency, and a background if there is no image
  updatePreview(max(0, (int)rect.width), max(0, (int)rect.height));
  if (preview_bitmap.Ok()) {
    RealSize size(preview_bitmap.GetWidth(), preview_bitmap.GetHeight());
    // left aligned, vertically centered
    dc.DrawBitmap(preview_bitmap, align_in_rect((Alignment)(ALIGN_MIDDLE | ALIGN_LEFT), size, rect));
  } else {
    // no image (or it could not be loaded), show a hint
    dc.SetFont(wxFont(10,wxFONTFAMILY_SWISS,wxFONTSTYLE_NORMAL,wxFONTWEIGHT_NORMAL));
    dc.SetTextForeground(checker_text_color(settings.darkMode()));
    String label = _LABEL_("load image");
    RealSize text_size = dc.GetTextExtent(label);
    dc.DrawText(label, align_in_rect(ALIGN_MIDDLE_CENTER, text_size, rect));
  }
}

void ImageValueEditor::updatePreview(int w, int h) {
  if (preview_valid && preview_w == w && preview_h == h) return;
  // set the cache state first, so a file that fails to load is not retried on every redraw
  preview_valid = true;
  preview_w = w;
  preview_h = h;
  preview_bitmap = Bitmap();
  if (value().filename.empty() || w < 1 || h < 1) return;
  try {
    auto image_file = getLocalPackage().openIn(value().filename);
    Image image;
    if (!image_load_file(image, *image_file) || !image.Ok()) return;
    // scale to fit, keeping the aspect ratio
    double scale = min(w / (double)image.GetWidth(), h / (double)image.GetHeight());
    int new_w = max(1, (int)(image.GetWidth()  * scale));
    int new_h = max(1, (int)(image.GetHeight() * scale));
    image.Rescale(new_w, new_h, wxIMAGE_QUALITY_HIGH);
    preview_bitmap = Bitmap(image);
  } catch (const Error& e) {
    handle_error(e);
  }
}

void ImageValueEditor::onValueChange() {
  ImageValueViewer::onValueChange();
  preview_valid = false;
  preview_bitmap = Bitmap();
}

void ImageValueEditor::determineSize(bool) {
  if (style().height == 0) style().height = 50;
  bounding_box.height = 50;
}

// ----------------------------------------------------------------------------- : Events

bool ImageValueEditor::onLeftDClick(const RealPoint&, wxMouseEvent&) {
  chooseImage();
  return true;
}

bool ImageValueEditor::onContextMenu(wxMenu& m, wxContextMenuEvent&) {
  m.InsertSeparator(0);
  if (!value().filename.empty()) m.Insert(0, make_menu_item_tr(&m, ID_ADJUST_IMAGE, nullptr, "adjust_image"));
  m.Insert(0, make_menu_item_tr(&m, ID_CHOOSE_IMAGE, "open", "choose_image"));
  return true;
}

bool ImageValueEditor::onCommand(int id) {
  if      (id == ID_CHOOSE_IMAGE) chooseImage();
  else if (id == ID_ADJUST_IMAGE) adjustImage();
  else return false;
  return true;
}

bool ImageValueEditor::onDropFile(const String& filename) {
  if (!wxImage::CanRead(filename)) return false;
  // the program the file comes from waits until the drop is done, so don't show a window yet
  DataEditor& parent = editor();
  ValueViewer* viewer = this;
  CardP card = parent.getCard();
  parent.CallAfter([this, &parent, viewer, card, filename]{
    // otherwise this could be gone, or show another card
    if (parent.isSelected(viewer) && parent.getCard() == card) loadImage(filename);
  });
  return true;
}

String ImageValueEditor::hint() const {
  return _LABEL_("image field");
}

String ImageValueEditor::cardName() const {
  CardP card = parent.getCard();
  return (card ? card->uid : getLocalPackage().absoluteFilename()) + _("/") + field().name; // a card can have more pictures
}

void ImageValueEditor::chooseImage() {
  String directory = settings.default_image_dir;
  String filename = _("");
  String cardname = cardName();
  if (ImageSliceWindow::previously_used_settings_path.find(cardname) != ImageSliceWindow::previously_used_settings_path.end()) {
    String filepath = ImageSliceWindow::previously_used_settings_path[cardname];
    size_t pos = filepath.rfind(wxFileName::GetPathSeparator());
    if (pos != String::npos) {
      directory = filepath.substr(0, pos+1);
      filename = filepath.substr(pos+1);
    }
  }
  wxFileDialog dlg(wxGetTopLevelParent(&editor()), _TITLE_("open image file"), directory, filename,
    _("All images|*.bmp;*.jpg;*.jpeg;*.png;*.webp;*.gif;*.tif;*.tiff|Windows bitmaps (*.bmp)|*.bmp|JPEG images (*.jpg;*.jpeg)|*.jpg;*.jpeg|PNG images (*.png)|*.png|WebP images (*.webp)|*.webp|GIF images (*.gif)|*.gif|TIFF images (*.tif;*.tiff)|*.tif;*.tiff"),
    wxFD_OPEN | wxFD_FILE_MUST_EXIST);
  if (dlg.ShowModal() == wxID_OK) {
    filename = dlg.GetPath();
    settings.default_image_dir = wxPathOnly(filename);
    loadImage(filename);
  }
}

void ImageValueEditor::adjustImage() {
  // start with the original if this picture was made from it, that has more detail and the parts that were cut off
  const String cardname = cardName();
  auto original = ImageSliceWindow::previously_used_settings_path.find(cardname);
  auto result   = ImageSliceWindow::previous_results.find(cardname);
  if (original != ImageSliceWindow::previously_used_settings_path.end() && result != ImageSliceWindow::previous_results.end() &&
      result->second == value().filename.toStringForKey() && wxFileExists(original->second)) {
    Image image;
    if (image_load_file(image, original->second)) {
      sliceImage(image, original->second, cardname);
      return;
    }
  }
  try {
    Image image;
    auto image_file = getLocalPackage().openIn(value().filename);
    if (image_load_file(image, *image_file)) sliceImage(image, value().filename.toStringForKey(), cardname);
  } catch (const Error& e) {
    handle_error(e);
  }
}

void ImageValueEditor::loadImage(const String& filename) {
  wxImage image;
  if (!image_load_file(image, filename)) queue_message(MESSAGE_ERROR, _ERROR_("can't load image"));
  else sliceImage(image, filename, cardName());
}

void ImageValueEditor::sliceImage(const Image& image, const String& filename, const String& cardname) {
  if (!image.Ok()) return;
  // determine import scale based on the user's settings.
  double import_scale = 1.0;
  const CardP& card = editor().getCard();
  if (card) {
    StyleSheetP stylesheet = card->stylesheet;
    if (!stylesheet) stylesheet = editor().getSet()->stylesheet;
    if (stylesheet) import_scale = settings.importScaleSettingsFor(*stylesheet);
  }
  RealSize target_size = RealSize(style().getSize() * import_scale);
  target_size = RealSize((int)target_size.width, (int)target_size.height);
  // mask
  GeneratedImage::Options options((int)target_size.width, (int)target_size.height, &parent.getStylePackage(), &parent.getLocalPackage());
  AlphaMask mask;
  style().mask.getNoCache(options, mask);
  // slice
  ImageSliceWindow s(wxGetTopLevelParent(&editor()), image, filename, cardname, target_size, mask);
  // clicked ok?
  if (s.ShowModal() == wxID_OK) {
    // store the image into the set
    LocalFileName new_image_file = getLocalPackage().newFileName(field().name, _(".png")); // a new unique name in the package
    Image img = s.getImage();
    String out_path = getLocalPackage().nameOut(new_image_file);
    // always use PNG images, see #69. Disk space is cheap anyway.
    if (!retry_io([&]{ return img.SaveFile(out_path, wxBITMAP_TYPE_PNG); })) {
      queue_message(MESSAGE_ERROR, _ERROR_1_("can't write image to set", out_path));
      return;
    }
    ImageSliceWindow::previous_results[cardname] = new_image_file.toStringForKey();
    addAction(value_action(valueP(), new_image_file));
  }
}

// ----------------------------------------------------------------------------- : Clipboard

bool ImageValueEditor::canCopy() const {
  return !value().filename.empty();
}

bool ImageValueEditor::canPaste() const {
  return (wxTheClipboard->IsSupported(wxImageDataObject().GetFormat()) ||
          wxTheClipboard->IsSupported(wxDF_BITMAP) ||
          wxTheClipboard->IsSupported(wxDF_FILENAME)) &&
        !wxTheClipboard->IsSupported(CardsDataObject::format); // we don't want to (accidentally) paste card images
}

bool ImageValueEditor::doCopy() {
  // load image
  auto image_file = getLocalPackage().openIn(value().filename);
  Image image;
  if (!image_load_file(image, *image_file)) return false;
  // set data
  if (!wxTheClipboard->Open()) return false;
  wxDataObjectComposite* composite = new wxDataObjectComposite();
  composite->Add(new wxImageDataObject(image), true);
  composite->Add(new wxBitmapDataObject(image));
  bool ok = wxTheClipboard->SetData(composite);
  wxTheClipboard->Flush();
  wxTheClipboard->Close();
  return ok;
}

bool ImageValueEditor::doPaste() {
  if (!wxTheClipboard->Open()) return false;
  // A copied file, for example from a file manager
  wxFileDataObject file_data;
  if (wxTheClipboard->IsSupported(wxDF_FILENAME) && wxTheClipboard->GetData(file_data) &&
      file_data.GetFilenames().size() == 1 && wxImage::CanRead(file_data.GetFilenames()[0])) {
    wxTheClipboard->Close();
    loadImage(file_data.GetFilenames()[0]);
    return true;
  }
  // Prefer wxImageDataObject because wxBitmapDataObjectdoes not support transparency
  Image image;
  wxImageDataObject image_data;
  if (wxTheClipboard->IsSupported(image_data.GetFormat()) && wxTheClipboard->GetData(image_data)) {
    image = image_data.GetImage();
  } else {
    wxBitmapDataObject bitmap_data;
    if (wxTheClipboard->GetData(bitmap_data)) {
      image = bitmap_data.GetBitmap().ConvertToImage();
    }
  }
  wxTheClipboard->Flush();
  wxTheClipboard->Close();
  if (!image.Ok()) return false;
  // slice
  sliceImage(image, _("clipboard"), cardName());
  return true;
}

bool ImageValueEditor::doDelete() {
  addAction(value_action(valueP(), LocalFileName()));
  return true;
}


bool ImageValueEditor::onChar(wxKeyEvent& ev) {
  if (ev.AltDown() || ev.ShiftDown() || ev.ControlDown()) return false;
  switch (ev.GetKeyCode()) {
    case WXK_DELETE:
      doDelete();
      return true;
    default:
      return false;
  }
}

// ----------------------------------------------------------------------------- : Resetting

void ImageValueEditor::doDefaultReset() {
  if (!valueP()) return;
  unique_ptr<ResetValueAction<ImageValue, false>> action = make_unique<ResetValueAction<ImageValue, false>>(valueP());
  addAction(std::move(action));
}

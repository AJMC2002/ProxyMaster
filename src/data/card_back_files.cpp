//+----------------------------------------------------------------------------+
//| Description:  Magic Set Editor - Program to make card games                |
//| Copyright:    (C) Twan van Laarhoven and the other MSE developers          |
//| License:      GNU General Public License 2 or later (see file COPYING)     |
//+----------------------------------------------------------------------------+

// ----------------------------------------------------------------------------- : Includes

#include <util/prec.hpp>
#include <data/card_back_files.hpp>
#include <data/settings.hpp>
#include <gfx/gfx.hpp>
#include <gfx/image_slice.hpp>
#include <gfx/letters.hpp>
#include <util/download.hpp>
#include <util/error.hpp>
#include <util/file_utils.hpp>
#include <wx/dir.h>
#include <wx/fileconf.h>
#include <wx/filename.h>

// ----------------------------------------------------------------------------- : Storage

String user_settings_dir();

static String card_backs_directory() {
  return user_settings_dir() + _("card-backs/");
}

static String back_directory(const CardBack& back) {
  return card_backs_directory() + String::FromUTF8(back.id) + _("/");
}

static const Char* const SETTINGS_FILE = _("back.conf");

/// Reads or writes the settings of a back
struct BackSettings {
  wxFileConfig config;
  const bool saving;

  BackSettings(const String& filename, bool saving)
    : config(String(), String(), filename, String(), wxCONFIG_USE_LOCAL_FILE), saving(saving) {
    config.SetExpandEnvVars(false);
  }

  void handle(const String& key, std::string& value) {
    if (saving) config.Write(key, String::FromUTF8(value));
    else value = config.Read(key, String::FromUTF8(value)).utf8_string();
  }
  void handle(const String& key, int& value) {
    if (saving) config.Write(key, value);
    else value = (int)config.ReadLong(key, value);
  }
  void handle(const String& key, bool& value) {
    if (saving) config.Write(key, value);
    else value = config.ReadBool(key, value);
  }
  void handle(const String& key, PixelColor& value) {
    if (saving) {
      config.Write(key, String::Format(_("#%02x%02x%02x%02x"), value.r, value.g, value.b, value.a));
    } else {
      const String text = config.Read(key);
      unsigned long number = 0;
      if (text.size() != 9 || text[0] != _('#') || !text.Mid(1).ToULong(&number, 16)) return;
      value = {(Byte)(number >> 24), (Byte)(number >> 16), (Byte)(number >> 8), (Byte)number};
    }
  }

  void handle(CardBack& back) {
    handle(_("name"), back.name);
    handle(_("classic"), back.classic);
    handle(_("large_first_letter"), back.large_first_letter);
    handle(_("picture/file"), back.picture);
    handle(_("picture/left"), back.crop.selection.x);
    handle(_("picture/top"), back.crop.selection.y);
    handle(_("picture/width"), back.crop.selection.width);
    handle(_("picture/height"), back.crop.selection.height);
    handle(_("picture/sharpen"), back.crop.sharpen_amount);
    handle(_("picture/keep_proportions"), back.crop.aspect_fixed);
    handle(_("picture/empty_space"), back.crop.allow_outside);
    handle(_("picture/background"), back.crop.background);
    int blend = back.blend;
    handle(_("picture/opacity"), back.opacity);
    handle(_("picture/blend"), blend);
    handle(_("picture/gems_on_top"), back.gems_on_top);
    back.opacity = min(100, max(0, back.opacity));
    back.blend = (PictureBlend)min((int)BLEND_COUNT - 1, max(0, blend));
    const Char* const names[] = {_("title"), _("subtitle"), _("footer")};
    for (int i = 0; i < BACK_LINE_COUNT; ++i) {
      const String group = String(names[i]) + _("/");
      CardBackLine& line = back.lines[i];
      handle(group + _("text"), line.text);
      handle(group + _("font"), line.font);
      handle(group + _("color"), line.color);
      handle(group + _("size"), line.size);
      handle(group + _("move_x"), line.move_x);
      handle(group + _("move_y"), line.move_y);
    }
  }
};

vector<CardBack> CardBackFiles::load() {
  vector<CardBack> backs;
  wxDir dir;
  if (!wxDirExists(card_backs_directory()) || !dir.Open(card_backs_directory())) return backs;
  String name;
  for (bool ok = dir.GetFirst(&name, String(), wxDIR_DIRS); ok; ok = dir.GetNext(&name)) {
    const String filename = card_backs_directory() + name + _("/") + SETTINGS_FILE;
    if (!wxFileExists(filename)) continue;
    BackSettings settings(filename, false);
    CardBack back = settings.config.ReadBool(_("classic"), true) ? classic_card_back() : picture_card_back();
    settings.handle(back);
    back.id = name.utf8_string();
    // the file could have been changed by hand
    for (auto& line : back.lines) line.size = min(1000, max(1, line.size));
    // the first version had another default color for the title, lighter than the original letters
    if (back.lines[BACK_TITLE].color == PixelColor{84, 158, 184}) back.lines[BACK_TITLE].color = classic_card_back().lines[BACK_TITLE].color;
    back.picture = wxFileName(String::FromUTF8(back.picture)).GetFullName().utf8_string();
    backs.push_back(back);
  }
  return backs;
}

void CardBackFiles::save(CardBack& back) {
  if (back.id.empty()) {
    String base = clean_filename(String::FromUTF8(back.name));
    if (base.empty()) base = _("back");
    String id = base;
    for (int i = 2; id == CLASSIC_BACK_ID || wxFileName::Exists(card_backs_directory() + id); ++i) id = base + _("-") << i;
    back.id = id.utf8_string();
  }
  const String filename = back_directory(back) + SETTINGS_FILE;
  bool ok = create_parent_dirs(filename);
  if (ok) {
    BackSettings settings(filename, true);
    settings.handle(back);
    ok = settings.config.Flush();
  }
  if (!ok) throw Error(_ERROR_1_("can't save card back", filename));
}

void CardBackFiles::setPicture(CardBack& back, const std::string& filename) {
  if (back.id.empty()) save(back); // to get a directory
  const String source = String::FromUTF8(filename), old = pictureFile(back);
  const String extension = wxFileName(source).GetExt().Lower();
  String target;
  for (int i = 1; target.empty() || wxFileExists(back_directory(back) + target); ++i) target = String(_("picture")) << i << _(".") << extension;
  if (!copy_file(source, back_directory(back) + target)) throw Error(_ERROR_1_("can't save card back", back_directory(back) + target));
  back.picture = target.utf8_string();
  save(back);
  if (!old.empty() && wxFileExists(old)) remove_file(old);
}

void CardBackFiles::removePicture(CardBack& back) {
  const String old = pictureFile(back);
  back.picture.clear();
  save(back);
  if (!old.empty() && wxFileExists(old)) remove_file(old);
}

void CardBackFiles::remove(const CardBack& back) {
  if (back.id.empty() || back.id == CLASSIC_BACK_ID) return;
  // only remove our own files
  const String picture = pictureFile(back);
  if (!picture.empty() && wxFileExists(picture)) remove_file(picture);
  remove_file(back_directory(back) + SETTINGS_FILE);
  wxLogNull no_log; // it is fine if there is something else in there
  wxRmdir(back_directory(back));
}

String CardBackFiles::pictureFile(const CardBack& back) {
  return back.id.empty() || back.picture.empty() ? String() : back_directory(back) + String::FromUTF8(back.picture);
}

// ----------------------------------------------------------------------------- : Pictures

static String classic_back_file() {
  return card_backs_directory() + _("classic.png");
}

bool classic_card_back_available() {
  return wxFileExists(classic_back_file());
}

bool download_classic_card_back(const DownloadProgressCallback& progress) {
  const String target = classic_back_file(), temporary = target + _(".part");
  if (!create_parent_dirs(target)) throw Error(_ERROR_1_("can't save card back", target));
  if (!download_files({{_("https://backs.scryfall.io/png/0/a/0aeebaf5-8c7d-4636-9e82-8c27447861f7.png"), temporary}}, progress)) return false;
  wxLogNull no_log;
  Image image;
  if (!image.LoadFile(temporary) || image.GetWidth() < 300) {
    remove_file(temporary);
    throw Error(_ERROR_("can't load image"));
  }
  if (!rename_file_or_dir(temporary, target)) throw Error(_ERROR_1_("can't save card back", target));
  return true;
}

/// Convert an image, what is transparent gets the given color
static Raster image_to_raster(const Image& image, const PixelColor& background) {
  Raster raster(image.GetWidth(), image.GetHeight());
  const Byte* rgb = image.GetData();
  const Byte* alpha = image.HasAlpha() ? image.GetAlpha() : nullptr;
  const size_t count = (size_t)raster.width * raster.height;
  for (size_t i = 0; i < count; ++i) {
    Byte* out = &raster.rgb[3 * i];
    out[0] = background.r;
    out[1] = background.g;
    out[2] = background.b;
    blend_pixel(out, {rgb[3 * i], rgb[3 * i + 1], rgb[3 * i + 2]}, alpha ? alpha[i] / 255.0f : 1.0f);
  }
  return raster;
}

Image raster_to_image(const Raster& raster) {
  if (raster.empty()) return Image();
  Image image(raster.width, raster.height, false);
  std::copy(raster.rgb.begin(), raster.rgb.end(), image.GetData());
  return image;
}

Raster CardBackImages::classic(const PixelSize& size) {
  if (last_classic.width == size.width && last_classic.height == size.height) return last_classic;
  if (!classic_image.IsOk()) {
    if (!classic_card_back_available()) return {};
    wxLogNull no_log;
    if (!classic_image.LoadFile(classic_back_file())) return {};
    // the corners are transparent, give them the color of the border
    const int x = classic_image.GetWidth() / 2;
    classic_image = raster_to_image(image_to_raster(classic_image, {classic_image.GetRed(x, 4), classic_image.GetGreen(x, 4), classic_image.GetBlue(x, 4)}));
  }
  return last_classic = image_to_raster(resample(classic_image, size.width, size.height), {});
}

static bool same_crop(const PictureCrop& a, const PictureCrop& b) {
  return a.selection.x == b.selection.x && a.selection.y == b.selection.y && a.selection.width == b.selection.width && a.selection.height == b.selection.height
      && a.aspect_fixed == b.aspect_fixed && a.allow_outside == b.allow_outside && a.sharpen_amount == b.sharpen_amount && a.background == b.background;
}

Raster CardBackImages::picture(const CardBack& back, const PixelSize& size, Mask& opacity) {
  const String filename = CardBackFiles::pictureFile(back);
  if (filename != picture_file || !picture_image.IsOk()) {
    last_picture = Raster();
    picture_file = filename;
    picture_image = Image();
    wxLogNull no_log;
    if (!wxFileExists(filename) || !picture_image.LoadFile(filename)) return {};
    if (picture_image.HasMask() && !picture_image.HasAlpha()) picture_image.InitAlpha(); // transparent color in a gif
  }
  if (last_picture.width == size.width && last_picture.height == size.height && same_crop(back.crop, last_crop) && back.classic == last_classic_back) {
    opacity = last_opacity;
    return last_picture;
  }
  ImageSlice slice(picture_image, wxSize(size.width, size.height));
  if (back.crop.selection.width > 0 && back.crop.selection.height > 0) slice.setCrop(back.crop);
  else slice.fit(FIT_FILL);
  last_crop = back.crop;
  last_classic_back = back.classic;
  last_opacity = Mask();
  const Image image = slice.getSlice();
  if (back.classic && image.HasAlpha()) {
    // the leather is visible behind it
    last_opacity = Mask(image.GetWidth(), image.GetHeight());
    std::copy_n(image.GetAlpha(), last_opacity.alpha.size(), last_opacity.alpha.begin());
    last_picture = Raster(image.GetWidth(), image.GetHeight());
    std::copy_n(image.GetData(), last_picture.rgb.size(), last_picture.rgb.begin());
  } else {
    last_picture = image_to_raster(image, {255, 255, 255});
  }
  opacity = last_opacity;
  return last_picture;
}

// ----------------------------------------------------------------------------- : Using card backs

Image render_card_back(const String& id) {
  CardBackFiles store;
  return render_card_back(find_card_back(store, id.utf8_string()));
}

Image render_card_back(const CardBack& back) {
  CardBackImages pictures;
  FontLetterPainter letters;
  return raster_to_image(CardBackRenderer(pictures, letters).render(back, {2 * CARD_BACK_WIDTH, 2 * CARD_BACK_HEIGHT})); // 600 dpi, for sharp text
}

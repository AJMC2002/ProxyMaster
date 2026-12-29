//+----------------------------------------------------------------------------+
//| Description:  Magic Set Editor - Program to make card games                |
//| Copyright:    (C) Twan van Laarhoven and the other MSE developers          |
//| License:      GNU General Public License 2 or later (see file COPYING)     |
//+----------------------------------------------------------------------------+

#pragma once

// ----------------------------------------------------------------------------- : Includes

#include <util/prec.hpp>
#include <core/card_back.hpp>
#include <data/installer.hpp> // for DownloadProgressCallback

// ----------------------------------------------------------------------------- : Storage

/// Stores card backs in a directory with the settings of the user, each has a subdirectory with its settings and picture
class CardBackFiles : public CardBackStore {
public:
  vector<CardBack> load() override;
  void save(CardBack& back) override;
  void setPicture(CardBack& back, const std::string& filename) override;
  void removePicture(CardBack& back) override;
  void remove(const CardBack& back) override;

  /// The file with the original picture of a back
  static String pictureFile(const CardBack& back);
};

// ----------------------------------------------------------------------------- : Pictures

/// The classic back is not a part of the program, it is downloaded when it is needed
bool classic_card_back_available();
/// Throws an Error on failure, returns false if the user cancelled
bool download_classic_card_back(const DownloadProgressCallback& progress);

/// Reads the pictures of card backs
class CardBackImages : public CardBackPictures {
public:
  Raster classic(const PixelSize& size) override;
  Raster picture(const CardBack& back, const PixelSize& size, Mask& opacity) override;

private:
  // The last pictures that were used, so changing the text doesn't read them again
  Image  classic_image;
  Raster last_classic;
  Image  picture_image;
  String picture_file;
  Raster last_picture;
  Mask last_opacity;
  PictureCrop last_crop;
  bool last_classic_back = false;
};

// ----------------------------------------------------------------------------- : Using card backs

/// The size of a Magic card with 300 dpi
const int CARD_BACK_WIDTH = 745, CARD_BACK_HEIGHT = 1040;

Image raster_to_image(const Raster& raster);

/// Draw a back with the given id at a size for printing. The result is not Ok if the picture for it is not available
Image render_card_back(const String& id);
Image render_card_back(const CardBack& back);

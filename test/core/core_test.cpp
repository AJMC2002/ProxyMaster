//+----------------------------------------------------------------------------+
//| Description:  Magic Set Editor - Program to make card games                |
//| Copyright:    (C) Twan van Laarhoven and the other MSE developers          |
//| License:      GNU General Public License 2 or later (see file COPYING)     |
//+----------------------------------------------------------------------------+

// Fitting pictures and drawing card backs. This uses only the files in src/core, with simple replacements for the rest of the program

#include <core/card_back.hpp>
#include <core/picture_fit.hpp>
#include <core/raster.hpp>
#include <algorithm>
#include <cmath>
#include <iostream>
#include <map>
#include <stdexcept>

static int failures = 0;

static void check(bool ok, const char* what) {
  if (ok) return;
  ++failures;
  std::cerr << "FAILED: " << what << '\n';
}

// ----------------------------------------------------------------------------- : Fitting

static bool is_selection(const PictureFit& fit, int x, int y, int width, int height) {
  const PixelRect& s = fit.selection;
  if (s.x == x && s.y == y && s.width == width && s.height == height) return true;
  std::cerr << "  found: " << s.x << ',' << s.y << ' ' << s.width << 'x' << s.height << '\n';
  return false;
}

static void test_fit() {
  PictureFit fit;
  fit.source = {400, 100};
  fit.target = {50, 100};
  fit.apply(FIT_FILL);
  check(is_selection(fit, 175, 0, 50, 100), "fill uses the middle of the picture");
  fit.apply(FIT_WHOLE);
  check(is_selection(fit, 0, -350, 400, 800) && fit.allow_outside, "whole picture has empty space around it");
  fit.apply(FIT_STRETCH);
  check(is_selection(fit, 0, 0, 400, 100) && !fit.aspect_fixed, "stretch uses everything and changes the proportions");
  fit.apply(FIT_ORIGINAL);
  check(is_selection(fit, 175, 0, 50, 100), "original size doesn't scale");
  // the user drags the selection
  fit.apply(FIT_FILL);
  fit.selection.x = 1000;
  fit.constrain();
  check(is_selection(fit, 350, 0, 50, 100), "selection stays inside the picture");
  fit.allow_outside = true;
  fit.selection = {-1000, 0, 50, 100};
  fit.constrain();
  check(is_selection(fit, -49, 0, 50, 100), "a part of the picture stays visible");
  fit.allow_outside = false;
  fit.selection = {0, 0, 20, 100};
  fit.constrain(PREFER_WIDTH);
  check(is_selection(fit, 0, 0, 20, 40), "height follows the width");
  fit.source = {100, 100};
  fit.target = {200, 100};
  fit.selection = {0, 0, 100, 100};
  fit.constrain(PREFER_HEIGHT);
  check(is_selection(fit, 0, 0, 100, 50), "both sides stay inside the picture");
  fit.target = {50, 100};
  fit.source = {1, 1000};
  fit.apply(FIT_FILL);
  check(fit.selection.width == 1 && fit.selection.height == 2, "very narrow pictures have a selection");
}

static void test_distance() {
  Mask mask(9, 7);
  mask.at(4, 3) = 255;
  const std::vector<float> distance = distance_to_shape(mask);
  bool ok = true;
  for (int y = 0; y < 7; ++y) {
    for (int x = 0; x < 9; ++x) ok = ok && std::abs(distance[y * 9 + x] - std::hypot(x - 4, y - 3)) < 1e-3;
  }
  check(ok, "distance to one pixel");
  check(distance_to_shape(Mask(3, 3))[4] > 1000, "without a shape everything is far away");
}

// ----------------------------------------------------------------------------- : Card backs

/// Draws a block for each letter
class BlockLetters : public LetterPainter {
public:
  std::string painted;
  LetterShape paint(const std::string& text, const std::string&, int capital_height) override {
    painted += text + "|";
    LetterShape shape;
    shape.mask = Mask((int)text.size() * capital_height / 2, capital_height);
    for (auto& a : shape.mask.alpha) a = 255;
    shape.baseline = capital_height;
    return shape;
  }
};

/// The top half is dark, the bottom half and the box of the footer are light
class SimplePictures : public CardBackPictures {
public:
  bool available = true;
  Raster classic(const PixelSize& size) override {
    if (!available) return {};
    Raster image(size.width, size.height);
    for (int y = 0; y < size.height; ++y) {
      for (int x = 0; x < size.width; ++x) {
        for (int i = 0; i < 3; ++i) image.at(x, y)[i] = y * 2 < size.height ? 10 : 200;
      }
    }
    return image;
  }
  Raster picture(const CardBack&, const PixelSize& size, Mask&) override { return available ? Raster(size.width, size.height) : Raster(); }
};

class MemoryStore : public CardBackStore {
public:
  bool broken = false;
  std::map<std::string, CardBack> backs;
  std::vector<CardBack> load() override {
    std::vector<CardBack> out;
    for (auto const& back : backs) out.push_back(back.second);
    return out;
  }
  void save(CardBack& back) override {
    if (broken) throw std::runtime_error("broken");
    if (back.id.empty()) back.id = "back" + std::to_string(backs.size());
    backs[back.id] = back;
  }
  void setPicture(CardBack& back, const std::string& filename) override {
    back.picture = filename;
    save(back);
  }
  void removePicture(CardBack& back) override {
    back.picture.clear();
    save(back);
  }
  void remove(const CardBack& back) override { backs.erase(back.id); }
};

static int changed_pixels(const Raster& a, const Raster& b, int top, int bottom) {
  int count = 0;
  for (int y = top; y < bottom; ++y) {
    for (int x = 0; x < a.width; ++x) count += a.at(x, y)[0] != b.at(x, y)[0] || a.at(x, y)[2] != b.at(x, y)[2];
  }
  return count;
}

static void test_render() {
  const PixelSize size = {672, 936};
  SimplePictures pictures;
  BlockLetters letters;
  CardBackRenderer renderer(pictures, letters);
  const Raster original = pictures.classic(size);
  CardBack back = classic_card_back();
  check(renderer.render(back, size).rgb == original.rgb && letters.painted.empty(), "the classic back is not changed");
  // only the title
  back.lines[BACK_TITLE].text = "Proxy";
  Raster image = renderer.render(back, size);
  check(letters.painted == "P|roxy|", "the first letter of the title is larger");
  CardBackPlaces places;
  renderer.render(back, size, &places);
  check(places[BACK_TITLE].width > 200 && places[BACK_SUBTITLE].width == 0 && places[BACK_FOOTER].width == 0, "only changed text can be moved");
  check(changed_pixels(original, image, 170, 340) > 10000 && changed_pixels(original, image, 340, 936) == 0 && changed_pixels(original, image, 0, 170) == 0, "only the title changes");
  // remove the title and subtitle
  letters.painted.clear();
  back.lines[BACK_TITLE].text = back.lines[BACK_SUBTITLE].text = "";
  image = renderer.render(back, size);
  check(letters.painted.empty() && image.at(400, 200)[0] == 200 && image.at(450, 300)[0] == 200, "removed text is covered by the bottom half");
  // accents are not cut in two
  back.lines[BACK_TITLE].text = "\xC3\x89lan";
  renderer.render(back, size);
  check(letters.painted == "\xC3\x89|lan|", "large first letter with an accent");
  letters.painted.clear();
  const std::string long_title = back.lines[BACK_TITLE].text;
  back.lines[BACK_TITLE].text = "\xC3\x89";
  const Raster large = renderer.render(back, size);
  back.large_first_letter = false;
  check(large.rgb != renderer.render(back, size).rgb, "a title of one letter can be large");
  back.lines[BACK_TITLE].text = long_title;
  letters.painted.clear();
  renderer.render(back, size);
  check(letters.painted == "\xC3\x89lan|", "no large first letter");
  // long text and text far outside the card
  back.lines[BACK_FOOTER].text = std::string(200, 'x');
  back.lines[BACK_FOOTER].move_x = -5000;
  back.lines[BACK_TITLE].size = 1000;
  check(!renderer.render(back, size).empty() && !renderer.render(back, {40, 56}).empty(), "text that doesn't fit");
  // pictures of the user
  letters.painted.clear();
  back = picture_card_back();
  check(changed_pixels(renderer.render(back, size), Raster(672, 936), 0, 936) == 0 && letters.painted.empty(), "a picture starts without text");
  back.lines[BACK_FOOTER].text = "Me";
  check(changed_pixels(renderer.render(back, size), Raster(672, 936), 700, 900) > 0, "text on a picture");
  pictures.available = false;
  check(renderer.render(back, size).empty() && renderer.render(classic_card_back(), size).empty(), "missing pictures");
}

static void test_library() {
  MemoryStore store;
  for (const char* name : {"B", "A"}) {
    CardBack back = picture_card_back();
    back.name = name;
    store.save(back);
  }
  const std::vector<CardBack> backs = all_card_backs(store);
  check(backs.size() == 3 && backs[0].id == CLASSIC_BACK_ID && backs[1].name == "A" && backs[2].name == "B", "the classic back is first");
  check(find_card_back(store, "back1").name == "A" && find_card_back(store, "gone").id == CLASSIC_BACK_ID, "finding backs");
  check(unused_card_back_name(backs, "A") == "A 2" && unused_card_back_name(backs, "C") == "C", "unused names");
}

/// Leather with a gem, and a white picture for the oval
class OvalPictures : public CardBackPictures {
public:
  int opacity = 255;
  PixelSize asked;
  Raster classic(const PixelSize& size) override {
    Raster image(size.width, size.height);
    for (int y = 0; y < size.height; ++y) {
      for (int x = 0; x < size.width; ++x) {
        const bool gem = std::abs(x - 336) < 15 && std::abs(y - 500) < 15;
        const unsigned char leather[] = {140, 88, 38}, blue[] = {60, 90, 200};
        for (int i = 0; i < 3; ++i) image.at(x, y)[i] = gem ? blue[i] : leather[i];
      }
    }
    return image;
  }
  Raster picture(const CardBack&, const PixelSize& size, Mask& mask) override {
    asked = size;
    mask = Mask(size.width, size.height);
    std::fill(mask.alpha.begin(), mask.alpha.end(), (unsigned char)opacity);
    Raster image(size.width, size.height);
    std::fill(image.rgb.begin(), image.rgb.end(), (unsigned char)255);
    return image;
  }
};

static void test_oval() {
  const PixelSize size = {672, 936};
  OvalPictures pictures;
  BlockLetters letters;
  CardBackRenderer renderer(pictures, letters);
  const Raster original = pictures.classic(size);
  CardBack back = classic_card_back();
  back.picture = "picture.png";
  Raster image = renderer.render(back, size);
  check(pictures.asked.width == 516 && pictures.asked.height == 768, "the picture has the size of the oval");
  check(image.at(200, 600)[0] == 255 && image.at(200, 600)[2] == 255, "the picture covers the leather");
  check(image.at(336, 500)[2] == 200 && image.at(336, 500)[0] == 60, "gems are on top");
  check(image.at(20, 20)[0] == 140 && image.at(90, 150)[0] == 140 && image.at(336, 80)[0] == 140, "nothing changes outside the oval");
  back.gems_on_top = false;
  check(renderer.render(back, size).at(336, 500)[0] == 255, "gems can be covered");
  back.opacity = 50;
  image = renderer.render(back, size);
  check(std::abs(image.at(200, 600)[0] - 198) <= 1 && std::abs(image.at(200, 600)[2] - 147) <= 1, "half of the opacity");
  back.opacity = 0;
  check(renderer.render(back, size).rgb == original.rgb, "an invisible picture");
  back.opacity = 100;
  back.blend = BLEND_MULTIPLY;
  check(renderer.render(back, size).rgb == original.rgb, "multiplying with white");
  back.blend = BLEND_NORMAL;
  pictures.opacity = 0;
  check(renderer.render(back, size).rgb == original.rgb, "transparent parts of a picture");
}

static void test_editing() {
  MemoryStore store;
  CardBackLibrary library(store);
  check(library.all().size() == 1 && !library.canChange(), "only the classic back");
  library.add(classic_card_back(), "Back");
  library.add(picture_card_back(), "Back", "picture.png");
  check(library.current().name == "Back 2" && library.current().picture == "picture.png" && library.canChange() && store.backs.size() == 2, "adding backs");
  const std::string id = library.current().id;
  library.current().lines[BACK_TITLE].text = "Me";
  library.change();
  store.broken = true;
  bool failed = false;
  try {
    library.select(0);
  } catch (const std::runtime_error&) {
    failed = true;
  }
  check(failed && library.current().id == id && library.current().lines[BACK_TITLE].text == "Me", "changes are kept if they can't be saved");
  store.broken = false;
  library.select(0);
  check(!library.canChange() && store.backs[id].lines[BACK_TITLE].text == "Me", "changes are saved later");
  library.load(id);
  library.removePicture();
  check(library.current().picture.empty() && store.backs[id].picture.empty(), "removing a picture");
  library.remove();
  check(library.current().name == "Back" && store.backs.size() == 1, "the back before it is selected after removing one");
  library.remove();
  library.remove();
  check(library.all().size() == 1 && store.backs.empty(), "the classic back can't be removed");
}

/// Where the mouse finds text
static void test_places() {
  const PixelSize size = {745, 1040};
  CardBack back = classic_card_back();
  CardBackPlaces places = card_back_text_places(back, size, {});
  for (const PixelRect& r : places) check(r.width > 0 && r.height > 0 && r.x > 0 && r.x + r.width < size.width, "original text has a place");
  check(places[BACK_FOOTER].y > places[BACK_SUBTITLE].y + places[BACK_SUBTITLE].height, "the footer is at the bottom");
  back.lines[BACK_TITLE].text.clear();
  check(card_back_text_places(back, size, {})[BACK_TITLE].width > 0, "an empty line has a place");
  CardBackPlaces drawn = {};
  drawn[BACK_TITLE] = {10, 20, 30, 40};
  check(card_back_text_places(back, size, drawn)[BACK_TITLE].width == 30, "drawn text keeps its place");
  const PixelRect oval = card_back_picture_place(back, size), whole = card_back_picture_place(picture_card_back(), size);
  check(oval.x > 0 && oval.y > 0 && oval.x + oval.width < size.width && oval.y + oval.height < size.height, "the oval is inside the card");
  check(whole.x == 0 && whole.width == size.width && whole.height == size.height, "a picture covers the whole back");
}

/// The large first letter of a short title would be on top of the subtitle that is in the classic picture
static void test_short_title() {
  SimplePictures pictures;
  BlockLetters letters;
  CardBackRenderer renderer(pictures, letters);
  CardBack back = classic_card_back();
  back.lines[BACK_TITLE].text = "Aa";
  renderer.render(back, {672, 936});
  check(letters.painted.find("The Gathering|") != std::string::npos, "the subtitle moves for a short title");
  letters.painted.clear();
  back.lines[BACK_TITLE].text = "Kitchens";
  renderer.render(back, {672, 936});
  check(letters.painted.find("The Gathering|") == std::string::npos, "the original subtitle stays for a long title");
}

/// Where the cursor is drawn in text
static void test_letter_edges() {
  SimplePictures pictures;
  BlockLetters letters;
  CardBackRenderer renderer(pictures, letters);
  CardBack back = classic_card_back();
  back.lines[BACK_FOOTER].text = "abcd";
  const std::vector<double> edges = renderer.letterEdges(back, BACK_FOOTER);
  check(edges.size() == 5 && edges[0] == 0 && std::abs(edges[2] - 0.5) < 0.01 && std::abs(edges[4] - 1) < 0.01, "edges of letters");
  back.lines[BACK_FOOTER].text = "\xC3\xA9t\xC3\xA9";
  check(renderer.letterEdges(back, BACK_FOOTER).size() == 4, "a letter can be more than one byte");
  back.lines[BACK_FOOTER].text.clear();
  check(renderer.letterEdges(back, BACK_FOOTER).size() == 1, "an empty line has one position");
  const std::vector<double> title = renderer.letterEdges(back, BACK_TITLE);
  back.lines[BACK_TITLE].text = "A";
  const std::vector<double> short_title = renderer.letterEdges(back, BACK_TITLE);
  check(short_title.size() == 2 && short_title[1] == 1, "the cursor is right after a single letter");
  // an empty subtitle is where its text would be drawn
  CardBackPlaces empty = {}, drawn = {};
  const PixelSize size = {672, 936};
  back.lines[BACK_SUBTITLE].text.clear();
  renderer.render(back, size, &empty);
  back.lines[BACK_SUBTITLE].text = "ab";
  renderer.render(back, size, &drawn);
  back.lines[BACK_SUBTITLE].text.clear();
  const PixelRect place = card_back_text_places(back, size, empty)[BACK_SUBTITLE], text = drawn[BACK_SUBTITLE];
  check(empty[BACK_SUBTITLE].width == 0 && std::abs(2 * place.x + place.width - 2 * text.x - text.width) <= 4, "the place of an empty subtitle");
  check(title.size() == 6 && title[1] - title[0] > title[2] - title[1], "the first letter of the title is larger");
}

int main() {
  test_fit();
  test_distance();
  test_render();
  test_library();
  test_oval();
  test_editing();
  test_places();
  test_letter_edges();
  test_short_title();
  if (!failures) std::cout << "Fitting pictures and drawing card backs works" << '\n';
  return failures ? 1 : 0;
}

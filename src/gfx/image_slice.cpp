//+----------------------------------------------------------------------------+
//| Description:  Magic Set Editor - Program to make card games                |
//| Copyright:    (C) Twan van Laarhoven and the other MSE developers          |
//| License:      GNU General Public License 2 or later (see file COPYING)     |
//+----------------------------------------------------------------------------+

// ----------------------------------------------------------------------------- : Includes

#include <util/prec.hpp>
#include <gfx/image_slice.hpp>
#include <gfx/gfx.hpp>

// ----------------------------------------------------------------------------- : ImageSlice

ImageSlice::ImageSlice(const Image& source, const wxSize& target_size)
  : source(source), target_size(target_size)
  , adaptive_target_size(target_size.GetWidth() < 1 || target_size.GetHeight() < 1)
  , selection(0, 0, source.GetWidth(), source.GetHeight())
  , allow_outside(false), aspect_fixed(true)
  , sharpen(false), sharpen_amount(0)
{
  if (adaptive_target_size) {
    this->target_size = wxSize(source.GetWidth(), source.GetHeight());
  }
  // keep the space around transparent pictures transparent
  if (!source.HasAlpha()) background = Color(0,0,0);
}

PictureFit ImageSlice::getFit() const {
  PictureFit fit;
  fit.source          = {source.GetWidth(), source.GetHeight()};
  fit.target          = {target_size.GetWidth(), target_size.GetHeight()};
  fit.adaptive_target = adaptive_target_size;
  fit.selection       = {selection.x, selection.y, selection.width, selection.height};
  fit.allow_outside   = allow_outside;
  fit.aspect_fixed    = aspect_fixed;
  return fit;
}

void ImageSlice::setFit(const PictureFit& fit) {
  target_size   = wxSize(fit.target.width, fit.target.height);
  selection     = wxRect(fit.selection.x, fit.selection.y, fit.selection.width, fit.selection.height);
  allow_outside = fit.allow_outside;
  aspect_fixed  = fit.aspect_fixed;
}

void ImageSlice::fit(ImageFit fit) {
  last_fit = fit;
  PictureFit picture_fit = getFit();
  picture_fit.apply(fit);
  setFit(picture_fit);
  last_fit_size = selection.GetSize();
  last_fit_aspect_fixed = aspect_fixed;
}

ImageFit ImageSlice::currentFit() const {
  return selection.GetSize() == last_fit_size && aspect_fixed == last_fit_aspect_fixed ? last_fit : FIT_CUSTOM;
}

void ImageSlice::constrain(PreferedProperty prefer) {
  sharpen_amount = min(100, max(0, sharpen_amount));
  PictureFit picture_fit = getFit();
  picture_fit.constrain(prefer);
  setFit(picture_fit);
}

PictureCrop ImageSlice::getCrop() const {
  PictureCrop crop;
  crop.selection      = getFit().selection;
  crop.sharpen_amount = sharpen ? sharpen_amount : 0;
  crop.aspect_fixed   = aspect_fixed;
  crop.allow_outside  = allow_outside;
  crop.background     = {background.r, background.g, background.b, background.a};
  return crop;
}

void ImageSlice::setCrop(const PictureCrop& crop) {
  aspect_fixed   = crop.aspect_fixed;
  sharpen        = crop.sharpen_amount > 0;
  sharpen_amount = crop.sharpen_amount;
  selection      = wxRect(crop.selection.x, crop.selection.y, crop.selection.width, crop.selection.height);
  allow_outside  = crop.allow_outside;
  background     = Color(crop.background.r, crop.background.g, crop.background.b, crop.background.a);
  constrain();
  // was it one of the predefined ways?
  const ImageSlice previous = *this;
  for (ImageFit way : {FIT_FILL, FIT_WHOLE, FIT_STRETCH, FIT_ORIGINAL}) {
    fit(way);
    if (selection.GetSize() == previous.selection.GetSize() && aspect_fixed == previous.aspect_fixed && allow_outside == previous.allow_outside) break;
  }
  selection     = previous.selection;
  aspect_fixed  = previous.aspect_fixed;
  allow_outside = previous.allow_outside;
  target_size   = previous.target_size;
}

void ImageSlice::centerSelection() {
  centerSelectionHorizontally();
  centerSelectionVertically();
}

void ImageSlice::centerSelectionHorizontally() {
  selection.x = (source.GetWidth() - selection.GetWidth()) / 2;
}

void ImageSlice::centerSelectionVertically() {
  selection.y = (source.GetHeight() - selection.GetHeight()) / 2;
}

Image ImageSlice::getSlice() const {
  const wxRect inside = selection.Intersect(wxRect(0, 0, source.GetWidth(), source.GetHeight()));
  if (inside == selection && selection.GetSize() == target_size) {
    // exactly the right size
    return source.GetSubImage(selection);
  }
  auto resample_part = [this](const wxRect& part, const wxSize& size) {
    Image out(size.GetWidth(), size.GetHeight(), false);
    if (sharpen && sharpen_amount > 0 && sharpen_amount <= 100) {
      sharp_resample_and_clip(source, out, part, sharpen_amount);
    } else {
      resample_and_clip(source, out, part);
    }
    return out;
  };
  if (inside == selection) return resample_part(selection, target_size);
  // The selection is larger than the source, first fill everything with the background
  const int tw = target_size.GetWidth(), th = target_size.GetHeight();
  Image target(tw, th, false);
  target.SetRGB(wxRect(0, 0, tw, th), background.r, background.g, background.b);
  if (source.HasAlpha() || background.a < 255) {
    target.InitAlpha();
    memset(target.GetAlpha(), background.a, (size_t)tw * th);
  }
  if (inside.IsEmpty()) return target;
  // then put the part that does exist on top of it
  const int left   = min(tw - 1, max(0, int(round((inside.x - selection.x) * zoomX()))));
  const int top    = min(th - 1, max(0, int(round((inside.y - selection.y) * zoomY()))));
  const int width  = min(tw - left, max(1, int(round(inside.width  * zoomX()))));
  const int height = min(th - top,  max(1, int(round(inside.height * zoomY()))));
  target.Paste(resample_part(inside, wxSize(width, height)), left, top, wxIMAGE_ALPHA_BLEND_COMPOSE);
  return target;
}

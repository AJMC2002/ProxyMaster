//+----------------------------------------------------------------------------+
//| Description:  Magic Set Editor - Program to make card games                |
//| Copyright:    (C) Twan van Laarhoven and the other MSE developers          |
//| License:      GNU General Public License 2 or later (see file COPYING)     |
//+----------------------------------------------------------------------------+

// ----------------------------------------------------------------------------- : Includes

#include <util/prec.hpp>
#include <gui/web_image.hpp>
#include <util/download.hpp>
#include <wx/webrequest.h>

// ----------------------------------------------------------------------------- : WebImageRequest

Image shrink_to_fit(const Image& image, const wxSize& max_size) {
  double scale = min((double)max_size.x / image.GetWidth(), (double)max_size.y / image.GetHeight());
  if (scale >= 1) return image;
  return resample(image, max(1, (int)(image.GetWidth() * scale)), max(1, (int)(image.GetHeight() * scale)));
}

WebImageRequest::WebImageRequest(void* owner, const String& url, const String& version, const wxSize& max_size, const std::function<void(const Image&)>& on_done)
  : ThumbnailRequest(owner, String::Format(_("package%dx%d_"), max_size.x, max_size.y) + url + _("_") + version, wxDateTime(1, wxDateTime::Jan, 2000))
  , url(url)
  , max_size(max_size)
  , on_done(on_done) {}

Image WebImageRequest::generate() {
  wxWebSessionSync session = new_web_session();
  wxWebRequestSync request = session.CreateRequest(url);
  if (!request.IsOk() || !request.Execute() || request.GetResponse().GetStatus() != 200) return Image();
  wxInputStream* stream = request.GetResponse().GetStream();
  if (!stream) return Image();
  wxLogNull no_log;
  Image image(*stream);
  return image.IsOk() ? shrink_to_fit(image, max_size) : Image();
}

void WebImageRequest::store(const Image& image) {
  if (image.Ok()) on_done(image);
}

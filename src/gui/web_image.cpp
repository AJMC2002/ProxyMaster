//+----------------------------------------------------------------------------+
//| Description:  Magic Set Editor - Program to make card games                |
//| Copyright:    (C) Twan van Laarhoven and the other MSE developers          |
//| License:      GNU General Public License 2 or later (see file COPYING)     |
//+----------------------------------------------------------------------------+

// ----------------------------------------------------------------------------- : Includes

#include <util/prec.hpp>
#include <gui/web_image.hpp>

// ----------------------------------------------------------------------------- : WebImageRequest

Image shrink_to_fit(const Image& image, const wxSize& max_size) {
  double scale = min((double)max_size.x / image.GetWidth(), (double)max_size.y / image.GetHeight());
  if (scale >= 1) return image;
  return resample(image, max(1, (int)(image.GetWidth() * scale)), max(1, (int)(image.GetHeight() * scale)));
}

/// GitHub redirects these to another server, going there directly saves a connection
static String direct_url(const String& url) {
  String path;
  if (!url.StartsWith(_("https://github.com/"), &path)) return url;
  // owner/repository/raw/branch/file
  size_t raw = path.find(_('/'), path.find(_('/')) + 1);
  if (raw == String::npos || path.compare(raw, 5, _("/raw/")) != 0) return url;
  return _("https://raw.githubusercontent.com/") + path.substr(0, raw) + path.substr(raw + 4);
}

WebImageRequest::WebImageRequest(void* owner, const wxWebSessionSync& session, const String& url, const String& version, const wxSize& max_size, const std::function<void(const Image&)>& on_done, bool newest_first)
  : ThumbnailRequest(owner, String::Format(_("package%dx%d_"), max_size.x, max_size.y) + url + _("_") + version, wxDateTime(1, wxDateTime::Jan, 2000))
  , session(session)
  , url(direct_url(url))
  , max_size(max_size)
  , on_done(on_done)
  , newest_first(newest_first) {}

Image WebImageRequest::generate() {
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

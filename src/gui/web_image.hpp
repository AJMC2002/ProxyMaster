//+----------------------------------------------------------------------------+
//| Description:  Magic Set Editor - Program to make card games                |
//| Copyright:    (C) Twan van Laarhoven and the other MSE developers          |
//| License:      GNU General Public License 2 or later (see file COPYING)     |
//+----------------------------------------------------------------------------+

#pragma once

// ----------------------------------------------------------------------------- : Includes

#include <util/prec.hpp>
#include <gfx/gfx.hpp>
#include <gui/thumbnail_thread.hpp>
#include <wx/webrequest.h>

// ----------------------------------------------------------------------------- : WebImageRequest

/// Make an image smaller if it doesn't fit in the given size
Image shrink_to_fit(const Image& image, const wxSize& max_size);

/// Download an image in another thread, and make it small enough to use as preview
class WebImageRequest : public ThumbnailRequest {
public:
  /// The version is used to download the image again when it changes. on_done gets an invalid image when there is a problem.
  /** The session keeps the connection open for the next image, so an owner should use the same one for all its images */
  WebImageRequest(void* owner, const wxWebSessionSync& session, const String& url, const String& version, const wxSize& max_size, const std::function<void(const Image&)>& on_done, bool newest_first = false);

  Image generate() override;
  void store(const Image& image) override;
  bool newestFirst() const override { return newest_first; }

private:
  wxWebSessionSync session;
  String url;
  wxSize max_size;
  std::function<void(const Image&)> on_done;
  bool newest_first;
};

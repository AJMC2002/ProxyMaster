//+----------------------------------------------------------------------------+
//| Description:  Magic Set Editor - Program to make card games                |
//| Copyright:    (C) Twan van Laarhoven and the other MSE developers          |
//| License:      GNU General Public License 2 or later (see file COPYING)     |
//+----------------------------------------------------------------------------+

#pragma once

// ----------------------------------------------------------------------------- : Includes

#include <util/prec.hpp>
#include <util/string.hpp>
#include <data/installer.hpp> // for DownloadProgressCallback
#include <wx/webrequest.h>

// ----------------------------------------------------------------------------- : Web sessions

/// A session for a request in a thread.
/** The default synchronous session has a single connection, the program crashes if two threads use it at the same time.
 *  The session must exist for as long as the request.
 */
wxWebSessionSync new_web_session();

// ----------------------------------------------------------------------------- : Downloading files

/// A file to download
struct Download {
  String    url;
  String    target;                 ///< Filename to write to
  long long size           = -1;    ///< Expected size, or -1 if it is not known
  String    post_json      = String(); ///< Send this to the server
  bool      may_be_missing = false; ///< If the server doesn't have it, don't write a file instead of failing
};

/// Download a number of files at the same time, and try again if there is a problem.
/** Throws an Error on failure, returns false if the user cancelled */
bool download_files(const vector<Download>& files, const DownloadProgressCallback& progress);

/// A directory for files that are not complete yet. On the same disk as the packages, so files can be moved.
/** There can be only one at a time, it is removed when this object is destroyed. */
class DownloadDirectory {
public:
  DownloadDirectory();
  ~DownloadDirectory();
  const String path;
private:
  void remove();
};

/// Encode a path for use in an url, slashes are kept
String percent_encode(const String& path);

/// Read a file into a string, throws an Error on failure
std::string read_whole_file(const String& filename);

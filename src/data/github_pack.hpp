//+----------------------------------------------------------------------------+
//| Description:  Magic Set Editor - Program to make card games                |
//| Copyright:    (C) Twan van Laarhoven and the other MSE developers          |
//| License:      GNU General Public License 2 or later (see file COPYING)     |
//+----------------------------------------------------------------------------+

#pragma once

// ----------------------------------------------------------------------------- : Includes

#include <util/prec.hpp>
#include <data/installer.hpp> // for DownloadProgressCallback

// ----------------------------------------------------------------------------- : GitHubPack

/// A collection of packages in a GitHub repository, that are stored as plain files instead of installers
/** The packages are the directories in "data/".
 *  Only the files that are needed are downloaded, the repositories can be very large.
 *  All functions throw an Error on failure, and return false if the user cancelled.
 */
class GitHubPack {
public:
  /// repository is of the form "owner/name"
  GitHubPack(const String& repository) : repository(repository) {}

  /// Download the list of files, this must be done first
  bool loadFileList(const DownloadProgressCallback& progress);

  /// Install packages for the current user, together with the packages they depend on.
  /** Packages that are already installed are not changed */
  bool installPackages(const vector<String>& names, const DownloadProgressCallback& progress);

  /// Download all fonts from a directory, ignoring subdirectories. Files that already exist are not changed
  bool downloadFonts(const String& directory, const String& target, const DownloadProgressCallback& progress);

  /// Download files into a directory. This does not need the list of files
  bool downloadFiles(const vector<String>& paths, const String& target, const DownloadProgressCallback& progress);

private:
  struct File {
    String    path; ///< Path in the repository
    long long size;
  };
  struct Download {
    String    url;
    String    target; ///< Filename to write to
    long long size;   ///< Expected size, or -1 if it is not known
  };

  String repository;
  String revision = _("HEAD"); ///< Version of the repository to download files from
  map<String, vector<File>> directories; ///< Files by directory, for packages this includes subdirectories

  String fileUrl(const String& path) const;
  /// Download a number of files at the same time
  static bool download(const vector<Download>& files, const DownloadProgressCallback& progress);
};

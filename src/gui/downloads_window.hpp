//+----------------------------------------------------------------------------+
//| Description:  Magic Set Editor - Program to make card games                |
//| Copyright:    (C) Twan van Laarhoven and the other MSE developers          |
//| License:      GNU General Public License 2 or later (see file COPYING)     |
//+----------------------------------------------------------------------------+

#pragma once

// ----------------------------------------------------------------------------- : Includes

#include <util/prec.hpp>
#include <gui/download_list.hpp>
#include <util/download.hpp>
#include <wx/webrequest.h>

class FilterCtrl;
class PackageInfoPanel;

// ----------------------------------------------------------------------------- : DownloadsWindow

/// A window to download, update and uninstall games and their card frames.
/** Parts that card frames share, such as symbols, are handled automatically. The user doesn't see them. */
class DownloadsWindow : public wxDialog {
public:
  /// Set choosing if the user is here to pick the first game
  DownloadsWindow(Window* parent, bool choosing = false);
  ~DownloadsWindow();

  /// Select the first thing for which there is an update
  void showUpdates();

private:
  DownloadList* list;
  PackageInfoPanel* info; ///< Description of the selected item
  FilterCtrl* filter;
  wxStaticText* status;        ///< Did we get the list of installers? Are there updates?
  wxButton* status_button; ///< Try to download the list again, or update everything
  wxButton *download_button, *update_button, *uninstall_button, *folder_button, *close_button;

  InstallablePackages packages;
  vector<DownloadGame> games;
  map<String, Image> previews; ///< By url or package name, can be invalid if it is not available (yet)
  set<String> loading_previews; ///< Urls of images that are being downloaded
  String preview_url;           ///< Of the selected item, empty if the image doesn't come from the internet
  wxWebSessionSync web_session = new_web_session(); ///< For downloading the previews

  bool choosing;
  bool waiting_for_list;
  bool waiting_for_sizes = false;
  bool show_updates_later = false; ///< Call showUpdates when we have the list
  bool busy = false; ///< Installing or showing another dialog
  wxTimer timer;

  DECLARE_EVENT_TABLE();

  void onSelect(wxCommandEvent&);
  void onFilter(wxCommandEvent&);
  void onStatusButton(wxCommandEvent&);
  void onDownload(wxCommandEvent&);
  void onUpdate(wxCommandEvent&);
  void onUninstall(wxCommandEvent&);
  void onOpenFolder(wxCommandEvent&);
  void onCancel(wxCommandEvent&);
  void onClose(wxCloseEvent&);
  void onCharHook(wxKeyEvent&);
  void onTimer(wxTimerEvent&);

  /// Find out what is installed and what can be downloaded
  void loadGames();
  void updateSelection();
  void updateStatus();

  /// The frames in the selected item. For a game those are only the ones that are downloaded together with it, or that are installed
  vector<const DownloadFrame*> selectedFrames() const;
  /// The packages to download for the selected item
  vector<String> toDownload() const;
  /// The packages of the selected item that can be updated
  vector<String> toUpdate() const;
  /// The packages of the selected item that are installed, and that can be downloaded again
  vector<String> toDownloadAgain() const;
  /// The packages to uninstall for the selected item, not including the parts they share
  set<String> toUninstall() const;

  /// Image for the selected item, invalid if there is none or if it still has to be downloaded
  Image getPreview();
  Image getPreview(const DownloadFrame& frame);
  Image getPreview(const String& url, const String& version);

  /// Ask if the user really wants to replace packages, changes to the files would be lost
  bool confirmDownloadAgain();
  /// Download packages and install them, and tell the user about any problems
  void install(const DownloadGame& game, const vector<String>& names, bool replace);
  bool tryInstall(const DownloadGame& game, const vector<String>& names, bool replace);
  void uninstall(const InstallablePackages& packages);
};

/// Let the user choose a game to download, for when there are none. Returns whether there are any games afterwards.
bool choose_first_game(Window* parent);

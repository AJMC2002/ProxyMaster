//+----------------------------------------------------------------------------+
//| Description:  Magic Set Editor - Program to make card games                |
//| Copyright:    (C) Twan van Laarhoven and the other MSE developers          |
//| License:      GNU General Public License 2 or later (see file COPYING)     |
//+----------------------------------------------------------------------------+

#pragma once

// ----------------------------------------------------------------------------- : Includes

#include <util/prec.hpp>
#include <data/installer.hpp>

class PackageUpdateList;
class PackageInfoPanel;

// ----------------------------------------------------------------------------- : Progress

/// A progress dialog with two progress bars, one for the overall progress, and one for the current package
class PackagesProgressDialog : public wxDialog {
public:
  PackagesProgressDialog(Window* parent, int to_download, int to_change);
  ~PackagesProgressDialog();
  
  /// Change the number of steps, not counting the final one
  void setSteps(int steps);
  /// Set the overall progress. returns false if the user has cancelled
  bool setOverall(int step, const String& text, const String& package_name = String());

  /// Set the progress of the current package. returns false if the user has cancelled
  bool setDetail(long long done, long long total, const String& text);
  
  /// Can the user cancel?
  void setCancelEnabled(bool enabled);
  bool wasCancelled() const { return cancelled; }
  
  void finish();
  
private:
  enum { DETAIL_RANGE = 1000 };
  
  wxStaticText* summary_text;
  wxStaticText* package_text;
  wxStaticText* detail_text;
  wxGauge*      overall_gauge;
  wxGauge*      detail_gauge;
  wxButton*     cancel_button;
  int           max_steps;
  bool          cancelled;
  unique_ptr<wxWindowDisabler> disabler;
  
  /// Redraw and process events
  void refresh();
  void requestCancel();
  
  DECLARE_EVENT_TABLE();
  
  void onCancel(wxCommandEvent&);
  void onClose(wxCloseEvent&);
};


// ----------------------------------------------------------------------------- : Packages window

/// A window that displays the installed packages and updates to them
class PackagesWindow : public wxDialog {
public:
  /// Show the packages window, optionally downloading the package database from the website
  PackagesWindow(Window* parent, bool download_package_list = true);
  /// Show the packages window for an installer
  PackagesWindow(Window* parent, const InstallerP& installer);
  ~PackagesWindow();
  
private:
  PackageUpdateList* package_list = nullptr; ///< List of available packages
  PackageInfoPanel*  package_info = nullptr; ///< Description of the selected package
  wxStaticText*      waiting_info = nullptr; ///< Did we get the list of installers?
  
  /// List of the packages shown in this window
  InstallablePackages installable_packages;
  InstallablePackageP package; ///< Selected package
  PackageAction       where = PACKAGE_ACT_GLOBAL;   ///< Where to install? (PACKAGE_LOCAL or PACKAGE_GLOBAL)
  
  bool waiting_for_list; ///< waiting for the list of installers?
  
  DECLARE_EVENT_TABLE();
  
  void onOk(wxCommandEvent&);
  void onActionChange(wxCommandEvent&);
  bool checkReadOnlyFilesBeforeRemoving();
  void onPackageSelect(wxCommandEvent&);
  void onUpdateUI(wxUpdateUIEvent&);
  void onIdle(wxIdleEvent&);
  
  /// Window initialization
  void init(Window* parent, bool show_only_installable);
  
  /// Check whether we have downloaded the list of installers
  /** If the download is (partially) complete, update the installable_packages list */
  bool checkInstallerList(bool refresh = true);
  /// Notify that the package list has changed
  void sendEvent();
};


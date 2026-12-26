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
class FilterCtrl;
class PackageInfoPanel;
class SetWindow;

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

/// A window to download, update and remove card frames and other packages.
/** The user first selects what to change, nothing happens until the apply button is pressed. */
class PackagesWindow : public wxDialog {
public:
  /// Show everything that is installed or that can be downloaded
  PackagesWindow(Window* parent);
  /// Show the packages in an installer
  PackagesWindow(Window* parent, const InstallerP& installer);
  ~PackagesWindow();
  
  /// Show only the packages for which there are updates
  void showUpdates();
  
private:
  PackageUpdateList* package_list = nullptr; ///< List of available packages
  PackageInfoPanel*  package_info = nullptr; ///< Description of the selected package
  FilterCtrl*        filter       = nullptr;
  wxChoice*          show         = nullptr; ///< What packages to show, see PackageShow
  wxStaticText*      list_status  = nullptr; ///< Did we get the list of installers? Are there updates?
  wxButton*          list_button  = nullptr; ///< Try to download the list again, or select all updates
  wxButton*          install_button = nullptr, *update_button = nullptr, *remove_button = nullptr, *undo_button = nullptr;
  wxStaticText*      summary      = nullptr; ///< What will happen when pressing the apply button?
  wxButton*          apply_button = nullptr;
  
  /// List of the packages shown in this window
  InstallablePackages installable_packages;
  PackageAction       where; ///< Where to install? (PACKAGE_LOCAL or PACKAGE_GLOBAL)
  PackageChoices      choices; ///< What does the user want to change?
  
  InstallerP installer;         ///< Show only the packages from this installer
  bool waiting_for_list;        ///< waiting for the list of installers?
  bool waiting_for_sizes = false;
  bool busy = false;            ///< Installing or showing another dialog
  wxTimer timer;
  
  DECLARE_EVENT_TABLE();
  
  void onApply(wxCommandEvent&);
  void onCancel(wxCommandEvent&);
  void onClose(wxCloseEvent&);
  void onCharHook(wxKeyEvent&);
  void onAction(wxCommandEvent&);
  void onCheck(wxCommandEvent&);
  void onPackageSelect(wxCommandEvent&);
  void onFilter(wxCommandEvent&);
  void onListButton(wxCommandEvent&);
  void onAddGame(wxCommandEvent&);
  void onTimer(wxTimerEvent&);
  
  bool checkReadOnlyFilesBeforeRemoving();
  /// Install and remove the packages. Returns whether something was changed, or could have been changed
  bool applyChanges(String& result);
  
  /// Window initialization
  void init(Window* parent);
  /// Find the installed and downloadable packages
  void loadPackages();
  /// Set the action for some packages, and update the window
  void choose(const InstallablePackages& packages, PackageAction action);
  
  /// Update the texts and buttons below the list
  void updateSelection();
  void updateSummary();
  /// Update the text and button above the list
  void updateListStatus();
  
  /// The set window from which this window was opened, if any
  SetWindow* findSetWindow() const;
  /// Notify that the package list has changed
  void sendEvent();
};

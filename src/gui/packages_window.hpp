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


// ----------------------------------------------------------------------------- : Set windows

/// Call this after installing or removing packages, to update the windows of the sets that are open
void package_list_changed();

// ----------------------------------------------------------------------------- : Packages window

/// A window to install the packages from a file.
/** The user first selects what to change, nothing happens until the install button is pressed. */
class PackagesWindow : public wxDialog {
public:
  /// Show the packages in an installer
  PackagesWindow(Window* parent, const InstallerP& installer);
  
private:
  PackageUpdateList* package_list = nullptr; ///< List of available packages
  PackageInfoPanel*  package_info = nullptr; ///< Description of the selected package
  wxButton*          install_button = nullptr, *update_button = nullptr, *remove_button = nullptr, *undo_button = nullptr;
  wxStaticText*      summary      = nullptr; ///< What will happen when pressing the apply button?
  wxButton*          apply_button = nullptr;
  
  /// List of the packages shown in this window
  InstallablePackages installable_packages;
  PackageAction       where; ///< Where to install? (PACKAGE_LOCAL or PACKAGE_GLOBAL)
  PackageChoices      choices; ///< What does the user want to change?

  InstallerP installer;         ///< The installer to show
  bool busy = false;            ///< Installing or showing another dialog
  wxTimer timer;               ///< To show images when they have been downloaded

  DECLARE_EVENT_TABLE();
  
  void onApply(wxCommandEvent&);
  void onCancel(wxCommandEvent&);
  void onClose(wxCloseEvent&);
  void onAction(wxCommandEvent&);
  void onCheck(wxCommandEvent&);
  void onPackageSelect(wxCommandEvent&);
  void onTimer(wxTimerEvent&);
  
  bool checkReadOnlyFilesBeforeRemoving();
  /// Install and remove the packages. Returns whether something was changed, or could have been changed
  bool applyChanges(String& result);
  
  /// Find the installed and downloadable packages
  void loadPackages();
  /// Set the action for some packages, and update the window
  void choose(const InstallablePackages& packages, PackageAction action);
  
  /// Update the texts and buttons below the list
  void updateSelection();
  void updateSummary();
};

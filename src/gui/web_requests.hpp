//+----------------------------------------------------------------------------+
//| Description:  Magic Set Editor - Program to make card games                |
//| Copyright:    (C) Twan van Laarhoven and the other MSE developers          |
//| License:      GNU General Public License 2 or later (see file COPYING)     |
//+----------------------------------------------------------------------------+

#pragma once

// ----------------------------------------------------------------------------- : Includes

#include <util/prec.hpp>
#include <wx/timer.h>
#include <wx/webrequest.h>
#include <functional>

// ----------------------------------------------------------------------------- : WebRequests

/// Gets things from the internet in the background, the results arrive as events in the main thread
/** There is a fixed number of slots. Each has only one request at a time, a new one replaces the previous one */
class WebRequests : public wxEvtHandler {
public:
  /// Called with the HTTP status and the contents. The status is 0 if there was no complete answer, the contents are empty if there was an error
  typedef std::function<void(int, const std::string&)> Callback;

  WebRequests(int slot_count);

  void get(int slot, const String& url, const Callback& on_done, const String& accept = _("application/json"));
  void cancel(int slot);
  /// Is this slot waiting for an answer?
  bool isBusy(int slot) const { return !slots[slot]->url.empty(); }

  /// Stop everything and delete this object. Not right away, there can still be events for it
  void close();

private:
  struct Slot {
    int id = 0;
    wxWebRequest request;
    String url;
    Callback on_done;
    String accept;
    int attempt = 0;
    wxTimer timer; ///< For requests that have to wait

    void clear();
  };
  vector<unique_ptr<Slot>> slots;
  int next_id = 1;
  set<int> unfinished; ///< Ids of requests for which there will be more events, also cancelled ones
  bool closed = false;

  void destroyIfDone();
  /// Start the request, or wait if there was another search just before it
  void start(Slot& slot);
  void onState(wxWebRequestEvent& ev);
};

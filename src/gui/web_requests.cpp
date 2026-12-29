//+----------------------------------------------------------------------------+
//| Description:  Magic Set Editor - Program to make card games                |
//| Copyright:    (C) Twan van Laarhoven and the other MSE developers          |
//| License:      GNU General Public License 2 or later (see file COPYING)     |
//+----------------------------------------------------------------------------+

// ----------------------------------------------------------------------------- : Includes

#include <util/prec.hpp>
#include <gui/web_requests.hpp>
#include <util/version.hpp>

const int MAX_ATTEMPTS = 3;
const int TIME_BETWEEN_SEARCHES = 500; // scryfall refuses requests for some time if there are more than two searches per second

// ----------------------------------------------------------------------------- : WebRequests

void WebRequests::Slot::clear() {
  id = 0;
  request = wxWebRequest();
  url.clear();
  on_done = nullptr;
}

WebRequests::WebRequests(int slot_count) {
  Bind(wxEVT_WEBREQUEST_STATE, &WebRequests::onState, this);
  for (int i = 0; i < slot_count; ++i) {
    slots.push_back(make_unique<Slot>());
    Slot* slot = slots.back().get();
    slot->timer.Bind(wxEVT_TIMER, [this, slot](wxTimerEvent&) { start(*slot); });
  }
}

void WebRequests::get(int slot, const String& url, const Callback& on_done, const String& accept) {
  cancel(slot);
  Slot& s = *slots[slot];
  s.url = url;
  s.on_done = on_done;
  s.accept = accept;
  s.attempt = 1;
  start(s);
}

void WebRequests::cancel(int slot) {
  Slot& s = *slots[slot];
  s.timer.Stop();
  wxWebRequest old = s.request;
  s.clear(); // before cancelling, so the event for that is ignored
  if (old.IsOk()) old.Cancel();
}

void WebRequests::close() {
  closed = true;
  for (size_t i = 0; i < slots.size(); ++i) cancel((int)i);
  destroyIfDone();
}

void WebRequests::destroyIfDone() {
  if (closed && unfinished.empty()) wxTheApp->ScheduleForDestruction(this);
}

void WebRequests::start(Slot& slot) {
  static wxLongLong last_search = 0;
  if (slot.url.find(_("/cards/search?")) != String::npos) {
    wxLongLong now = wxGetUTCTimeMillis();
    wxLongLong wait = last_search + TIME_BETWEEN_SEARCHES - now;
    if (wait > 0 && wait <= TIME_BETWEEN_SEARCHES) {
      slot.timer.StartOnce(wait.ToLong());
      return;
    }
    last_search = now;
  }
  slot.id = next_id++;
  slot.request = wxWebSession::GetDefault().CreateRequest(this, slot.url, slot.id);
  if (!slot.request.IsOk()) {
    Callback on_done = slot.on_done;
    slot.clear();
    on_done(0, std::string());
    return;
  }
  slot.request.SetHeader(_("User-Agent"), _("ProxyMaster/") + app_version.toString());
  slot.request.SetHeader(_("Accept"), slot.accept);
  unfinished.insert(slot.id);
  slot.request.Start();
}

void WebRequests::onState(wxWebRequestEvent& ev) {
  auto state = ev.GetState();
  if (state == wxWebRequest::State_Active || state == wxWebRequest::State_Idle) return;
  unfinished.erase(ev.GetId());
  if (closed) return destroyIfDone();
  for (auto& slot : slots) {
    if (slot->id != ev.GetId()) continue;
    wxWebResponse response = ev.GetResponse();
    int status = response.IsOk() ? response.GetStatus() : 0;
    if (state != wxWebRequest::State_Completed && status < 400) status = 0; // the connection was lost before the end
    if (status == 0 && slot->attempt < MAX_ATTEMPTS) {
      // for example, the server closed the connection because it was not used for some time
      ++slot->attempt;
      start(*slot);
      return;
    }
    Callback on_done = slot->on_done;
    slot->clear();
    std::string contents;
    wxInputStream* in = state == wxWebRequest::State_Completed && response.IsOk() ? response.GetStream() : nullptr;
    if (in) {
      char buffer[16384];
      while (size_t count = in->Read(buffer, sizeof(buffer)).LastRead()) contents.append(buffer, count);
    }
    on_done(status, contents);
    return;
  }
}

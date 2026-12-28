//+----------------------------------------------------------------------------+
//| Description:  Magic Set Editor - Program to make card games                |
//| Copyright:    (C) Twan van Laarhoven and the other MSE developers          |
//| License:      GNU General Public License 2 or later (see file COPYING)     |
//+----------------------------------------------------------------------------+

// ----------------------------------------------------------------------------- : Includes

#include <util/prec.hpp>
#include <gui/card_search_panel.hpp>
#include <gui/loading_picture.hpp>
#include <gui/web_image.hpp>
#include <util/version.hpp>
#include <wx/mstream.h>
#include <wx/statbmp.h>
#include <wx/webrequest.h>

const wxSize PICTURE_SIZE(215, 300);
const int TIME_BEFORE_SEARCH = 150; // milliseconds, don't search for every letter when typing fast
const int TIME_BEFORE_PRINTINGS = 150;
const int MAX_ATTEMPTS = 3;
const int TIME_BETWEEN_SEARCHES = 500; // scryfall refuses requests for some time if there are more than two searches per second

// ----------------------------------------------------------------------------- : CardSearchRequests

/// What a request is for. There is only one at a time for each of these, a new one replaces the previous one
enum SearchRequestKind {
  REQUEST_NAMES,
  REQUEST_PRINTINGS,
  REQUEST_PICTURE,
  REQUEST_CONNECT,
  REQUEST_KIND_COUNT
};

/// Gets things from the internet in the background, the results arrive as events in the main thread
class CardSearchRequests : public wxEvtHandler {
public:
  /// Called with the HTTP status and the contents, the status is 0 if there was no answer
  typedef std::function<void(int, const std::string&)> Callback;

  CardSearchRequests() {
    Bind(wxEVT_WEBREQUEST_STATE, &CardSearchRequests::onState, this);
    for (int kind = 0; kind < REQUEST_KIND_COUNT; ++kind) {
      timers[kind].Bind(wxEVT_TIMER, [this, kind](wxTimerEvent&) { startNow((SearchRequestKind)kind); });
    }
  }

  void get(SearchRequestKind kind, const String& url, const Callback& on_done) {
    cancel(kind);
    start(kind, url, on_done, 1);
  }

  void cancel(SearchRequestKind kind) {
    timers[kind].Stop();
    Active old = active[kind];
    active[kind] = Active(); // before cancelling, so the event for that is ignored
    if (old.request.IsOk()) old.request.Cancel();
  }

  /// Stop everything and delete this object. Not right away, there can still be events for it
  void close() {
    closed = true;
    for (int kind = 0; kind < REQUEST_KIND_COUNT; ++kind) cancel((SearchRequestKind)kind);
    destroyIfDone();
  }

private:
  struct Active {
    int id = 0;
    wxWebRequest request;
    String url;
    Callback on_done;
    int attempt = 0;
  };
  Active active[REQUEST_KIND_COUNT];
  wxTimer timers[REQUEST_KIND_COUNT]; ///< For requests that have to wait
  int next_id = 1;
  set<int> unfinished; ///< Ids of requests for which there will be more events, also cancelled ones
  bool closed = false;

  void destroyIfDone() {
    if (closed && unfinished.empty()) wxTheApp->ScheduleForDestruction(this);
  }

  void start(SearchRequestKind kind, const String& url, const Callback& on_done, int attempt) {
    active[kind] = {0, wxWebRequest(), url, on_done, attempt};
    startNow(kind);
  }

  /// Start the request, or wait if there was another search just before it
  void startNow(SearchRequestKind kind) {
    static wxLongLong last_search = 0;
    Active& a = active[kind];
    if (a.url.find(_("/cards/search?")) != String::npos) {
      wxLongLong now = wxGetUTCTimeMillis();
      wxLongLong wait = last_search + TIME_BETWEEN_SEARCHES - now;
      if (wait > 0 && wait <= TIME_BETWEEN_SEARCHES) {
        timers[kind].StartOnce(wait.ToLong());
        return;
      }
      last_search = now;
    }
    a.id = next_id++;
    a.request = wxWebSession::GetDefault().CreateRequest(this, a.url, a.id);
    if (!a.request.IsOk()) {
      Callback on_done = a.on_done;
      a = Active();
      return on_done(0, std::string());
    }
    a.request.SetHeader(_("User-Agent"), _("ProxyMaster/") + app_version.toString());
    a.request.SetHeader(_("Accept"), kind == REQUEST_PICTURE ? _("image/*") : _("application/json"));
    unfinished.insert(a.id);
    a.request.Start();
  }

  void onState(wxWebRequestEvent& ev) {
    auto state = ev.GetState();
    if (state == wxWebRequest::State_Active || state == wxWebRequest::State_Idle) return;
    unfinished.erase(ev.GetId());
    if (closed) return destroyIfDone();
    for (int kind = 0; kind < REQUEST_KIND_COUNT; ++kind) {
      Active& a = active[kind];
      if (a.id != ev.GetId()) continue;
      Active done = a;
      a = Active();
      wxWebResponse response = ev.GetResponse();
      int status = response.IsOk() ? response.GetStatus() : 0;
      if (status == 0 && done.attempt < MAX_ATTEMPTS) {
        // for example, the server closed the connection because it was not used for some time
        start((SearchRequestKind)kind, done.url, done.on_done, done.attempt + 1);
        return;
      }
      std::string contents;
      wxInputStream* in = state == wxWebRequest::State_Completed && response.IsOk() ? response.GetStream() : nullptr;
      if (in) {
        char buffer[16384];
        while (size_t count = in->Read(buffer, sizeof(buffer)).LastRead()) contents.append(buffer, count);
      }
      done.on_done(status, contents);
      return;
    }
  }
};

// ----------------------------------------------------------------------------- : CardSearchPanel

CardSearchPanel::CardSearchPanel(Window* parent, const std::function<void(const CardListEntry&)>& on_add)
  : wxPanel(parent, wxID_ANY)
  , on_add(on_add)
  , requests(new CardSearchRequests) {
  search_cards = new wxRadioButton(this, wxID_ANY, _BUTTON_("search for cards"), wxDefaultPosition, wxDefaultSize, wxRB_GROUP);
  search_tokens = new wxRadioButton(this, wxID_ANY, _BUTTON_("search for tokens"));
  search_cards->SetValue(true);
  text = new wxTextCtrl(this, wxID_ANY, String(), wxDefaultPosition, wxDefaultSize, wxTE_PROCESS_ENTER);
  text->SetHint(_LABEL_("card search hint"));
  names = new wxListBox(this, wxID_ANY, wxDefaultPosition, wxSize(230, PICTURE_SIZE.y), 0, nullptr, wxLB_SINGLE | wxLB_NEEDED_SB);
  Window* picture_area = new wxPanel(this, wxID_ANY, wxDefaultPosition, PICTURE_SIZE);
  picture_area->SetMinSize(PICTURE_SIZE);
  picture = new wxStaticBitmap(picture_area, wxID_ANY, wxBitmap(), wxPoint(0, 0), PICTURE_SIZE);
  loading = new LoadingPicture(picture_area, PICTURE_SIZE); // in the same place as the picture
  printing = new wxChoice(this, wxID_ANY, wxDefaultPosition, wxSize(100, -1));
  status = new wxStaticText(this, wxID_ANY, String(), wxDefaultPosition, wxDefaultSize, wxST_NO_AUTORESIZE | wxST_ELLIPSIZE_END);
  add_button = new wxButton(this, wxID_ANY, _BUTTON_("add to list"));
  wxSizer* s = new wxBoxSizer(wxVERTICAL);
  wxSizer* s1 = new wxBoxSizer(wxHORIZONTAL);
  s1->Add(new wxStaticText(this, wxID_ANY, _LABEL_("card search")), 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 8);
  s1->Add(search_cards, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 8);
  s1->Add(search_tokens, 0, wxALIGN_CENTER_VERTICAL);
  s->Add(s1, 0, wxBOTTOM, 4);
  s->Add(text, 0, wxEXPAND | wxBOTTOM, 8);
  wxSizer* s2 = new wxBoxSizer(wxHORIZONTAL);
  s2->Add(names, 1, wxEXPAND | wxRIGHT, 8);
  s2->Add(picture_area, 0, wxALIGN_TOP);
  s->Add(s2, 1, wxEXPAND | wxBOTTOM, 8);
  s->Add(printing, 0, wxEXPAND | wxBOTTOM, 8);
  wxSizer* s3 = new wxBoxSizer(wxHORIZONTAL);
  s3->Add(status, 1, wxALIGN_CENTER_VERTICAL | wxRIGHT, 8);
  s3->Add(add_button, 0);
  s->Add(s3, 0, wxEXPAND);
  SetSizer(s);
  setPrintings({});
  add_button->Disable();
  // Connecting takes longer than getting a picture, so do that while the user is typing. The answer is not important
  requests->get(REQUEST_CONNECT, _("https://cards.scryfall.io/"), [](int, const std::string&) {});
  // Events
  search_cards->Bind(wxEVT_RADIOBUTTON, [this](wxCommandEvent&) { searchAgain(); });
  search_tokens->Bind(wxEVT_RADIOBUTTON, [this](wxCommandEvent&) { searchAgain(); });
  text->Bind(wxEVT_TEXT, &CardSearchPanel::onText, this);
  text->Bind(wxEVT_KEY_DOWN, &CardSearchPanel::onTextKey, this);
  text->Bind(wxEVT_TEXT_ENTER, [this](wxCommandEvent&) { addCard(); });
  names->Bind(wxEVT_LISTBOX, &CardSearchPanel::onSelectName, this);
  names->Bind(wxEVT_LISTBOX_DCLICK, [this](wxCommandEvent&) { addCard(); });
  printing->Bind(wxEVT_CHOICE, [this](wxCommandEvent&) { showPicture(); });
  add_button->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { addCard(); });
  search_timer.Bind(wxEVT_TIMER, [this](wxTimerEvent&) { search(); });
  printings_timer.Bind(wxEVT_TIMER, [this](wxTimerEvent&) { loadPrintings(); });
}

CardSearchPanel::~CardSearchPanel() {
  requests->close();
}

void CardSearchPanel::focus() {
  text->SetFocus();
  text->SelectAll();
}

// ----------------------------------------------------------------------------- : CardSearchPanel : names

String CardSearchPanel::query() const {
  return text->GetValue().Trim().Trim(false);
}

void CardSearchPanel::searchAgain() {
  requests->cancel(REQUEST_NAMES);
  searched.clear();
  setNames({});
  search();
  focus();
}

void CardSearchPanel::search() {
  search_timer.Stop();
  const String query = this->query();
  if (query == searched) return;
  searched = query;
  if (query.size() < 2) {
    requests->cancel(REQUEST_NAMES);
    status->SetLabel(String());
    setNames({});
    return;
  }
  status->SetLabel(_LABEL_("card search busy"));
  auto show = [this, query](int http_status, const std::string& answer) {
    // It answers with 404 if there are no cards with this name
    vector<CardName> found;
    bool ok = http_status == 200 || http_status == 404;
    try {
      if (http_status == 200) found = parse_card_names(answer);
      sort_card_names(found, query);
    } catch (const Error&) {
      ok = false;
    }
    status->SetLabel(!ok ? _LABEL_("card search failed") : found.empty() ? _LABEL_("card search none")
                                                                         : String());
    setNames(found);
    if (!ok) searched.clear(); // so it can be tried again
  };
  if (search_tokens->GetValue()) {
    requests->get(REQUEST_NAMES, token_search_url(query), show);
    return;
  }
  requests->get(REQUEST_NAMES, card_names_url(query), [this, query, show](int http_status, const std::string& answer) {
    try {
      if (http_status == 200 && parse_card_names(answer).empty()) {
        // It only knows complete words, so for "light bo" another way to search is needed
        requests->get(REQUEST_NAMES, card_search_url(query), show);
        return;
      }
    } catch (const Error&) {} // show reports it
    show(http_status, answer);
  });
}

void CardSearchPanel::setNames(const vector<CardName>& found) {
  names_for = searched;
  found_names = found;
  wxArrayString items;
  for (auto const& card : found) items.Add(card.label);
  names->Set(items);
  if (!found.empty()) names->SetSelection(0);
  add_button->Enable(!found.empty());
  loadPrintings();
}

void CardSearchPanel::moveSelection(int by) {
  int count = (int)names->GetCount();
  if (count == 0) return;
  names->SetSelection(max(0, min(count - 1, names->GetSelection() + by)));
  names->EnsureVisible(names->GetSelection());
  setPrintings({});
  loading->start();
  printings_timer.StartOnce(TIME_BEFORE_PRINTINGS);
}

void CardSearchPanel::onText(wxCommandEvent& ev) {
  search_timer.StartOnce(TIME_BEFORE_SEARCH);
  // the window shouldn't handle this, it is for the list of cards
}

void CardSearchPanel::onTextKey(wxKeyEvent& ev) {
  if (ev.GetKeyCode() == WXK_DOWN) moveSelection(1);
  else if (ev.GetKeyCode() == WXK_UP) moveSelection(-1);
  else ev.Skip();
}

void CardSearchPanel::onSelectName(wxCommandEvent&) {
  moveSelection(0);
}

// ----------------------------------------------------------------------------- : CardSearchPanel : printings

void CardSearchPanel::loadPrintings() {
  printings_timer.Stop();
  add_when_loaded = false;
  setPrintings({});
  int selected = names->GetSelection();
  if (selected == wxNOT_FOUND) {
    requests->cancel(REQUEST_PRINTINGS);
    loading->stop();
    return;
  }
  const String url = found_names.at(selected).printings_url;
  auto known = known_printings.find(url);
  if (known != known_printings.end()) {
    status->SetLabel(String());
    setPrintings(known->second);
    if (printings.empty()) loading->stop();
    return;
  }
  status->SetLabel(_LABEL_("card search busy"));
  loading->start();
  requests->get(REQUEST_PRINTINGS, url, [this, url](int http_status, const std::string& answer) {
    try {
      if (http_status == 200) {
        String next_url;
        setPrintings(parse_card_printings(answer, next_url));
        if (printings.empty()) loading->stop();
        status->SetLabel(String());
        if (add_when_loaded && !printings.empty()) addCard();
        add_when_loaded = false;
        loadMorePrintings(url, next_url);
        return;
      }
    } catch (const Error&) {}
    status->SetLabel(_LABEL_("card search failed")); // it can still be added by name
    loading->stop();
  });
}

void CardSearchPanel::loadMorePrintings(const String& first_url, const String& url) {
  if (url.empty()) {
    known_printings[first_url] = printings;
    return;
  }
  // Basic lands have hundreds. The ones that are already there can be used while waiting for the rest
  requests->get(REQUEST_PRINTINGS, url, [this, first_url](int http_status, const std::string& answer) {
    if (http_status != 200) return;
    try {
      String next_url;
      wxArrayString items;
      for (auto const& p : parse_card_printings(answer, next_url)) {
        printings.push_back(p);
        items.Add(p.label);
      }
      if (!items.empty()) printing->Append(items);
      loadMorePrintings(first_url, next_url);
    } catch (const Error&) {} // there are enough others
  });
}

void CardSearchPanel::setPrintings(const vector<CardPrinting>& found) {
  if (found.empty()) requests->cancel(REQUEST_PRINTINGS);
  printings = found;
  wxArrayString items;
  for (auto const& p : printings) items.Add(p.label);
  printing->Set(items);
  printing->Enable(printings.size() > 1);
  // Many cards also have special versions, those are not what you'd expect to see first
  auto normal = find_if(printings.begin(), printings.end(), [](const CardPrinting& p) { return p.normal; });
  if (!printings.empty()) printing->SetSelection(normal == printings.end() ? 0 : (int)(normal - printings.begin()));
  showPicture();
}

void CardSearchPanel::showPicture() {
  requests->cancel(REQUEST_PICTURE);
  int selected = printing->GetSelection();
  String url = selected >= 0 && selected < (int)printings.size() ? printings[selected].image_url : String();
  auto it = pictures.find(url);
  picture->SetBitmap(it == pictures.end() ? wxBitmap() : it->second);
  if (url.empty() || it != pictures.end()) {
    if (!printings.empty()) loading->stop(); // otherwise it is still waiting for the printings
    return;
  }
  loading->start();
  requests->get(REQUEST_PICTURE, url, [this, url](int http_status, const std::string& contents) {
    loading->stop();
    if (http_status != 200) return;
    wxLogNull no_log;
    wxMemoryInputStream stream(contents.data(), contents.size());
    Image image(stream);
    if (!image.IsOk()) return;
    pictures[url] = wxBitmap(shrink_to_fit(image, PICTURE_SIZE));
    picture->SetBitmap(pictures[url]);
  });
}

// ----------------------------------------------------------------------------- : CardSearchPanel : adding

void CardSearchPanel::addCard() {
  int selected = names->GetSelection();
  if (selected == wxNOT_FOUND || names_for != query()) return; // still searching
  CardListEntry entry;
  entry.name = found_names.at(selected).name;
  int p = printing->GetSelection();
  if (p >= 0 && p < (int)printings.size()) {
    entry.set_code = printings[p].set_code;
    entry.number = printings[p].number;
  } else if (search_tokens->GetValue()) {
    // Many tokens have the same name, only the printing tells which one it is
    loadPrintings();
    if (printings.empty()) add_when_loaded = true;
    else addCard();
    return;
  }
  on_add(entry);
  focus();
}

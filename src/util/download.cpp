//+----------------------------------------------------------------------------+
//| Description:  Magic Set Editor - Program to make card games                |
//| Copyright:    (C) Twan van Laarhoven and the other MSE developers          |
//| License:      GNU General Public License 2 or later (see file COPYING)     |
//+----------------------------------------------------------------------------+

// ----------------------------------------------------------------------------- : Includes

#include <util/prec.hpp>
#include <util/download.hpp>
#include <mutex>
#include <util/error.hpp>
#include <util/file_utils.hpp>
#include <util/version.hpp>
#include <wx/evtloop.h>
#include <wx/filename.h>
#include <wx/stdpaths.h>
#include <wx/webrequest.h>
#include <wx/wfstream.h>

// ----------------------------------------------------------------------------- : Web sessions

wxWebSessionSync new_web_session() {
  static std::mutex mutex; // wxWidgets initializes itself the first time
  std::lock_guard<std::mutex> lock(mutex);
  return wxWebSessionSync::New();
}

// ----------------------------------------------------------------------------- : Utility

const size_t MAX_SIMULTANEOUS_DOWNLOADS = 8;
const int    MAX_DOWNLOAD_ATTEMPTS      = 5;
const int    FIRST_RETRY_DELAY          = 500; // milliseconds, doubles after each attempt

String percent_encode(const String& path) {
  static const char* hex = "0123456789ABCDEF";
  String out;
  const wxScopedCharBuffer utf8 = path.utf8_str();
  for (size_t i = 0 ; i < utf8.length() ; ++i) {
    unsigned char c = (unsigned char)utf8.data()[i];
    if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || strchr("-_.~/", c)) {
      out += (char)c;
    } else {
      out += '%';
      out += hex[c >> 4];
      out += hex[c & 15];
    }
  }
  return out;
}

std::string read_whole_file(const String& filename) {
  wxFileInputStream file(filename);
  if (!file.IsOk()) throw Error(_("Can not read file: ") + filename);
  std::string contents((size_t)file.GetLength(), '\0');
  if (!contents.empty() && !file.ReadAll(&contents[0], contents.size())) {
    throw Error(_("Can not read file: ") + filename);
  }
  return contents;
}

DownloadDirectory::DownloadDirectory()
  : path(wxStandardPaths::Get().GetUserDataDir() + _("/download-") + (String() << wxGetProcessId()))
{
  remove();
  if (!wxFileName::Mkdir(path, wxS_DIR_DEFAULT, wxPATH_MKDIR_FULL)) {
    throw Error(_("Can not create directory: ") + path);
  }
}

DownloadDirectory::~DownloadDirectory() {
  remove();
}

void DownloadDirectory::remove() {
  if (wxDirExists(path)) remove_file_or_dir(path);
}

// ----------------------------------------------------------------------------- : Downloading

bool download_files(const vector<Download>& files, const DownloadProgressCallback& progress) {
  if (files.empty()) return true;
  long long total = 0, received = 0;
  for (auto const& file : files) {
    total = file.size < 0 || total < 0 ? -1 : total + file.size;
  }
  if (progress && !progress(0, total)) return false;

  struct Active {
    size_t       file = 0UL;
    int          attempt = 0;
    wxWebRequest request;
  };
  wxEvtHandler     handler;
  wxEventLoop      loop;
  struct Retry {
    size_t     file;
    int        attempt;
    wxLongLong when;
  };
  map<int, Active> active;
  vector<Retry>    retries;
  size_t next_file   = 0;
  int    next_id     = 1;
  bool   cancelled   = false;
  bool   in_callback = false; // guard against re-entrancy, the callback may process events
  String failed_url;

  auto start = [&](size_t file, int attempt) {
    int id = next_id++;
    wxWebRequest request = wxWebSession::GetDefault().CreateRequest(&handler, files[file].url, id);
    if (!request.IsOk()) {
      failed_url = files[file].url;
      return;
    }
    request.SetHeader(_("User-Agent"), _("ProxyMaster/") + app_version.toString());
    request.SetHeader(_("Accept"), _("application/json;q=0.9,*/*;q=0.8"));
    if (!files[file].post_json.empty()) {
      request.SetData(files[file].post_json, _("application/json"), wxConvUTF8);
    }
    active[id] = {file, attempt, request};
    request.Start();
  };
  auto stop = [&]() {
    // cancelling a request can remove it from the list
    vector<wxWebRequest> requests;
    for (auto& a : active) requests.push_back(a.second.request);
    for (auto& request : requests) request.Cancel();
  };
  auto start_more = [&]() {
    bool stopped = cancelled || !failed_url.empty();
    for (size_t i = 0 ; !stopped && i < retries.size() && active.size() < MAX_SIMULTANEOUS_DOWNLOADS ; ) {
      if (retries[i].when > wxGetUTCTimeMillis()) {
        ++i;
      } else {
        Retry retry = retries[i];
        retries.erase(retries.begin() + i);
        start(retry.file, retry.attempt);
      }
    }
    // While there is something to retry the server is probably busy, so don't start anything new
    while (!stopped && failed_url.empty() && retries.empty() && active.size() < MAX_SIMULTANEOUS_DOWNLOADS && next_file < files.size()) {
      start(next_file++, 1);
    }
    if (active.empty() && (stopped || !failed_url.empty() || retries.empty())) loop.ScheduleExit();
  };
  auto save = [&](const Download& file, const wxWebResponse& response) {
    if (response.GetStatus() != 200) return false;
    wxInputStream* in = response.GetStream();
    if (!in || !in->IsOk()) return false;
    create_parent_dirs(file.target);
    wxFileOutputStream out(file.target);
    if (!out.IsOk()) return false;
    char buffer[16384];
    while (true) {
      size_t count = in->Read(buffer, sizeof(buffer)).LastRead();
      if (count == 0) break;
      if (!out.WriteAll(buffer, count)) return false; // the disk is probably full
    }
    if (in->GetLastError() != wxSTREAM_EOF && in->GetLastError() != wxSTREAM_NO_ERROR) return false;
    return out.Close() && (file.size < 0 || wxFileName::GetSize(file.target) == wxULongLong((wxULongLong_t)file.size));
  };

  handler.Bind(wxEVT_WEBREQUEST_STATE, [&](wxWebRequestEvent& ev) {
    auto state = ev.GetState();
    if (state == wxWebRequest::State_Unauthorized) {
      wxWebRequest request = ev.GetRequest();
      request.Cancel();
      return;
    }
    if (state != wxWebRequest::State_Completed && state != wxWebRequest::State_Failed && state != wxWebRequest::State_Cancelled) return;
    auto it = active.find(ev.GetId());
    if (it == active.end()) return;
    Active done = it->second;
    active.erase(it);
    const Download& file = files[done.file];
    bool missing = false;
    if (state == wxWebRequest::State_Failed && file.may_be_missing) {
      wxWebResponse response = ev.GetResponse();
      missing = response.IsOk() && response.GetStatus() == 404;
      // an earlier attempt could have left an incomplete file
      if (missing && wxFileExists(file.target)) wxRemoveFile(file.target);
    }
    if (missing || (state == wxWebRequest::State_Completed && save(file, ev.GetResponse()))) {
      received += max(0ll, file.size);
    } else if (!cancelled && failed_url.empty()) {
      if (done.attempt < MAX_DOWNLOAD_ATTEMPTS) {
        retries.push_back({done.file, done.attempt + 1, wxGetUTCTimeMillis() + (FIRST_RETRY_DELAY << (done.attempt - 1))});
      } else {
        failed_url = file.url;
      }
      if (!failed_url.empty()) stop();
    }
    start_more();
  });
  wxTimer timer(&handler);
  handler.Bind(wxEVT_TIMER, [&](wxTimerEvent&) {
    if (in_callback) return;
    if (!retries.empty()) start_more();
    if (!progress || cancelled || !failed_url.empty()) return;
    in_callback = true;
    bool keep_going = progress(received, total);
    in_callback = false;
    if (!keep_going) {
      cancelled = true;
      stop();
      if (active.empty()) loop.ScheduleExit();
    }
  });
  handler.CallAfter(start_more);
  timer.Start(100);
  loop.Run();
  timer.Stop();
  if (cancelled) return false;
  if (!failed_url.empty()) throw Error(_ERROR_1_("can't download file", failed_url));
  return true;
}

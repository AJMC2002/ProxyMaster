//+----------------------------------------------------------------------------+
//| Description:  Magic Set Editor - Program to make card games                |
//| Copyright:    (C) Twan van Laarhoven and the other MSE developers          |
//| License:      GNU General Public License 2 or later (see file COPYING)     |
//+----------------------------------------------------------------------------+

// ----------------------------------------------------------------------------- : Includes

#include <util/prec.hpp>
#include <data/github_pack.hpp>
#include <data/font.hpp>
#include <util/error.hpp>
#include <util/file_utils.hpp>
#include <util/io/package_manager.hpp>
#include <wx/evtloop.h>
#include <wx/filename.h>
#include <wx/stdpaths.h>
#include <wx/webrequest.h>
#include <wx/wfstream.h>
#include <boost/json.hpp>
#include <regex>

// ----------------------------------------------------------------------------- : Utility

const size_t MAX_SIMULTANEOUS_DOWNLOADS = 8;
const int    MAX_DOWNLOAD_ATTEMPTS      = 5;
const int    FIRST_RETRY_DELAY          = 500; // milliseconds, doubles after each attempt

/// Is this a path that stays inside the directory it is relative to?
static bool is_safe_path(const String& path) {
  if (path.empty() || path.find_first_of(_("\\:")) != String::npos) return false;
  size_t start = 0;
  while (true) {
    size_t end = path.find(_('/'), start);
    String part = path.substr(start, end == String::npos ? String::npos : end - start);
    if (part.empty() || part == _(".") || part == _("..")) return false;
    if (end == String::npos) return true;
    start = end + 1;
  }
}

static String percent_encode(const String& path) {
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

static std::string read_whole_file(const String& filename) {
  wxFileInputStream file(filename);
  if (!file.IsOk()) throw Error(_("Can not read file: ") + filename);
  std::string contents((size_t)file.GetLength(), '\0');
  if (!contents.empty() && !file.ReadAll(&contents[0], contents.size())) {
    throw Error(_("Can not read file: ") + filename);
  }
  return contents;
}

/// A directory for files that are not complete yet. On the same disk as the packages, so files can be moved.
class DownloadDirectory {
public:
  DownloadDirectory() : path(wxStandardPaths::Get().GetUserDataDir() + _("/download-") + (String() << wxGetProcessId())) {
    remove();
    if (!wxFileName::Mkdir(path, wxS_DIR_DEFAULT, wxPATH_MKDIR_FULL)) {
      throw Error(_("Can not create directory: ") + path);
    }
  }
  ~DownloadDirectory() { remove(); }
  const String path;
private:
  void remove() {
    if (wxDirExists(path)) remove_file_or_dir(path);
  }
};

// ----------------------------------------------------------------------------- : GitHubPack

String GitHubPack::fileUrl(const String& path) const {
  return _("https://raw.githubusercontent.com/") + repository + _("/") + revision + _("/") + percent_encode(path);
}

bool GitHubPack::loadFileList(const DownloadProgressCallback& progress) {
  directories.clear();
  DownloadDirectory temp;
  String filename = temp.path + _("/files.json");
  String url = _("https://api.github.com/repos/") + repository + _("/git/trees/HEAD?recursive=1");
  if (!download({{url, filename, -1}}, progress)) return false;
  try {
    boost::json::value list = boost::json::parse(read_whole_file(filename));
    if (list.at("truncated").as_bool()) throw Error(_("The list of files is incomplete"));
    auto const& sha = list.at("sha").as_string();
    revision = String::FromUTF8(sha.data(), sha.size()); // so all files are from the same version as this list
    for (auto const& item : list.at("tree").as_array()) {
      if (item.at("type").as_string() != "blob") continue;
      auto const& utf8 = item.at("path").as_string();
      String path = String::FromUTF8(utf8.data(), utf8.size());
      if (!is_safe_path(path)) continue;
      // "data/some.mse-style/images/x.png" belongs to the package, anything else to the directory it is in
      size_t end = starts_with(path, _("data/")) ? path.find(_('/'), 5) : path.rfind(_('/'));
      if (end == String::npos) continue;
      directories[path.substr(0, end)].push_back({path, item.at("size").to_number<long long>()});
    }
  } catch (const std::exception&) {
    throw Error(_("Unexpected answer from ") + url);
  }
  return true;
}

bool GitHubPack::installPackages(const vector<String>& names, const DownloadProgressCallback& progress) {
  String data_dir = wxStandardPaths::Get().GetUserDataDir() + _("/data");
  DownloadDirectory temp;
  // Find out what is needed, by looking at the main file of the packages
  static const std::regex reference("(?:^[ \\t]*(?:package|depends on):[ \\t]*|/)([A-Za-z0-9_-]+\\.mse-[a-z-]+)");
  set<String> seen;
  vector<String> todo = names, needed;
  while (!todo.empty()) {
    vector<Download> main_files;
    FOR_EACH(name, todo) {
      if (!seen.insert(name).second) continue;
      Version version;
      if (package_manager.installedVersion(name, version)) continue;
      if (directories.find(_("data/") + name) == directories.end()) {
        throw PackageNotFoundError(_ERROR_1_("package not found", name), name);
      }
      needed.push_back(name);
      String main_file = name.substr(name.rfind(_(".mse-")) + 5);
      main_files.push_back({fileUrl(_("data/") + name + _("/") + main_file), temp.path + _("/") + name + _(".main"), -1});
    }
    todo.clear();
    if (!download(main_files, [&](long long, long long) { return !progress || progress(0, -1); })) return false;
    for (auto const& file : main_files) {
      std::istringstream contents(read_whole_file(file.target));
      std::string line;
      while (std::getline(contents, line)) {
        for (std::sregex_iterator it(line.begin(), line.end(), reference), end ; it != end ; ++it) {
          String name = String::FromUTF8((*it)[1].str());
          // Old packages sometimes refer to things that no longer exist, they work without those
          if (directories.find(_("data/") + name) != directories.end()) todo.push_back(name);
        }
      }
    }
  }
  // Download everything
  vector<Download> files;
  FOR_EACH(name, needed) {
    for (auto const& file : directories[_("data/") + name]) {
      files.push_back({fileUrl(file.path), temp.path + _("/") + file.path, file.size});
    }
  }
  if (!download(files, progress)) return false;
  // Everything is complete, now move it into place
  if (!wxDirExists(data_dir)) wxFileName::Mkdir(data_dir, wxS_DIR_DEFAULT, wxPATH_MKDIR_FULL);
  vector<String> installed;
  FOR_EACH(name, needed) {
    String target = data_dir + _("/") + name;
    if (!rename_file_or_dir(temp.path + _("/data/") + name, target)) {
      // Don't leave packages behind without the packages they depend on
      FOR_EACH(dir, installed) remove_file_or_dir(dir);
      throw Error(_ERROR_1_("cannot create file", target));
    }
    installed.push_back(target);
    package_manager.evictFromCache(name);
  }
  return true;
}

bool GitHubPack::downloadFonts(const String& directory, const String& target, const DownloadProgressCallback& progress) {
  auto it = directories.find(directory);
  if (it == directories.end()) throw Error(_("Directory not found: ") + directory);
  DownloadDirectory temp;
  vector<Download> files;
  vector<pair<String,String>> moves;
  for (auto const& file : it->second) {
    String name = file.path.substr(directory.size() + 1);
    if (!FontRef::isFontFile(name) || wxFileExists(target + _("/") + name)) continue;
    files.push_back({fileUrl(file.path), temp.path + _("/") + name, file.size});
    moves.push_back({temp.path + _("/") + name, target + _("/") + name});
  }
  if (!download(files, progress)) return false;
  if (!wxDirExists(target)) wxFileName::Mkdir(target, wxS_DIR_DEFAULT, wxPATH_MKDIR_FULL);
  for (auto const& move : moves) {
    if (!rename_file_or_dir(move.first, move.second)) throw Error(_ERROR_1_("cannot create file", move.second));
  }
  return true;
}

bool GitHubPack::downloadFiles(const vector<String>& paths, const String& target, const DownloadProgressCallback& progress) {
  DownloadDirectory temp;
  vector<Download> files;
  for (auto const& path : paths) {
    files.push_back({fileUrl(path), temp.path + _("/") + path.AfterLast(_('/')), -1});
  }
  if (!download(files, progress)) return false;
  if (!wxDirExists(target)) wxFileName::Mkdir(target, wxS_DIR_DEFAULT, wxPATH_MKDIR_FULL);
  for (auto const& file : files) {
    String to = target + _("/") + file.target.AfterLast(_('/'));
    if (!rename_file_or_dir(file.target, to)) throw Error(_ERROR_1_("cannot create file", to));
  }
  return true;
}

// ----------------------------------------------------------------------------- : Downloading

bool GitHubPack::download(const vector<Download>& files, const DownloadProgressCallback& progress) {
  if (files.empty()) return true;
  long long total = 0, received = 0;
  for (auto const& file : files) {
    total = file.size < 0 || total < 0 ? -1 : total + file.size;
  }
  if (progress && !progress(0, total)) return false;

  struct Active {
    size_t       file;
    int          attempt;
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
    if (state == wxWebRequest::State_Completed && save(file, ev.GetResponse())) {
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

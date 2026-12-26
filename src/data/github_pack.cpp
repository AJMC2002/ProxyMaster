//+----------------------------------------------------------------------------+
//| Description:  Magic Set Editor - Program to make card games                |
//| Copyright:    (C) Twan van Laarhoven and the other MSE developers          |
//| License:      GNU General Public License 2 or later (see file COPYING)     |
//+----------------------------------------------------------------------------+

// ----------------------------------------------------------------------------- : Includes

#include <util/prec.hpp>
#include <data/github_pack.hpp>
#include <data/font.hpp>
#include <util/download.hpp>
#include <util/error.hpp>
#include <util/file_utils.hpp>
#include <util/io/package_manager.hpp>
#include <util/version.hpp>
#include <wx/filename.h>
#include <wx/stdpaths.h>
#include <wx/webrequest.h>
#include <boost/json.hpp>
#include <regex>

// ----------------------------------------------------------------------------- : Utility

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

// ----------------------------------------------------------------------------- : File sizes

map<String, long long> github_file_sizes(const String& raw_url) {
  map<String, long long> sizes;
  // https://raw.githubusercontent.com/OWNER/REPOSITORY/refs/heads/BRANCH/FILE
  static const std::regex pattern("https://raw\\.githubusercontent\\.com/([^/]+/[^/]+)/refs/heads/([^/]+)/[^/]+");
  std::smatch match;
  std::string url = raw_url.utf8_string();
  if (!std::regex_match(url, match, pattern)) return sizes;
  try {
    String api_url = String::FromUTF8("https://api.github.com/repos/" + match[1].str() + "/git/trees/" + match[2].str());
    wxWebSessionSync session = new_web_session();
    wxWebRequestSync request = session.CreateRequest(api_url);
    if (!request.IsOk()) return sizes;
    request.SetHeader(_("User-Agent"), _("ProxyMaster/") + app_version.toString());
    if (!request.Execute() || request.GetResponse().GetStatus() != 200) return sizes;
    boost::json::value list = boost::json::parse(request.GetResponse().AsString().utf8_string());
    for (auto const& item : list.at("tree").as_array()) {
      if (item.at("type").as_string() != "blob") continue;
      auto const& path = item.at("path").as_string();
      sizes[String::FromUTF8(path.data(), path.size())] = item.at("size").to_number<long long>();
    }
  } catch (const std::exception&) {
    sizes.clear(); // they are only shown to the user, everything works without them
  }
  return sizes;
}

// ----------------------------------------------------------------------------- : References

void find_package_references(const std::string& contents, set<String>& references) {
  static const std::regex reference("(?:^[ \\t]*(?:package|depends on):[ \\t]*|/)([A-Za-z0-9_-]+\\.mse-[a-z-]+)");
  static const std::regex game("game:[ \\t]*([A-Za-z0-9_-]+)[ \\t\\r]*");
  std::istringstream stream(contents);
  std::string line;
  while (std::getline(stream, line)) {
    std::smatch match;
    if (line.compare(0, 5, "game:") == 0 && std::regex_match(line, match, game)) {
      references.insert(String::FromUTF8(match[1].str()) + _(".mse-game"));
    }
    if (line.find(".mse-") == std::string::npos) continue; // regular expressions are slow
    for (std::sregex_iterator it(line.begin(), line.end(), reference), end; it != end; ++it) {
      references.insert(String::FromUTF8((*it)[1].str()));
    }
  }
}

// ----------------------------------------------------------------------------- : GitHubPack

String GitHubPack::fileUrl(const String& path) const {
  return _("https://raw.githubusercontent.com/") + repository + _("/") + revision + _("/") + percent_encode(path);
}

bool GitHubPack::loadFileList(const DownloadProgressCallback& progress) {
  directories.clear();
  DownloadDirectory temp;
  String filename = temp.path + _("/files.json");
  String url = _("https://api.github.com/repos/") + repository + _("/git/trees/HEAD?recursive=1");
  if (!download_files({{url, filename, -1}}, progress)) return false;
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

bool GitHubPack::installPackages(const vector<String>& names, const DownloadProgressCallback& progress, bool replace) {
  String data_dir = wxStandardPaths::Get().GetUserDataDir() + _("/data");
  DownloadDirectory temp;
  // Find out what is needed, by looking at the main file of the packages
  set<String> seen;
  vector<String> todo = names, needed;
  while (!todo.empty()) {
    vector<Download> main_files;
    FOR_EACH(name, todo) {
      if (!seen.insert(name).second) continue;
      Version version;
      if (!replace && package_manager.installedVersion(name, version)) continue;
      if (directories.find(_("data/") + name) == directories.end()) {
        throw PackageNotFoundError(_ERROR_1_("package not found", name), name);
      }
      needed.push_back(name);
      String main_file = name.substr(name.rfind(_(".mse-")) + 5);
      main_files.push_back({fileUrl(_("data/") + name + _("/") + main_file), temp.path + _("/") + name + _(".main"), -1});
    }
    todo.clear();
    if (!download_files(main_files, [&](long long, long long) { return !progress || progress(0, -1); })) return false;
    for (auto const& file : main_files) {
      set<String> references;
      find_package_references(read_whole_file(file.target), references);
      FOR_EACH_CONST(name, references) {
        // Old packages sometimes refer to things that no longer exist, they work without those
        if (directories.find(_("data/") + name) != directories.end()) todo.push_back(name);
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
  if (!download_files(files, progress)) return false;
  // Everything is complete, now move it into place
  if (!wxDirExists(data_dir)) wxFileName::Mkdir(data_dir, wxS_DIR_DEFAULT, wxPATH_MKDIR_FULL);
  String old_dir = temp.path + _("/old");
  if (replace) wxFileName::Mkdir(old_dir, wxS_DIR_DEFAULT, wxPATH_MKDIR_FULL);
  vector<String> installed;
  FOR_EACH(name, needed) {
    String target = data_dir + _("/") + name, old = old_dir + _("/") + name;
    bool ok = !(wxDirExists(target) || wxFileExists(target)) || rename_file_or_dir(target, old);
    if (ok) {
      installed.push_back(name);
      ok = rename_file_or_dir(temp.path + _("/data/") + name, target);
    }
    if (!ok) {
      // Don't leave packages behind without the packages they depend on, and put the old ones back
      FOR_EACH(n, installed) {
        remove_file_or_dir(data_dir + _("/") + n);
        if (wxDirExists(old_dir + _("/") + n) || wxFileExists(old_dir + _("/") + n)) rename_file_or_dir(old_dir + _("/") + n, data_dir + _("/") + n);
        package_manager.evictFromCache(n);
      }
      throw Error(_ERROR_1_("cannot create file", target));
    }
    package_manager.evictFromCache(name);
  }
  // Keep the files that are meant for changes by the user
  FOR_EACH(name, installed) {
    if (!wxDirExists(old_dir + _("/") + name)) continue;
    PackagedP package = package_manager.openAny(name, true);
    move_ignored_files(old_dir + _("/") + name, data_dir + _("/") + name, package->read_only_files);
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
  if (!download_files(files, progress)) return false;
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
  if (!download_files(files, progress)) return false;
  if (!wxDirExists(target)) wxFileName::Mkdir(target, wxS_DIR_DEFAULT, wxPATH_MKDIR_FULL);
  for (auto const& file : files) {
    String to = target + _("/") + file.target.AfterLast(_('/'));
    if (!rename_file_or_dir(file.target, to)) throw Error(_ERROR_1_("cannot create file", to));
  }
  return true;
}

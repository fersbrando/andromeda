#include "app/util.h"

#include <ctime>
#include <fstream>
#include <spawn.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <thread>

#include "include/cef_devtools_message_observer.h"
#include "include/cef_parser.h"
#include "include/cef_path_util.h"

extern char** environ;

namespace andromeda {

std::string Json(CefRefPtr<CefDictionaryValue> d) {
  CefRefPtr<CefValue> v = CefValue::Create();
  v->SetDictionary(d);
  return CefWriteJSON(v, JSON_WRITER_DEFAULT).ToString();
}

std::string JsonList(CefRefPtr<CefListValue> l) {
  CefRefPtr<CefValue> v = CefValue::Create();
  v->SetList(l);
  return CefWriteJSON(v, JSON_WRITER_DEFAULT).ToString();
}

std::string JsonString(const std::string& s) {
  CefRefPtr<CefValue> v = CefValue::Create();
  v->SetString(s);
  return CefWriteJSON(v, JSON_WRITER_DEFAULT).ToString();
}

std::string ReadUiFile(const std::string& rel) {
  CefString exe_dir;
  CefGetPath(PK_DIR_EXE, exe_dir);
  std::ifstream in(exe_dir.ToString() + "/ui/" + rel, std::ios::binary);
  return std::string((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
}

std::string UserDir(const char* kind, const char* fallback) {
  std::string dir;
  if (FILE* p = popen((std::string("xdg-user-dir ") + kind + " 2>/dev/null").c_str(), "r")) {
    char buf[1024] = {0};
    if (fgets(buf, sizeof(buf), p)) dir = buf;
    pclose(p);
  }
  while (!dir.empty() && (dir.back() == '\n' || dir.back() == '\r')) dir.pop_back();
  const char* home_env = std::getenv("HOME");
  const std::string home = home_env ? home_env : "/tmp";
  if (dir.empty() || dir == home || dir == home + "/") dir = home + "/" + fallback;
  return dir;
}

std::string Today() {
  char buf[16];
  std::time_t now = std::time(nullptr);
  std::strftime(buf, sizeof(buf), "%Y%m%d", std::localtime(&now));
  return buf;
}

std::string HostOf(const std::string& url) {
  CefURLParts parts;
  if (!CefParseURL(url, parts)) return "";
  return CefString(&parts.host).ToString();
}

std::string UrlEncode(const std::string& s) {
  static const char kHex[] = "0123456789ABCDEF";
  std::string out;
  for (unsigned char c : s) {
    if (isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~') out += static_cast<char>(c);
    else if (c == ' ') out += '+';
    else { out += '%'; out += kHex[c >> 4]; out += kHex[c & 15]; }
  }
  return out;
}

bool WritePrivateFile(const std::string& path, const std::string& data) {
  std::ofstream out(path, std::ios::binary | std::ios::trunc);
  if (!out) return false;
  out << data;
  out.close();
  chmod(path.c_str(), 0600);
  return static_cast<bool>(out);
}

void OpenWithSystem(const std::string& path) {
  pid_t pid;
  char* argv[] = {const_cast<char*>("xdg-open"), const_cast<char*>(path.c_str()), nullptr};
  if (posix_spawnp(&pid, "xdg-open", nullptr, nullptr, argv, environ) == 0)
    std::thread([pid] { int st; waitpid(pid, &st, 0); }).detach();  // sin zombis
}

void FileDialog::OnFileDialogDismissed(const std::vector<CefString>& paths) {
  std::string p = paths.empty() ? "" : paths[0].ToString();
  if (!p.empty() && !ext_.empty()) {
    auto ends = [&](const std::string& s) {
      return p.size() >= s.size() && p.compare(p.size() - s.size(), s.size(), s) == 0;
    };
    while (ends(ext_ + ext_)) p.resize(p.size() - ext_.size());
    if (!ends(ext_)) p += ext_;
  }
  fn_(p);
}

namespace {

class DevToolsObserver : public CefDevToolsMessageObserver {
 public:
  DevToolsObserver(int id, DevToolsFn fn) : id_(id), fn_(std::move(fn)) {}
  void set_registration(CefRefPtr<CefRegistration> r) { registration_ = r; }
  void OnDevToolsMethodResult(CefRefPtr<CefBrowser>, int message_id, bool success,
                              const void* result, size_t result_size) override {
    if (message_id != id_ || !fn_) return;
    CefRefPtr<CefDictionaryValue> d;
    if (result) {
      CefRefPtr<CefValue> v = CefParseJSON(result, result_size, JSON_PARSER_RFC);
      if (v && v->GetType() == VTYPE_DICTIONARY) d = v->GetDictionary();
    }
    DevToolsFn fn = std::move(fn_);
    fn_ = nullptr;
    fn(success, d ? d : CefDictionaryValue::Create());
    registration_ = nullptr;  // libera el observador
  }

 private:
  int id_;
  DevToolsFn fn_;
  CefRefPtr<CefRegistration> registration_;
  IMPLEMENT_REFCOUNTING(DevToolsObserver);
};

}  // namespace

void DevToolsCall(CefRefPtr<CefBrowser> browser, const std::string& method,
                  CefRefPtr<CefDictionaryValue> params, DevToolsFn fn) {
  static int next_id = 50000;
  if (!browser) { fn(false, CefDictionaryValue::Create()); return; }
  const int id = ++next_id;
  CefRefPtr<DevToolsObserver> obs = new DevToolsObserver(id, std::move(fn));
  obs->set_registration(browser->GetHost()->AddDevToolsMessageObserver(obs));
  browser->GetHost()->ExecuteDevToolsMethod(id, method, params);
}

}  // namespace andromeda

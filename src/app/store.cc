#include "app/store.h"

#include <openssl/evp.h>
#include <openssl/rand.h>
#include <sys/stat.h>

#include <algorithm>
#include <chrono>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <map>
#include <sstream>

#include "include/cef_parser.h"

#include "app/settings.h"

namespace andromeda {

namespace {

double NowMs() {
  using namespace std::chrono;
  return static_cast<double>(
      duration_cast<milliseconds>(system_clock::now().time_since_epoch()).count());
}

std::string HistoryPath() { return Settings::ProfileDir() + "/history.jsonl"; }
std::string BookmarksPath() { return Settings::DataDir() + "/bookmarks.json"; }
std::string PasswordsPath() { return Settings::DataDir() + "/passwords.json"; }
std::string KeyPath() { return Settings::DataDir() + "/.key"; }
std::string ShotsPath() { return Settings::DataDir() + "/screenshots.json"; }

std::string ReadFile(const std::string& path) {
  std::ifstream in(path, std::ios::binary);
  std::stringstream ss;
  ss << in.rdbuf();
  return ss.str();
}

// Escritura atómica (archivo temporal + rename), con permisos opcionales.
void WriteFile(const std::string& path, const std::string& data, bool priv = false) {
  std::error_code ec;
  std::filesystem::create_directories(std::filesystem::path(path).parent_path(), ec);
  const std::string tmp = path + ".tmp";
  {
    std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
    out << data;
  }
  if (priv) chmod(tmp.c_str(), 0600);
  std::filesystem::rename(tmp, path, ec);
}

std::string ToJson(CefRefPtr<CefListValue> list) {
  CefRefPtr<CefValue> v = CefValue::Create();
  v->SetList(list);
  return CefWriteJSON(v, JSON_WRITER_PRETTY_PRINT).ToString();
}

CefRefPtr<CefListValue> ParseList(const std::string& json) {
  CefRefPtr<CefValue> v = CefParseJSON(json, JSON_PARSER_RFC);
  if (v && v->GetType() == VTYPE_LIST) return v->GetList();
  return CefListValue::Create();
}

std::string Lower(std::string s) {
  std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return std::tolower(c); });
  return s;
}

}  // namespace

Store& Store::Get() {
  static Store instance;
  return instance;
}

void Store::Load() {
  // Historial: una línea JSON por visita.
  history_.clear();
  std::ifstream in(HistoryPath());
  std::string line;
  while (std::getline(in, line)) {
    CefRefPtr<CefValue> v = CefParseJSON(line, JSON_PARSER_RFC);
    if (!v || v->GetType() != VTYPE_DICTIONARY) continue;
    auto d = v->GetDictionary();
    history_.push_back({d->GetString("url"), d->GetString("title"), d->GetDouble("time")});
  }

  bookmarks_.clear();
  auto bl = ParseList(ReadFile(BookmarksPath()));
  for (size_t i = 0; i < bl->GetSize(); ++i) {
    auto d = bl->GetDictionary(i);
    if (d) bookmarks_.push_back({d->GetString("url"), d->GetString("title"), d->GetDouble("added")});
  }

  passwords_.clear();
  auto pl = ParseList(ReadFile(PasswordsPath()));
  for (size_t i = 0; i < pl->GetSize(); ++i) {
    auto d = pl->GetDictionary(i);
    if (!d) continue;
    Password p;
    p.id = next_password_id_++;
    p.origin = d->GetString("origin");
    p.url = d->HasKey("url") ? d->GetString("url").ToString() : p.origin;
    p.user = d->GetString("user");
    p.secret = d->GetString("secret");
    p.created = d->GetDouble("created");
    p.updated = d->HasKey("updated") ? d->GetDouble("updated") : p.created;
    p.last_used = d->HasKey("last_used") ? d->GetDouble("last_used") : 0;
    if (auto h = d->GetList("history")) {
      for (size_t j = 0; j < h->GetSize(); ++j) {
        auto e = h->GetDictionary(j);
        if (e) p.history.push_back({e->GetDouble("time"), e->GetString("action"),
                                    e->GetString("previous")});
      }
    }
    if (p.history.empty()) p.history.push_back({p.created, "creada", ""});
    passwords_.push_back(p);
  }
  shots_.clear();
  auto sl = ParseList(ReadFile(ShotsPath()));
  for (size_t i = 0; i < sl->GetSize(); ++i) {
    auto d = sl->GetDictionary(i);
    if (!d) continue;
    shots_.push_back({d->GetString("file"), d->GetString("url"), d->GetString("title"),
                      d->GetString("mode"), d->GetDouble("time"), d->GetInt("width"),
                      d->GetInt("height")});
  }
}

// --- Historial ---------------------------------------------------------------

void Store::AddVisit(const std::string& url, const std::string& title) {
  if (!Settings::Get().GetBool("save_history")) return;
  Visit v{url, title, NowMs()};
  history_.push_back(v);
  CefRefPtr<CefDictionaryValue> d = CefDictionaryValue::Create();
  d->SetString("url", v.url);
  d->SetString("title", v.title);
  d->SetDouble("time", v.time);
  CefRefPtr<CefValue> val = CefValue::Create();
  val->SetDictionary(d);
  std::error_code ec;
  std::filesystem::create_directories(Settings::ProfileDir(), ec);
  std::ofstream out(HistoryPath(), std::ios::app);
  out << CefWriteJSON(val, JSON_WRITER_DEFAULT).ToString() << "\n";
}

void Store::UpdateTitle(const std::string& url, const std::string& title) {
  // Solo la última visita a esa URL (el título llega después de cargar).
  for (auto it = history_.rbegin(); it != history_.rend(); ++it) {
    if (it->url == url) {
      if (it->title != title) {
        it->title = title;
        RewriteHistory();
      }
      return;
    }
  }
}

void Store::RewriteHistory() {
  std::string data;
  for (const auto& v : history_) {
    CefRefPtr<CefDictionaryValue> d = CefDictionaryValue::Create();
    d->SetString("url", v.url);
    d->SetString("title", v.title);
    d->SetDouble("time", v.time);
    CefRefPtr<CefValue> val = CefValue::Create();
    val->SetDictionary(d);
    data += CefWriteJSON(val, JSON_WRITER_DEFAULT).ToString() + "\n";
  }
  WriteFile(HistoryPath(), data);
}

CefRefPtr<CefListValue> Store::History(const std::string& query, int limit) {
  CefRefPtr<CefListValue> list = CefListValue::Create();
  const std::string q = Lower(query);
  size_t n = 0;
  for (auto it = history_.rbegin(); it != history_.rend() && (limit <= 0 || n < size_t(limit)); ++it) {
    if (!q.empty() && Lower(it->url).find(q) == std::string::npos &&
        Lower(it->title).find(q) == std::string::npos)
      continue;
    CefRefPtr<CefDictionaryValue> d = CefDictionaryValue::Create();
    d->SetString("url", it->url);
    d->SetString("title", it->title);
    d->SetDouble("time", it->time);
    list->SetDictionary(n++, d);
  }
  return list;
}

CefRefPtr<CefListValue> Store::TopSites(int limit) {
  struct Agg { int count = 0; std::string title; double last = 0; };
  std::map<std::string, Agg> agg;
  for (const auto& v : history_) {
    auto& a = agg[v.url];
    a.count++;
    if (v.time >= a.last) {
      a.last = v.time;
      if (!v.title.empty()) a.title = v.title;
    }
  }
  std::vector<std::pair<std::string, Agg>> sorted(agg.begin(), agg.end());
  std::sort(sorted.begin(), sorted.end(), [](const auto& a, const auto& b) {
    return a.second.count != b.second.count ? a.second.count > b.second.count
                                            : a.second.last > b.second.last;
  });
  CefRefPtr<CefListValue> list = CefListValue::Create();
  for (size_t i = 0; i < sorted.size() && int(i) < limit; ++i) {
    CefRefPtr<CefDictionaryValue> d = CefDictionaryValue::Create();
    d->SetString("url", sorted[i].first);
    d->SetString("title", sorted[i].second.title);
    d->SetInt("visits", sorted[i].second.count);
    list->SetDictionary(i, d);
  }
  return list;
}

void Store::RemoveVisit(double time) {
  history_.erase(std::remove_if(history_.begin(), history_.end(),
                                [time](const Visit& v) { return v.time == time; }),
                 history_.end());
  RewriteHistory();
}

void Store::ClearHistory() {
  history_.clear();
  std::error_code ec;
  std::filesystem::remove(HistoryPath(), ec);
}

// --- Favoritos ---------------------------------------------------------------

bool Store::IsBookmarked(const std::string& url) {
  return std::any_of(bookmarks_.begin(), bookmarks_.end(),
                     [&](const Bookmark& b) { return b.url == url; });
}

bool Store::ToggleBookmark(const std::string& url, const std::string& title) {
  if (IsBookmarked(url)) {
    RemoveBookmark(url);
    return false;
  }
  AddBookmark(url, title);
  return true;
}

void Store::AddBookmark(const std::string& url, const std::string& title) {
  if (url.empty() || IsBookmarked(url)) return;
  bookmarks_.push_back({url, title.empty() ? url : title, NowMs()});
  SaveBookmarks();
}

void Store::RemoveBookmark(const std::string& url) {
  bookmarks_.erase(std::remove_if(bookmarks_.begin(), bookmarks_.end(),
                                  [&](const Bookmark& b) { return b.url == url; }),
                   bookmarks_.end());
  SaveBookmarks();
}

CefRefPtr<CefListValue> Store::Bookmarks() {
  CefRefPtr<CefListValue> list = CefListValue::Create();
  for (size_t i = 0; i < bookmarks_.size(); ++i) {
    CefRefPtr<CefDictionaryValue> d = CefDictionaryValue::Create();
    d->SetString("url", bookmarks_[i].url);
    d->SetString("title", bookmarks_[i].title);
    d->SetDouble("added", bookmarks_[i].added);
    list->SetDictionary(i, d);
  }
  return list;
}

void Store::SaveBookmarks() { WriteFile(BookmarksPath(), ToJson(Bookmarks())); }

// --- Contraseñas -------------------------------------------------------------

bool Store::EnsureKey() {
  if (key_.size() == 32) return true;
  std::string k = ReadFile(KeyPath());
  if (k.size() != 32) {
    k.resize(32);
    if (RAND_bytes(reinterpret_cast<unsigned char*>(&k[0]), 32) != 1) return false;
    WriteFile(KeyPath(), k, /*priv=*/true);
  }
  key_ = k;
  return true;
}

std::string Store::Encrypt(const std::string& plain) {
  if (!EnsureKey()) return "";
  unsigned char iv[12], tag[16];
  RAND_bytes(iv, sizeof(iv));
  std::string out(plain.size(), '\0');
  int len = 0, total = 0;
  EVP_CIPHER_CTX* ctx = EVP_CIPHER_CTX_new();
  EVP_EncryptInit_ex(ctx, EVP_aes_256_gcm(), nullptr,
                     reinterpret_cast<const unsigned char*>(key_.data()), iv);
  EVP_EncryptUpdate(ctx, reinterpret_cast<unsigned char*>(&out[0]), &len,
                    reinterpret_cast<const unsigned char*>(plain.data()),
                    static_cast<int>(plain.size()));
  total = len;
  EVP_EncryptFinal_ex(ctx, reinterpret_cast<unsigned char*>(&out[0]) + total, &len);
  EVP_CIPHER_CTX_ctrl(ctx, EVP_CTRL_GCM_GET_TAG, sizeof(tag), tag);
  EVP_CIPHER_CTX_free(ctx);
  std::string blob(reinterpret_cast<char*>(iv), sizeof(iv));
  blob.append(reinterpret_cast<char*>(tag), sizeof(tag));
  blob += out;
  return CefBase64Encode(blob.data(), blob.size()).ToString();
}

std::string Store::Decrypt(const std::string& secret) {
  if (!EnsureKey()) return "";
  CefRefPtr<CefBinaryValue> bin = CefBase64Decode(secret);
  if (!bin || bin->GetSize() < 28) return "";
  std::string blob(bin->GetSize(), '\0');
  bin->GetData(&blob[0], blob.size(), 0);
  const unsigned char* iv = reinterpret_cast<const unsigned char*>(blob.data());
  unsigned char tag[16];
  std::copy(blob.begin() + 12, blob.begin() + 28, tag);
  const std::string cipher = blob.substr(28);
  std::string out(cipher.size(), '\0');
  int len = 0;
  EVP_CIPHER_CTX* ctx = EVP_CIPHER_CTX_new();
  EVP_DecryptInit_ex(ctx, EVP_aes_256_gcm(), nullptr,
                     reinterpret_cast<const unsigned char*>(key_.data()), iv);
  EVP_DecryptUpdate(ctx, reinterpret_cast<unsigned char*>(&out[0]), &len,
                    reinterpret_cast<const unsigned char*>(cipher.data()),
                    static_cast<int>(cipher.size()));
  EVP_CIPHER_CTX_ctrl(ctx, EVP_CTRL_GCM_SET_TAG, sizeof(tag), tag);
  const int ok = EVP_DecryptFinal_ex(ctx, reinterpret_cast<unsigned char*>(&out[0]) + len, &len);
  EVP_CIPHER_CTX_free(ctx);
  return ok > 0 ? out : "";
}

std::string Store::OriginOf(const std::string& url) {
  CefURLParts parts;
  if (!CefParseURL(url, parts)) return "";
  std::string origin = CefString(&parts.origin).ToString();
  while (!origin.empty() && origin.back() == '/') origin.pop_back();
  return origin;
}

Store::Password* Store::FindPassword(int id) {
  for (auto& p : passwords_)
    if (p.id == id) return &p;
  return nullptr;
}

std::string Store::SavePassword(const std::string& url, const std::string& user,
                                const std::string& password, const std::string& action) {
  const std::string origin = OriginOf(url);
  if (origin.empty() || password.empty()) return "";
  const double now = NowMs();
  for (auto& p : passwords_) {
    if (p.origin != origin || p.user != user) continue;
    const std::string old = Decrypt(p.secret);
    if (old == password) return "";  // sin cambios
    const std::string secret = Encrypt(password);
    if (secret.empty()) return "";
    p.history.push_back({now, action.empty() ? "actualizada" : action, p.secret});
    p.secret = secret;
    p.updated = now;
    if (!url.empty() && url != origin) p.url = url;
    SavePasswords();
    return "actualizada";
  }
  const std::string secret = Encrypt(password);
  if (secret.empty()) return "";
  Password p;
  p.id = next_password_id_++;
  p.origin = origin;
  p.url = url.empty() ? origin : url;
  p.user = user;
  p.secret = secret;
  p.created = p.updated = now;
  p.last_used = 0;
  p.history.push_back({now, action.empty() ? "creada" : action, ""});
  passwords_.push_back(p);
  SavePasswords();
  return "creada";
}

bool Store::HasPassword(const std::string& origin, const std::string& user,
                        const std::string& password) {
  for (auto& p : passwords_)
    if (p.origin == origin && p.user == user) return Decrypt(p.secret) == password;
  return false;
}

CefRefPtr<CefListValue> Store::Passwords() {
  CefRefPtr<CefListValue> list = CefListValue::Create();
  for (size_t i = 0; i < passwords_.size(); ++i) {
    const Password& p = passwords_[i];
    CefRefPtr<CefDictionaryValue> d = CefDictionaryValue::Create();
    d->SetInt("id", p.id);
    d->SetString("origin", p.origin);
    d->SetString("url", p.url);
    d->SetString("user", p.user);
    d->SetDouble("created", p.created);
    d->SetDouble("updated", p.updated);
    d->SetDouble("last_used", p.last_used);
    d->SetInt("changes", static_cast<int>(p.history.size()));
    list->SetDictionary(i, d);
  }
  return list;
}

CefRefPtr<CefListValue> Store::UsersFor(const std::string& origin) {
  CefRefPtr<CefListValue> list = CefListValue::Create();
  size_t n = 0;
  for (const auto& p : passwords_) {
    if (p.origin != origin) continue;
    CefRefPtr<CefDictionaryValue> d = CefDictionaryValue::Create();
    d->SetInt("id", p.id);
    d->SetString("user", p.user);
    list->SetDictionary(n++, d);
  }
  return list;
}

bool Store::GetCredential(int id, Credential& out) {
  Password* p = FindPassword(id);
  if (!p) return false;
  out = {p->id, p->origin, p->url, p->user};
  return true;
}

std::string Store::RevealPassword(int id) {
  Password* p = FindPassword(id);
  return p ? Decrypt(p->secret) : "";
}

CefRefPtr<CefListValue> Store::PasswordHistory(int id) {
  CefRefPtr<CefListValue> list = CefListValue::Create();
  Password* p = FindPassword(id);
  if (!p) return list;
  for (size_t i = 0; i < p->history.size(); ++i) {
    CefRefPtr<CefDictionaryValue> d = CefDictionaryValue::Create();
    d->SetInt("index", static_cast<int>(i));
    d->SetDouble("time", p->history[i].time);
    d->SetString("action", p->history[i].action);
    d->SetBool("hasPrevious", !p->history[i].previous.empty());
    list->SetDictionary(i, d);
  }
  return list;
}

std::string Store::RevealPrevious(int id, int index) {
  Password* p = FindPassword(id);
  if (!p || index < 0 || index >= static_cast<int>(p->history.size())) return "";
  return Decrypt(p->history[index].previous);
}

bool Store::UpdatePassword(int id, const std::string& user, const std::string& password) {
  Password* p = FindPassword(id);
  if (!p || password.empty()) return false;
  const double now = NowMs();
  const std::string old = Decrypt(p->secret);
  bool changed = false;
  std::string prev;
  if (old != password) {
    const std::string secret = Encrypt(password);
    if (secret.empty()) return false;
    prev = p->secret;
    p->secret = secret;
    changed = true;
  }
  if (user != p->user) {
    p->user = user;
    changed = true;
  }
  if (!changed) return true;
  p->updated = now;
  p->history.push_back({now, "editada", prev});
  SavePasswords();
  return true;
}

void Store::MarkUsed(int id, const std::string& page_url) {
  if (Password* p = FindPassword(id)) {
    p->last_used = NowMs();
    if (!page_url.empty() && OriginOf(page_url) == p->origin) p->url = page_url;
    SavePasswords();
  }
}

void Store::RemovePassword(int id) {
  passwords_.erase(std::remove_if(passwords_.begin(), passwords_.end(),
                                  [id](const Password& p) { return p.id == id; }),
                   passwords_.end());
  SavePasswords();
}

void Store::SavePasswords() {
  CefRefPtr<CefListValue> list = CefListValue::Create();
  for (size_t i = 0; i < passwords_.size(); ++i) {
    const Password& p = passwords_[i];
    CefRefPtr<CefDictionaryValue> d = CefDictionaryValue::Create();
    d->SetString("origin", p.origin);
    d->SetString("url", p.url);
    d->SetString("user", p.user);
    d->SetString("secret", p.secret);
    d->SetDouble("created", p.created);
    d->SetDouble("updated", p.updated);
    d->SetDouble("last_used", p.last_used);
    CefRefPtr<CefListValue> h = CefListValue::Create();
    for (size_t j = 0; j < p.history.size(); ++j) {
      CefRefPtr<CefDictionaryValue> e = CefDictionaryValue::Create();
      e->SetDouble("time", p.history[j].time);
      e->SetString("action", p.history[j].action);
      if (!p.history[j].previous.empty()) e->SetString("previous", p.history[j].previous);
      h->SetDictionary(j, e);
    }
    d->SetList("history", h);
    list->SetDictionary(i, d);
  }
  WriteFile(PasswordsPath(), ToJson(list), /*priv=*/true);
}

// --- Exportar / importar -------------------------------------------------------

namespace {

std::string IsoTime(double ms) {
  if (ms <= 0) return "";
  std::time_t t = static_cast<std::time_t>(ms / 1000);
  char buf[32];
  std::strftime(buf, sizeof(buf), "%Y-%m-%dT%H:%M:%S", std::localtime(&t));
  return buf;
}

std::string CsvField(const std::string& v) {
  std::string out = "\"";
  for (char c : v) {
    if (c == '"') out += "\"\"";
    else out += c;
  }
  return out + "\"";
}

// CSV según RFC 4180: comillas dobles, comas y saltos de línea dentro de comillas.
std::vector<std::vector<std::string>> ParseCsv(const std::string& data) {
  std::vector<std::vector<std::string>> rows(1);
  std::string field;
  bool quoted = false;
  for (size_t i = 0; i < data.size(); ++i) {
    const char c = data[i];
    if (quoted) {
      if (c == '"' && i + 1 < data.size() && data[i + 1] == '"') { field += '"'; ++i; }
      else if (c == '"') quoted = false;
      else field += c;
    } else if (c == '"') {
      quoted = true;
    } else if (c == ',') {
      rows.back().push_back(field);
      field.clear();
    } else if (c == '\n' || c == '\r') {
      if (c == '\r' && i + 1 < data.size() && data[i + 1] == '\n') ++i;
      rows.back().push_back(field);
      field.clear();
      rows.emplace_back();
    } else {
      field += c;
    }
  }
  if (!field.empty() || !rows.back().empty()) rows.back().push_back(field);
  while (!rows.empty() && (rows.back().empty() ||
                           (rows.back().size() == 1 && rows.back()[0].empty())))
    rows.pop_back();
  return rows;
}

int FindColumn(const std::vector<std::string>& header, std::initializer_list<const char*> names) {
  for (size_t i = 0; i < header.size(); ++i) {
    std::string h = header[i];
    std::transform(h.begin(), h.end(), h.begin(), [](unsigned char c) { return std::tolower(c); });
    // Quita espacios y BOM.
    h.erase(std::remove_if(h.begin(), h.end(), [](unsigned char c) { return c == ' ' || c >= 0x80; }), h.end());
    for (const char* n : names)
      if (h == n) return static_cast<int>(i);
  }
  return -1;
}

}  // namespace

std::string Store::ExportPasswords(const std::string& format) {
  if (format == "csv") {
    // Columnas compatibles con Chrome (name,url,username,password,note) + fechas.
    std::string out = "name,url,username,password,note,created,updated\n";
    for (const auto& p : passwords_) {
      std::string host = p.origin.substr(p.origin.find("://") == std::string::npos ? 0 : p.origin.find("://") + 3);
      out += CsvField(host) + "," + CsvField(p.url) + "," + CsvField(p.user) + "," +
             CsvField(Decrypt(p.secret)) + "," + CsvField("") + "," + CsvField(IsoTime(p.created)) +
             "," + CsvField(IsoTime(p.updated)) + "\n";
    }
    return out;
  }
  CefRefPtr<CefDictionaryValue> root = CefDictionaryValue::Create();
  root->SetString("format", "andromeda-passwords");
  root->SetInt("version", 1);
  root->SetString("exported", IsoTime(NowMs()));
  CefRefPtr<CefListValue> entries = CefListValue::Create();
  for (size_t i = 0; i < passwords_.size(); ++i) {
    const Password& p = passwords_[i];
    CefRefPtr<CefDictionaryValue> d = CefDictionaryValue::Create();
    d->SetString("url", p.url);
    d->SetString("origin", p.origin);
    d->SetString("username", p.user);
    d->SetString("password", Decrypt(p.secret));
    d->SetString("created", IsoTime(p.created));
    d->SetString("updated", IsoTime(p.updated));
    d->SetString("last_used", IsoTime(p.last_used));
    CefRefPtr<CefListValue> h = CefListValue::Create();
    for (size_t j = 0; j < p.history.size(); ++j) {
      CefRefPtr<CefDictionaryValue> e = CefDictionaryValue::Create();
      e->SetString("time", IsoTime(p.history[j].time));
      e->SetString("action", p.history[j].action);
      h->SetDictionary(j, e);
    }
    d->SetList("history", h);
    entries->SetDictionary(i, d);
  }
  root->SetList("entries", entries);
  CefRefPtr<CefValue> v = CefValue::Create();
  v->SetDictionary(root);
  return CefWriteJSON(v, JSON_WRITER_PRETTY_PRINT).ToString();
}

CefRefPtr<CefDictionaryValue> Store::ImportPasswords(const std::string& data) {
  int added = 0, updated = 0, skipped = 0;
  auto import_one = [&](std::string url, const std::string& user, const std::string& pass) {
    if (url.find("://") == std::string::npos && !url.empty()) url = "https://" + url;
    const std::string r = pass.empty() ? "" : SavePassword(url, user, pass, "importada");
    if (r == "creada") ++added;
    else if (r == "actualizada") ++updated;
    else ++skipped;
  };

  size_t first = data.find_first_not_of(" \t\r\n\xEF\xBB\xBF");
  CefRefPtr<CefDictionaryValue> result = CefDictionaryValue::Create();
  if (first != std::string::npos && (data[first] == '[' || data[first] == '{')) {
    CefRefPtr<CefValue> v = CefParseJSON(data.substr(first), JSON_PARSER_RFC);
    CefRefPtr<CefListValue> list;
    if (v && v->GetType() == VTYPE_LIST) list = v->GetList();
    else if (v && v->GetType() == VTYPE_DICTIONARY) list = v->GetDictionary()->GetList("entries");
    if (!list) {
      result->SetString("error", "El archivo JSON no tiene el formato esperado.");
      return result;
    }
    for (size_t i = 0; i < list->GetSize(); ++i) {
      auto d = list->GetDictionary(i);
      if (!d) { ++skipped; continue; }
      auto get = [&](std::initializer_list<const char*> keys) {
        for (const char* k : keys)
          if (d->HasKey(k) && d->GetType(k) == VTYPE_STRING) return d->GetString(k).ToString();
        return std::string();
      };
      import_one(get({"url", "origin", "login_uri", "website"}),
                 get({"username", "user", "login", "login_username", "email"}),
                 get({"password", "pass", "login_password"}));
    }
  } else {
    auto rows = ParseCsv(data);
    if (rows.size() < 2) {
      result->SetString("error", "El archivo está vacío o no tiene encabezado.");
      return result;
    }
    const int cu = FindColumn(rows[0], {"url", "origin", "login_uri", "website", "sitio"});
    const int cn = FindColumn(rows[0], {"username", "user", "login", "login_username", "email", "usuario"});
    const int cp = FindColumn(rows[0], {"password", "pass", "login_password", "contraseña", "contrasena"});
    if (cu < 0 || cp < 0) {
      result->SetString("error", "Faltan las columnas url y password en el encabezado.");
      return result;
    }
    for (size_t i = 1; i < rows.size(); ++i) {
      const auto& r = rows[i];
      auto at = [&](int c) { return c >= 0 && c < static_cast<int>(r.size()) ? r[c] : std::string(); };
      import_one(at(cu), at(cn), at(cp));
    }
  }
  result->SetInt("added", added);
  result->SetInt("updated", updated);
  result->SetInt("skipped", skipped);
  return result;
}

CefRefPtr<CefListValue> Store::PasswordsForReport() {
  CefRefPtr<CefListValue> list = CefListValue::Create();
  for (size_t i = 0; i < passwords_.size(); ++i) {
    const Password& p = passwords_[i];
    CefRefPtr<CefDictionaryValue> d = CefDictionaryValue::Create();
    d->SetString("origin", p.origin);
    d->SetString("url", p.url);
    d->SetString("user", p.user);
    d->SetString("password", Decrypt(p.secret));
    d->SetDouble("created", p.created);
    d->SetDouble("updated", p.updated);
    d->SetDouble("last_used", p.last_used);
    d->SetInt("changes", static_cast<int>(p.history.size()));
    list->SetDictionary(i, d);
  }
  return list;
}

// --- Capturas de pantalla ----------------------------------------------------

std::string Store::ScreenshotsDir() {
  std::string dir;
  if (FILE* p = popen("xdg-user-dir PICTURES 2>/dev/null", "r")) {
    char buf[1024] = {0};
    if (fgets(buf, sizeof(buf), p)) dir = buf;
    pclose(p);
  }
  while (!dir.empty() && (dir.back() == '\n' || dir.back() == '\r')) dir.pop_back();
  const char* home_env = std::getenv("HOME");
  const std::string home = home_env ? home_env : "/tmp";
  // xdg-user-dir devuelve $HOME cuando la carpeta de imágenes no está definida.
  if (dir.empty() || dir == home || dir == home + "/") dir = home + "/Pictures";
  return dir + "/Andromeda";
}

void Store::AddScreenshot(const std::string& file, const std::string& url,
                          const std::string& title, const std::string& mode, int width,
                          int height) {
  shots_.push_back({file, url, title, mode, NowMs(), width, height});
  SaveShots();
}

void Store::SaveShots() {
  CefRefPtr<CefListValue> list = CefListValue::Create();
  for (size_t i = 0; i < shots_.size(); ++i) {
    CefRefPtr<CefDictionaryValue> d = CefDictionaryValue::Create();
    d->SetString("file", shots_[i].file);
    d->SetString("url", shots_[i].url);
    d->SetString("title", shots_[i].title);
    d->SetString("mode", shots_[i].mode);
    d->SetDouble("time", shots_[i].time);
    d->SetInt("width", shots_[i].width);
    d->SetInt("height", shots_[i].height);
    list->SetDictionary(i, d);
  }
  WriteFile(ShotsPath(), ToJson(list));
}

CefRefPtr<CefListValue> Store::Screenshots() {
  namespace fs = std::filesystem;
  const std::string dir = ScreenshotsDir();
  std::error_code ec;
  // Los que se borraron fuera del navegador salen del índice.
  const size_t before = shots_.size();
  shots_.erase(std::remove_if(shots_.begin(), shots_.end(),
                              [&](const Shot& s) { return !fs::is_regular_file(dir + "/" + s.file, ec); }),
               shots_.end());
  if (shots_.size() != before) SaveShots();

  std::vector<Shot> all = shots_;
  for (fs::directory_iterator it(dir, ec), end; !ec && it != end; it.increment(ec)) {
    const fs::path& f = it->path();
    if (f.extension() != ".png" || !it->is_regular_file(ec)) continue;
    const std::string name = f.filename().string();
    if (std::any_of(all.begin(), all.end(), [&](const Shot& s) { return s.file == name; })) continue;
    struct stat st;
    double t = 0;
    if (stat(f.c_str(), &st) == 0) t = static_cast<double>(st.st_mtime) * 1000;
    all.push_back({name, "", "", "", t, 0, 0});
  }
  std::sort(all.begin(), all.end(), [](const Shot& a, const Shot& b) { return a.time > b.time; });

  CefRefPtr<CefListValue> list = CefListValue::Create();
  for (size_t i = 0; i < all.size(); ++i) {
    CefRefPtr<CefDictionaryValue> d = CefDictionaryValue::Create();
    d->SetString("file", all[i].file);
    d->SetString("url", all[i].url);
    d->SetString("title", all[i].title);
    d->SetString("mode", all[i].mode);
    d->SetDouble("time", all[i].time);
    d->SetInt("width", all[i].width);
    d->SetInt("height", all[i].height);
    d->SetDouble("bytes", static_cast<double>(fs::file_size(dir + "/" + all[i].file, ec)));
    list->SetDictionary(i, d);
  }
  return list;
}

bool Store::RemoveScreenshot(const std::string& file) {
  // Solo nombres simples de PNG dentro de la carpeta de capturas.
  if (file.empty() || file.find('/') != std::string::npos || file.find("..") != std::string::npos ||
      file.size() < 5 || file.compare(file.size() - 4, 4, ".png") != 0)
    return false;
  std::error_code ec;
  std::filesystem::remove(ScreenshotsDir() + "/" + file, ec);
  shots_.erase(std::remove_if(shots_.begin(), shots_.end(),
                              [&](const Shot& s) { return s.file == file; }),
               shots_.end());
  SaveShots();
  return !ec;
}

// --- Favicons ----------------------------------------------------------------

namespace {
bool SafeHost(const std::string& h) {
  if (h.empty() || h.size() > 253) return false;
  for (char c : h)
    if (!(isalnum(static_cast<unsigned char>(c)) || c == '.' || c == '-' || c == '_')) return false;
  return h.find("..") == std::string::npos;
}
std::string FaviconPath(const std::string& host) {
  return Settings::ProfileDir() + "/favicons/" + host + ".png";
}
}  // namespace

void Store::SetFavicon(const std::string& host, const std::string& png) {
  if (!SafeHost(host) || png.empty()) return;
  {
    std::lock_guard<std::mutex> g(favicon_lock_);
    favicons_[host] = png;
    ++favicon_ver_[host];
  }
  if (Settings::Get().GetBool("save_history")) {
    std::error_code ec;
    std::filesystem::create_directories(Settings::ProfileDir() + "/favicons", ec);
    WriteFile(FaviconPath(host), png);
  }
}

std::string Store::Favicon(const std::string& host) {
  if (!SafeHost(host)) return "";
  std::lock_guard<std::mutex> g(favicon_lock_);
  auto it = favicons_.find(host);
  if (it != favicons_.end()) return it->second;
  std::string png = ReadFile(FaviconPath(host));
  if (!png.empty()) {
    favicons_[host] = png;
    favicon_ver_[host] = 1;
  }
  return png;
}

std::string Store::FaviconUrl(const std::string& host) {
  if (Favicon(host).empty()) return "";
  std::lock_guard<std::mutex> g(favicon_lock_);
  return "andromeda://favicon/" + host + "?v=" + std::to_string(favicon_ver_[host]);
}

}  // namespace andromeda

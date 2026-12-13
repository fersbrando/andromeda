#include "app/store.h"

#include <openssl/evp.h>
#include <openssl/rand.h>
#include <sys/stat.h>

#include <algorithm>
#include <chrono>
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
    passwords_.push_back({next_password_id_++, d->GetString("origin"), d->GetString("user"),
                          d->GetString("secret"), d->GetDouble("created")});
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

void Store::SavePassword(const std::string& origin, const std::string& user,
                         const std::string& password) {
  const std::string secret = Encrypt(password);
  if (secret.empty()) return;
  for (auto& p : passwords_) {
    if (p.origin == origin && p.user == user) {  // actualizar
      p.secret = secret;
      p.created = NowMs();
      SavePasswords();
      return;
    }
  }
  passwords_.push_back({next_password_id_++, origin, user, secret, NowMs()});
  SavePasswords();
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
    CefRefPtr<CefDictionaryValue> d = CefDictionaryValue::Create();
    d->SetInt("id", passwords_[i].id);
    d->SetString("origin", passwords_[i].origin);
    d->SetString("user", passwords_[i].user);
    d->SetDouble("created", passwords_[i].created);
    list->SetDictionary(i, d);
  }
  return list;
}

std::string Store::RevealPassword(int id) {
  for (auto& p : passwords_)
    if (p.id == id) return Decrypt(p.secret);
  return "";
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
    CefRefPtr<CefDictionaryValue> d = CefDictionaryValue::Create();
    d->SetString("origin", passwords_[i].origin);
    d->SetString("user", passwords_[i].user);
    d->SetString("secret", passwords_[i].secret);
    d->SetDouble("created", passwords_[i].created);
    list->SetDictionary(i, d);
  }
  WriteFile(PasswordsPath(), ToJson(list), /*priv=*/true);
}

}  // namespace andromeda

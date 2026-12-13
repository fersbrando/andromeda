#include "app/settings.h"

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <sstream>

#include "include/cef_parser.h"

namespace andromeda {

namespace {

std::string XdgDir(const char* env, const char* fallback) {
  const char* v = std::getenv(env);
  if (v && *v) return v;
  const char* home = std::getenv("HOME");
  return std::string(home ? home : "/tmp") + "/" + fallback;
}

}  // namespace

Settings& Settings::Get() {
  static Settings instance;
  return instance;
}

std::string Settings::ConfigDir() {
  return XdgDir("XDG_CONFIG_HOME", ".config") + "/andromeda";
}
std::string Settings::DataDir() {
  return XdgDir("XDG_DATA_HOME", ".local/share") + "/andromeda";
}
std::string Settings::ProfileDir() {
  return DataDir() + "/profile";
}

void Settings::ApplyDefaults() {
  // Valores iniciales = preset "estándar". La configuración inicial los ajusta.
  struct { const char* k; bool v; } bools[] = {
      {"setup_done", false},          {"save_history", true},
      {"save_cookies", true},         {"save_cache", true},
      {"save_passwords", true},       {"save_forms", true},
      {"save_downloads", true},       {"save_site_permissions", true},
      {"save_network_log", true},     {"clear_on_exit", false},
      {"block_third_party_cookies", true}, {"send_gpc", false},
      {"https_only", false},          {"webrtc_hide_ip", false},
      {"browser_error_pages", true},
  };
  for (auto& b : bools)
    if (!values_->HasKey(b.k)) values_->SetBool(b.k, b.v);
  if (!values_->HasKey("privacy_level"))
    values_->SetString("privacy_level", "estandar");
  if (!values_->HasKey("search_url"))
    values_->SetString("search_url", "https://duckduckgo.com/?q=%s");
}

void Settings::SyncAtomics() {
  send_gpc = values_->GetBool("send_gpc");
  https_only = values_->GetBool("https_only");
  browser_error_pages = values_->GetBool("browser_error_pages");
}

void Settings::Load() {
  std::lock_guard<std::mutex> g(lock_);
  values_ = CefDictionaryValue::Create();
  std::ifstream in(ConfigDir() + "/settings.json");
  if (in) {
    std::stringstream ss;
    ss << in.rdbuf();
    CefRefPtr<CefValue> v = CefParseJSON(ss.str(), JSON_PARSER_RFC);
    if (v && v->GetType() == VTYPE_DICTIONARY)
      values_ = v->GetDictionary()->Copy(false);
  }
  ApplyDefaults();
  SyncAtomics();
}

void Settings::Save() {
  std::string json;
  {
    std::lock_guard<std::mutex> g(lock_);
    CefRefPtr<CefValue> v = CefValue::Create();
    v->SetDictionary(values_->Copy(false));
    json = CefWriteJSON(v, JSON_WRITER_PRETTY_PRINT).ToString();
  }
  std::error_code ec;
  std::filesystem::create_directories(ConfigDir(), ec);
  const std::string path = ConfigDir() + "/settings.json";
  std::ofstream out(path + ".tmp", std::ios::trunc);
  out << json;
  out.close();
  std::filesystem::rename(path + ".tmp", path, ec);
}

CefRefPtr<CefDictionaryValue> Settings::ToDictionary() {
  std::lock_guard<std::mutex> g(lock_);
  return values_->Copy(false);
}

void Settings::Merge(CefRefPtr<CefDictionaryValue> in) {
  {
    std::lock_guard<std::mutex> g(lock_);
    CefDictionaryValue::KeyList keys;
    in->GetKeys(keys);
    for (const auto& k : keys) {
      // Solo se aceptan claves conocidas y del mismo tipo.
      if (!values_->HasKey(k) || values_->GetType(k) != in->GetType(k)) continue;
      values_->SetValue(k, in->GetValue(k)->Copy());
    }
    SyncAtomics();
  }
  Save();
}

bool Settings::GetBool(const std::string& key) {
  std::lock_guard<std::mutex> g(lock_);
  return values_->GetBool(key);
}

std::string Settings::GetString(const std::string& key) {
  std::lock_guard<std::mutex> g(lock_);
  return values_->GetString(key).ToString();
}

}  // namespace andromeda

// Andromeda — datos del usuario: historial, favoritos y contraseñas.
//
//  historial   -> <perfil>/history.jsonl   (se borra con "borrar todo al cerrar")
//  favoritos   -> <datos>/bookmarks.json
//  contraseñas -> <datos>/passwords.json   (AES-256-GCM; clave en <datos>/.key, 0600)
//  capturas    -> <Imágenes>/Andromeda/*.png + <datos>/screenshots.json
//
// Todas las funciones se llaman desde el hilo UI del navegador.
#pragma once

#include <cstdint>
#include <map>
#include <mutex>
#include <string>
#include <vector>

#include "include/cef_values.h"

namespace andromeda {

class Store {
 public:
  static Store& Get();
  void Load();

  // Historial
  void AddVisit(const std::string& url, const std::string& title);
  void UpdateTitle(const std::string& url, const std::string& title);
  CefRefPtr<CefListValue> History(const std::string& query, int limit);
  CefRefPtr<CefListValue> TopSites(int limit);
  void RemoveVisit(double time);
  void ClearHistory();

  // Favoritos
  bool IsBookmarked(const std::string& url);
  bool ToggleBookmark(const std::string& url, const std::string& title);  // true = agregado
  void AddBookmark(const std::string& url, const std::string& title);
  void RemoveBookmark(const std::string& url);
  CefRefPtr<CefListValue> Bookmarks();

  // Contraseñas (las listas nunca incluyen la contraseña en claro)
  struct Credential {
    int id = 0;
    std::string origin, url, user;
  };
  static std::string OriginOf(const std::string& url);
  // action: "creada", "actualizada", "editada" o "importada" (queda en el historial).
  // Devuelve "creada", "actualizada" o "" si no cambió nada.
  std::string SavePassword(const std::string& url, const std::string& user,
                           const std::string& password, const std::string& action = "");
  CefRefPtr<CefListValue> Passwords();
  CefRefPtr<CefListValue> UsersFor(const std::string& origin);
  bool GetCredential(int id, Credential& out);
  std::string RevealPassword(int id);
  CefRefPtr<CefListValue> PasswordHistory(int id);
  std::string RevealPrevious(int id, int index);
  bool UpdatePassword(int id, const std::string& user, const std::string& password);
  void MarkUsed(int id, const std::string& page_url = "");  // recuerda la página de login
  void RemovePassword(int id);
  bool HasPassword(const std::string& origin, const std::string& user,
                   const std::string& password);
  // Exportación e importación (contraseñas en claro: solo para archivos del usuario).
  std::string ExportPasswords(const std::string& format);  // "csv" o "json"
  CefRefPtr<CefDictionaryValue> ImportPasswords(const std::string& data);
  CefRefPtr<CefListValue> PasswordsForReport();

  // Capturas de pantalla: PNG en <Imágenes>/Andromeda e índice en <datos>/screenshots.json.
  static std::string ScreenshotsDir();
  void AddScreenshot(const std::string& file, const std::string& url, const std::string& title,
                     const std::string& mode, int width, int height);
  CefRefPtr<CefListValue> Screenshots();  // incluye PNG de la carpeta que no están en el índice
  bool RemoveScreenshot(const std::string& file);

  // Favicons por host (PNG). En memoria y, si se guarda el historial, en <perfil>/favicons.
  // Se pueden leer desde cualquier hilo (el esquema andromeda:// los sirve en el hilo IO).
  void SetFavicon(const std::string& host, const std::string& png);
  std::string Favicon(const std::string& host);
  std::string FaviconUrl(const std::string& host);  // "" si no hay

 private:
  struct Visit {
    std::string url, title;
    double time;  // ms desde epoch
  };
  struct Bookmark {
    std::string url, title;
    double added;
  };
  struct PasswordEvent {
    double time;
    std::string action;
    std::string previous;  // contraseña anterior cifrada (si cambió)
  };
  struct Password {
    int id;
    std::string origin, url, user, secret;  // secret = base64(iv|tag|cifrado)
    double created, updated, last_used;
    std::vector<PasswordEvent> history;
  };
  Password* FindPassword(int id);
  struct Shot {
    std::string file, url, title, mode;
    double time;
    int width, height;
  };
  std::vector<Shot> shots_;
  std::mutex favicon_lock_;
  std::map<std::string, std::string> favicons_;
  std::map<std::string, int> favicon_ver_;
  void SaveShots();

  Store() = default;
  void RewriteHistory();
  void SaveBookmarks();
  void SavePasswords();
  bool EnsureKey();
  std::string Encrypt(const std::string& plain);
  std::string Decrypt(const std::string& secret);

  std::vector<Visit> history_;
  std::vector<Bookmark> bookmarks_;
  std::vector<Password> passwords_;
  int next_password_id_ = 1;
  std::string key_;  // 32 bytes
};

}  // namespace andromeda

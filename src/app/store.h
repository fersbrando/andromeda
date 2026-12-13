// Andromeda — datos del usuario: historial, favoritos y contraseñas.
//
//  historial   -> <perfil>/history.jsonl   (se borra con "borrar todo al cerrar")
//  favoritos   -> <datos>/bookmarks.json
//  contraseñas -> <datos>/passwords.json   (AES-256-GCM; clave en <datos>/.key, 0600)
//
// Todas las funciones se llaman desde el hilo UI del navegador.
#pragma once

#include <cstdint>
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
  void SavePassword(const std::string& origin, const std::string& user,
                    const std::string& password);
  CefRefPtr<CefListValue> Passwords();
  std::string RevealPassword(int id);
  void RemovePassword(int id);
  bool HasPassword(const std::string& origin, const std::string& user,
                   const std::string& password);

 private:
  struct Visit {
    std::string url, title;
    double time;  // ms desde epoch
  };
  struct Bookmark {
    std::string url, title;
    double added;
  };
  struct Password {
    int id;
    std::string origin, user, secret;  // secret = base64(iv|tag|cifrado)
    double created;
  };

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

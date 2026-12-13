// Andromeda — configuración persistente del usuario.
// Se guarda en $XDG_CONFIG_HOME/andromeda/settings.json (por defecto ~/.config).
#pragma once

#include <atomic>
#include <mutex>
#include <string>

#include "include/cef_values.h"

namespace andromeda {

class Settings {
 public:
  static Settings& Get();

  // Carga desde disco (o valores por defecto). Llamar antes de CefInitialize.
  void Load();
  void Save();

  // Copia completa como diccionario (para las páginas internas).
  CefRefPtr<CefDictionaryValue> ToDictionary();
  // Mezcla los valores recibidos sobre los actuales y guarda.
  void Merge(CefRefPtr<CefDictionaryValue> values);

  bool GetBool(const std::string& key);
  std::string GetString(const std::string& key);

  // Copias atómicas para leer desde el hilo IO de CEF sin bloquear.
  std::atomic<bool> send_gpc{false};
  std::atomic<bool> https_only{false};
  std::atomic<bool> browser_error_pages{true};

  // Rutas de perfil.
  static std::string ConfigDir();  // ~/.config/andromeda
  static std::string DataDir();    // ~/.local/share/andromeda
  static std::string ProfileDir(); // ~/.local/share/andromeda/profile

 private:
  Settings() = default;
  void ApplyDefaults();
  void SyncAtomics();

  std::mutex lock_;
  CefRefPtr<CefDictionaryValue> values_;
};

}  // namespace andromeda

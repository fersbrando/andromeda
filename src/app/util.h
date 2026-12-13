// Andromeda — utilidades compartidas por los módulos del proceso del navegador.
#pragma once

#include <functional>
#include <string>
#include <vector>

#include "include/cef_browser.h"
#include "include/cef_values.h"

namespace andromeda {

std::string Json(CefRefPtr<CefDictionaryValue> d);
std::string JsonList(CefRefPtr<CefListValue> l);
std::string JsonString(const std::string& s);
// Archivo de <exe>/ui/ (interfaz y scripts que se inyectan).
std::string ReadUiFile(const std::string& rel);
// Carpetas del usuario (xdg-user-dir), con alternativa en $HOME.
std::string UserDir(const char* kind, const char* fallback);
std::string Today();       // 20261213
std::string HostOf(const std::string& url);
std::string UrlEncode(const std::string& s);
bool WritePrivateFile(const std::string& path, const std::string& data);  // 0600
void OpenWithSystem(const std::string& path);  // xdg-open, sin shell

// Diálogo de archivo del sistema → función con la ruta elegida ("" si se canceló).
// Con ext (".pdf", ".csv"...) la ruta termina siempre en esa extensión, una sola vez.
class FileDialog : public CefRunFileDialogCallback {
 public:
  explicit FileDialog(std::function<void(std::string)> fn, std::string ext = "")
      : fn_(std::move(fn)), ext_(std::move(ext)) {}
  void OnFileDialogDismissed(const std::vector<CefString>& paths) override;

 private:
  std::function<void(std::string)> fn_;
  std::string ext_;
  IMPLEMENT_REFCOUNTING(FileDialog);
};

class PdfDone : public CefPdfPrintCallback {
 public:
  explicit PdfDone(std::function<void(std::string, bool)> fn) : fn_(std::move(fn)) {}
  void OnPdfPrintFinished(const CefString& path, bool ok) override { fn_(path.ToString(), ok); }

 private:
  std::function<void(std::string, bool)> fn_;
  IMPLEMENT_REFCOUNTING(PdfDone);
};

// Llamada a un método del protocolo DevTools con respuesta asíncrona (hilo UI).
using DevToolsFn = std::function<void(bool ok, CefRefPtr<CefDictionaryValue> result)>;
void DevToolsCall(CefRefPtr<CefBrowser> browser, const std::string& method,
                  CefRefPtr<CefDictionaryValue> params, DevToolsFn fn);

}  // namespace andromeda

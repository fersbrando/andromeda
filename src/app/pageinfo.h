// Andromeda — información de la página (al estilo de Firefox), peso del sitio y
// ventana de herramientas de desarrollador.
#pragma once

#include <map>
#include <mutex>
#include <string>
#include <vector>

#include "include/cef_browser.h"
#include "include/cef_request.h"
#include "include/views/cef_browser_view.h"
#include "include/wrapper/cef_message_router.h"

namespace andromeda {

// Peso del sitio: bytes y solicitudes por tipo de recurso, por navegador.
// Se escribe desde el hilo IO y se lee desde el hilo UI.
class Weights {
 public:
  enum Cat { kHtml, kCss, kJs, kImg, kFont, kMedia, kXhr, kOther, kCount };
  static Weights& Get();
  static Cat CategoryFor(cef_resource_type_t type, const std::string& mime);
  static bool IsMediaType(cef_resource_type_t type);

  void StartPage(int id);  // nueva carga del documento principal
  void Add(int id, Cat cat, int64_t bytes, const std::string& url);
  void Blocked(int id);
  void Finished(int id);
  void SetNoMediaNext(int id, bool v);  // la próxima carga se hace sin multimedia
  bool NoMedia(int id);
  CefRefPtr<CefDictionaryValue> Stats(int id, bool with_resources);
  void Remove(int id);

 private:
  struct Resource {
    std::string url;
    int64_t bytes;
    Cat cat;
  };
  struct Page {
    double start = 0, end = 0;
    int requests = 0, blocked = 0;
    int64_t bytes[kCount] = {};
    int count[kCount] = {};
    bool no_media = false;
    std::vector<Resource> resources;
  };
  std::mutex lock_;
  std::map<int, Page> pages_;
  std::map<int, bool> next_no_media_;
};

// Abre la ventana "Información de la página" para una pestaña.
void OpenPageInfo(int tab_id, const std::string& section = "");
// Herramientas de desarrollador en una ventana propia (x, y: inspeccionar ese punto).
void OpenDevTools(CefRefPtr<CefBrowser> browser, int x = -1, int y = -1);
// Ventana para alojar la vista de DevTools creada por CEF (estilo Chrome).
CefRefPtr<CefBrowserViewDelegate> CreateDevToolsDelegate();
bool HostDevTools(CefRefPtr<CefBrowserView> view);

// Comandos pageinfo.* de andromeda://pageinfo. true si el comando era de este módulo.
bool HandlePageInfoQuery(const std::string& cmd, CefRefPtr<CefDictionaryValue> args,
                         CefRefPtr<CefMessageRouterBrowserSide::Callback> callback);

}  // namespace andromeda

// Andromeda — ventanas (splash y principales), pestañas y manejadores de CEF.
//
//  ┌──────────────────── CefWindow (principal) ─────────────────────┐
//  │ shell  : CefBrowserView con andromeda://shell (menú, pestañas, │
//  │          barra de direcciones, barras de buscar y de peso)     │
//  │ content: CefPanel (FillLayout) con un CefBrowserView por tab   │
//  └────────────────────────────────────────────────────────────────┘
//
// Puede haber varias ventanas principales. Las pestañas se mueven entre ventanas
// pasando su CefBrowserView de un panel a otro (el navegador sigue vivo).
#pragma once

#include <map>
#include <mutex>
#include <set>
#include <string>
#include <vector>

#include "include/cef_client.h"
#include "include/views/cef_browser_view.h"
#include "include/views/cef_panel.h"
#include "include/views/cef_window.h"
#include "include/wrapper/cef_message_router.h"

namespace andromeda {

constexpr char kVersion[] = "M31 alpha 0.2.0";
constexpr char kNewTabUrl[] = "andromeda://newtab/";
constexpr int kShellHeight = 82;
constexpr int kSplashWidth = 450;
constexpr int kSplashHeight = 700;

class Client;
class MainWindow;
class SplashWindow;

// Ventana auxiliar (información de la página, DevTools): se cierra con la última principal.
class AuxWindow : public virtual CefBaseRefCounted {
 public:
  virtual void CloseAux() = 0;
};

struct Tab {
  int id = 0;  // único en toda la aplicación (sirve para moverla entre ventanas)
  CefRefPtr<CefBrowserView> view;
  CefRefPtr<CefBrowser> browser;
  std::string url;    // URL mostrada en la barra de direcciones
  std::string title;
  std::string favicon;  // andromeda://favicon/<host>?v=N o vacío
  bool loading = false;
  bool can_back = false;
  bool can_forward = false;
  int zoom = 100;     // porcentaje
  bool closing = false;
};

// Controlador global (hilo UI).
class Browser {
 public:
  static Browser& Get();

  void Start();               // muestra el splash
  void OnSplashDone();        // cierra el splash y abre la primera ventana
  void Quit();                // cierra todas las ventanas

  CefRefPtr<Client> client() { return client_; }
  bool IsSplash(CefRefPtr<CefBrowser> b);

  // Ventanas principales
  MainWindow* main();  // la última ventana activa
  MainWindow* WindowFor(CefRefPtr<CefBrowser> b);
  MainWindow* WindowForBrowserId(int browser_id);
  Tab* FindTab(int tab_id, MainWindow** owner = nullptr);
  MainWindow* NewWindow(const std::string& url);
  // Abre una ventana nueva con una pestaña que se saca de otra ventana.
  void NewWindowWithTab(int tab_id, int screen_x, int screen_y);
  void OnWindowActivated(MainWindow* w);
  void OnWindowClosed(MainWindow* w);
  std::vector<MainWindow*> Windows();
  // Envía un comando a la interfaz de todas las ventanas.
  void Broadcast(const std::string& name, const std::string& json_data = "null");

  // Ventanas auxiliares (información de la página, DevTools): se mantienen vivas aquí.
  void AddAux(CefRefPtr<AuxWindow> w) { aux_.push_back(w); }
  void RemoveAux(AuxWindow* w);

  // Permisos para navegar a andromeda:// desde código del navegador
  // (las páginas web no pueden abrir páginas internas por su cuenta).
  void AllowInternalOnce(int browser_id);
  bool ConsumeInternalAllowance(int browser_id);
  // "Ver respuesta original del servidor" en las páginas de error HTTP.
  void AllowOriginalOnce(int browser_id);
  bool ConsumeOriginalAllowance(int browser_id);

  void ApplyPrivacyPreferences();
  void ClearBrowsingData(CefRefPtr<CefBrowser> any);

  // Conteo de navegadores vivos para salir cuando se cerraron todos.
  void OnBrowserCreated() { ++live_browsers_; }
  void OnBrowserDestroyed();

 private:
  Browser() = default;
  void MaybeQuit();
  int live_browsers_ = 0;
  bool all_closed_ = false;
  CefRefPtr<Client> client_;
  CefRefPtr<SplashWindow> splash_;
  std::vector<CefRefPtr<MainWindow>> windows_;
  MainWindow* last_active_ = nullptr;
  std::vector<CefRefPtr<AuxWindow>> aux_;
  std::mutex allow_lock_;
  std::set<int> allow_internal_;
  std::set<int> allow_original_;
};

// Ventana de inicio 450×700 con la animación de la galaxia.
class SplashWindow : public CefWindowDelegate, public CefBrowserViewDelegate {
 public:
  void Show();
  void Close();
  int browser_id() const { return browser_id_; }

  void OnWindowCreated(CefRefPtr<CefWindow> window) override;
  bool CanClose(CefRefPtr<CefWindow> window) override;
  bool IsFrameless(CefRefPtr<CefWindow>) override { return true; }
  bool CanResize(CefRefPtr<CefWindow>) override { return false; }
  bool CanMaximize(CefRefPtr<CefWindow>) override { return false; }
  CefSize GetPreferredSize(CefRefPtr<CefView>) override {
    return CefSize(kSplashWidth, kSplashHeight);
  }
  cef_runtime_style_t GetWindowRuntimeStyle() override { return CEF_RUNTIME_STYLE_ALLOY; }
  cef_runtime_style_t GetBrowserRuntimeStyle() override { return CEF_RUNTIME_STYLE_ALLOY; }
  void OnBrowserCreated(CefRefPtr<CefBrowserView>, CefRefPtr<CefBrowser> b) override {
    browser_id_ = b->GetIdentifier();
  }
  bool GetLinuxWindowProperties(CefRefPtr<CefWindow>, CefLinuxWindowProperties& p) override;

 private:
  CefRefPtr<CefWindow> window_;
  CefRefPtr<CefBrowserView> view_;
  int browser_id_ = -1;
  IMPLEMENT_REFCOUNTING(SplashWindow);
};

// Ventana principal con pestañas.
class MainWindow : public CefWindowDelegate, public CefBrowserViewDelegate {
 public:
  // first_url: pestaña inicial. adopt_tab: pestaña de otra ventana que se trae (>0).
  MainWindow(std::string first_url, int adopt_tab = 0, CefRect bounds = CefRect());
  void Show();
  int id() const { return id_; }

  // Pestañas
  int NewTab(const std::string& url, bool activate = true, int after_tab = -1);
  void CloseTab(int id);
  void SelectTab(int id);
  void SelectRelative(int delta);
  Tab* Active();
  Tab* FindTab(int id);
  Tab* FindByBrowser(CefRefPtr<CefBrowser> b);
  Tab* FindByBrowserId(int browser_id);
  int TabCount();
  bool IsShell(CefRefPtr<CefBrowser> b);
  bool OwnsBrowser(CefRefPtr<CefBrowser> b);
  // Mover pestañas: dentro de la ventana o entre ventanas.
  void MoveTab(int id, int index);
  bool DetachTab(int id, Tab& out);   // saca la pestaña sin cerrar el navegador
  void AttachTab(Tab tab, int index = -1);
  // Llamado desde DoClose: true si la pestaña se cierra sola (no la ventana).
  bool HandleTabDoClose(CefRefPtr<CefBrowser> b);
  void OnBrowserClosed(CefRefPtr<CefBrowser> b);

  // Navegación (sobre la pestaña activa)
  void Navigate(const std::string& url);
  void SetZoom(int percent);
  void ZoomStep(int dir);

  // Comunicación con la interfaz (shell)
  void OnShellReady() { shell_ready_ = true; PushState(); }
  void PushState();
  void SendCommand(const std::string& name, const std::string& json_data = "null");
  void SetShellHeight(int px);
  void SetTitle(const std::string& title);
  // Menú nativo (barra de menú o menú principal) en coordenadas de la interfaz.
  void ShowAppMenu(const std::string& name, int x, int y);
  CefRefPtr<CefWindow> window() { return window_; }
  CefRect ScreenBounds();
  void OnThemeColorsChanged(CefRefPtr<CefWindow> window, bool chrome_theme) override;
  void UpdateFavicon(const std::string& host, const std::string& url);

  // CefWindowDelegate
  void OnWindowCreated(CefRefPtr<CefWindow> window) override;
  void OnWindowDestroyed(CefRefPtr<CefWindow> window) override;
  void OnWindowActivationChanged(CefRefPtr<CefWindow> window, bool active) override;
  bool CanClose(CefRefPtr<CefWindow> window) override;
  CefSize GetPreferredSize(CefRefPtr<CefView> view) override;
  CefSize GetMinimumSize(CefRefPtr<CefView> view) override;
  cef_runtime_style_t GetWindowRuntimeStyle() override { return CEF_RUNTIME_STYLE_ALLOY; }
  bool GetLinuxWindowProperties(CefRefPtr<CefWindow>, CefLinuxWindowProperties& p) override;

  // CefBrowserViewDelegate
  cef_runtime_style_t GetBrowserRuntimeStyle() override { return CEF_RUNTIME_STYLE_ALLOY; }
  void OnBrowserCreated(CefRefPtr<CefBrowserView> view, CefRefPtr<CefBrowser> b) override;
  CefRefPtr<CefBrowserViewDelegate> GetDelegateForPopupBrowserView(
      CefRefPtr<CefBrowserView> browser_view, const CefBrowserSettings& settings,
      CefRefPtr<CefClient> client, bool is_devtools) override;
  bool OnPopupBrowserViewCreated(CefRefPtr<CefBrowserView> browser_view,
                                 CefRefPtr<CefBrowserView> popup_browser_view,
                                 bool is_devtools) override;

 private:
  int id_;
  std::string first_url_;
  int adopt_tab_ = 0;
  CefRect bounds_;
  CefRefPtr<CefWindow> window_;
  CefRefPtr<CefBrowserView> shell_;
  CefRefPtr<CefPanel> content_;
  std::vector<Tab> tabs_;
  int active_ = -1;
  int shell_height_ = kShellHeight;
  bool shell_ready_ = false;
  bool closing_window_ = false;
  IMPLEMENT_REFCOUNTING(MainWindow);
};

// Manejador único para todos los navegadores (splash, shell, pestañas y auxiliares).
class Client : public CefClient,
               public CefLifeSpanHandler,
               public CefLoadHandler,
               public CefDisplayHandler,
               public CefKeyboardHandler,
               public CefFindHandler,
               public CefContextMenuHandler,
               public CefDownloadHandler,
               public CefRequestHandler,
               public CefResourceRequestHandler,
               public CefMessageRouterBrowserSide::Handler {
 public:
  Client();

  CefRefPtr<CefLifeSpanHandler> GetLifeSpanHandler() override { return this; }
  CefRefPtr<CefLoadHandler> GetLoadHandler() override { return this; }
  CefRefPtr<CefDisplayHandler> GetDisplayHandler() override { return this; }
  CefRefPtr<CefKeyboardHandler> GetKeyboardHandler() override { return this; }
  CefRefPtr<CefFindHandler> GetFindHandler() override { return this; }
  CefRefPtr<CefContextMenuHandler> GetContextMenuHandler() override { return this; }
  CefRefPtr<CefDownloadHandler> GetDownloadHandler() override { return this; }
  CefRefPtr<CefRequestHandler> GetRequestHandler() override { return this; }
  bool OnProcessMessageReceived(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame> frame,
                                CefProcessId source,
                                CefRefPtr<CefProcessMessage> message) override;

  // CefLifeSpanHandler
  bool OnBeforePopup(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame> frame, int popup_id,
                     const CefString& target_url, const CefString& target_frame_name,
                     cef_window_open_disposition_t target_disposition, bool user_gesture,
                     const CefPopupFeatures& features, CefWindowInfo& window_info,
                     CefRefPtr<CefClient>& client, CefBrowserSettings& settings,
                     CefRefPtr<CefDictionaryValue>& extra_info,
                     bool* no_javascript_access) override;
  void OnAfterCreated(CefRefPtr<CefBrowser> browser) override;
  bool DoClose(CefRefPtr<CefBrowser> browser) override;
  void OnBeforeClose(CefRefPtr<CefBrowser> browser) override;

  // CefLoadHandler
  void OnLoadingStateChange(CefRefPtr<CefBrowser> browser, bool loading, bool can_back,
                            bool can_forward) override;
  void OnLoadError(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame> frame,
                   ErrorCode code, const CefString& text, const CefString& url) override;
  void OnLoadEnd(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame> frame,
                 int http_status) override;

  // CefDisplayHandler
  void OnAddressChange(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame> frame,
                       const CefString& url) override;
  void OnTitleChange(CefRefPtr<CefBrowser> browser, const CefString& title) override;
  void OnFaviconURLChange(CefRefPtr<CefBrowser> browser,
                          const std::vector<CefString>& icon_urls) override;
  bool OnConsoleMessage(CefRefPtr<CefBrowser> browser, cef_log_severity_t level,
                        const CefString& message, const CefString& source, int line) override;

  // CefKeyboardHandler
  bool OnPreKeyEvent(CefRefPtr<CefBrowser> browser, const CefKeyEvent& event,
                     CefEventHandle os_event, bool* is_keyboard_shortcut) override;

  // CefFindHandler
  void OnFindResult(CefRefPtr<CefBrowser> browser, int identifier, int count,
                    const CefRect& selection, int active, bool final_update) override;

  // CefContextMenuHandler (menú propio en español con el estilo de Andromeda)
  void OnBeforeContextMenu(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame> frame,
                           CefRefPtr<CefContextMenuParams> params,
                           CefRefPtr<CefMenuModel> model) override;
  bool OnContextMenuCommand(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame> frame,
                            CefRefPtr<CefContextMenuParams> params, int command_id,
                            EventFlags event_flags) override;

  // CefDownloadHandler: se pregunta dónde guardar.
  bool OnBeforeDownload(CefRefPtr<CefBrowser> browser, CefRefPtr<CefDownloadItem> item,
                        const CefString& suggested_name,
                        CefRefPtr<CefBeforeDownloadCallback> callback) override;
  void OnDownloadUpdated(CefRefPtr<CefBrowser> browser, CefRefPtr<CefDownloadItem> item,
                         CefRefPtr<CefDownloadItemCallback> callback) override;

  // CefRequestHandler
  bool OnBeforeBrowse(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame> frame,
                      CefRefPtr<CefRequest> request, bool user_gesture,
                      bool is_redirect) override;
  CefRefPtr<CefResourceRequestHandler> GetResourceRequestHandler(
      CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame> frame,
      CefRefPtr<CefRequest> request, bool is_navigation, bool is_download,
      const CefString& request_initiator, bool& disable_default_handling) override;
  void OnRenderProcessTerminated(CefRefPtr<CefBrowser> browser, TerminationStatus status,
                                 int error_code, const CefString& error_string) override;

  // CefResourceRequestHandler (hilo IO)
  ReturnValue OnBeforeResourceLoad(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame> frame,
                                   CefRefPtr<CefRequest> request,
                                   CefRefPtr<CefCallback> callback) override;
  bool OnResourceResponse(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame> frame,
                          CefRefPtr<CefRequest> request,
                          CefRefPtr<CefResponse> response) override;
  void OnResourceLoadComplete(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame> frame,
                              CefRefPtr<CefRequest> request, CefRefPtr<CefResponse> response,
                              URLRequestStatus status, int64_t received_content_length) override;

  // window.cefQuery desde las páginas internas
  bool OnQuery(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame> frame, int64_t query_id,
               const CefString& request, bool persistent,
               CefRefPtr<Callback> callback) override;

  // Usados también por los menús.
  void TakeScreenshot(CefRefPtr<CefBrowser> browser);
  int HttpStatus(int browser_id);
  void PushWeight(int browser_id);

 private:
  struct PendingError {
    bool http;  // true: respuesta HTTP 4xx/5xx; false: error de red
    int code;
    std::string name, url;
  };
  void CaptureScreenshot(CefRefPtr<CefBrowser> browser, const std::string& mode,
                         CefRefPtr<CefDictionaryValue> clip);
  std::map<int, std::string> pending_shot_;  // navegador → nonce del selector abierto
  // Dibuja la página de error de Andromeda dentro del documento que falló.
  void ShowErrorPage(CefRefPtr<CefFrame> frame, const std::string& type, int code,
                     const std::string& name, const std::string& url);
  void ApplyPageThemes(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame> frame,
                       const std::string& url);
  void ScheduleWeightPush(int browser_id);

  std::map<int, PendingError> pending_errors_;  // errores de red por navegador
  // Contraseña detectada esperando que el usuario confirme si se guarda.
  struct PendingPassword {
    std::string origin, url, user, pass;
  } pending_pw_;
  // "Ir e ingresar": pestaña → (contraseña, cargas restantes para encontrar el login).
  std::map<int, std::pair<int, int>> pending_login_;
  void InjectPasswordScripts(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame> frame,
                             const std::string& url, int tab_id);
  void FillPassword(CefRefPtr<CefFrame> frame, int id, bool submit);
  // Último código HTTP del documento principal por navegador (se escribe en IO).
  std::mutex status_lock_;
  std::map<int, int> main_status_;
  std::set<int> weight_push_pending_;  // hilo UI
  // Tecla Alt sola: muestra u oculta la barra de menú.
  bool alt_alone_ = false;

  CefRefPtr<CefMessageRouterBrowserSide> router_;
  IMPLEMENT_REFCOUNTING(Client);
};

}  // namespace andromeda

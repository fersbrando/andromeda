#include "app/app.h"

#include "include/cef_parser.h"
#include "google_theme.h"

#include "app/browser.h"
#include "app/scheme.h"
#include "app/settings.h"

namespace andromeda {

void App::OnBeforeCommandLineProcessing(const CefString& process_type,
                                        CefRefPtr<CefCommandLine> cmd) {
  if (!process_type.empty()) return;  // solo el proceso principal
  // Andromeda no usa servicios de Google ni reportes de uso.
  cmd->AppendSwitch("disable-background-networking");
  cmd->AppendSwitch("disable-component-update");
  cmd->AppendSwitch("disable-domain-reliability");
  cmd->AppendSwitch("disable-client-side-phishing-detection");
  cmd->AppendSwitch("no-default-browser-check");
  cmd->AppendSwitch("no-pings");
  // Usa el almacén de claves del sistema solo si el usuario guarda contraseñas.
  if (!Settings::Get().GetBool("save_passwords"))
    cmd->AppendSwitchWithValue("password-store", "basic");
}

void App::OnRegisterCustomSchemes(CefRawPtr<CefSchemeRegistrar> registrar) {
  RegisterSchemes(registrar);
}

void App::OnContextInitialized() {
  InstallSchemeHandler();
  Browser::Get().Start();
}

void App::OnWebKitInitialized() {
  renderer_router_ = CefMessageRouterRendererSide::Create(CefMessageRouterConfig());
}

void App::OnBrowserCreated(CefRefPtr<CefBrowser> browser,
                           CefRefPtr<CefDictionaryValue> extra_info) {
  google_theme_[browser->GetIdentifier()] = extra_info && extra_info->GetBool("theme_google");
}

void App::OnBrowserDestroyed(CefRefPtr<CefBrowser> browser) {
  google_theme_.erase(browser->GetIdentifier());
}

namespace {

// www.google.com, google.com.ar, www.google.es… en la portada o en los resultados.
bool IsGoogleSearch(const std::string& url) {
  CefURLParts parts;
  if (!CefParseURL(url, parts)) return false;
  if (CefString(&parts.scheme).ToString() != "https") return false;
  std::string host = CefString(&parts.host).ToString();
  if (host.rfind("www.", 0) == 0) host = host.substr(4);
  if (host.rfind("google.", 0) != 0) return false;
  const std::string path = CefString(&parts.path).ToString();
  return path == "/" || path.empty() || path == "/search" || path == "/webhp";
}

}  // namespace

void App::OnContextCreated(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame> frame,
                           CefRefPtr<CefV8Context> context) {
  const std::string url = frame->GetURL().ToString();
  // window.cefQuery solo existe en las páginas internas: las webs no lo ven
  // (no pueden usarlo ni detectar que el navegador es Andromeda).
  if (IsInternalUrl(url)) {
    renderer_router_->OnContextCreated(browser, frame, context);
    return;
  }
  if (frame->IsMain() && google_theme_[browser->GetIdentifier()] && IsGoogleSearch(url)) {
    CefRefPtr<CefV8Value> ret;
    CefRefPtr<CefV8Exception> exc;
    context->Eval(kGoogleThemeJs, "andromeda://sitethemes/google.js", 0, ret, exc);
  }
}

void App::OnContextReleased(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame> frame,
                            CefRefPtr<CefV8Context> context) {
  renderer_router_->OnContextReleased(browser, frame, context);
}

bool App::OnProcessMessageReceived(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame> frame,
                                   CefProcessId source,
                                   CefRefPtr<CefProcessMessage> message) {
  return renderer_router_->OnProcessMessageReceived(browser, frame, source, message);
}

}  // namespace andromeda

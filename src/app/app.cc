#include "app/app.h"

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

void App::OnContextCreated(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame> frame,
                           CefRefPtr<CefV8Context> context) {
  renderer_router_->OnContextCreated(browser, frame, context);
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

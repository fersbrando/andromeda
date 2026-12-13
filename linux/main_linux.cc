// Andromeda — punto de entrada para Linux.
#include <cstdlib>
#include <filesystem>

#include "include/cef_app.h"
#include "include/cef_command_line.h"

#include "app/app.h"
#include "app/settings.h"

int main(int argc, char* argv[]) {
  CefMainArgs main_args(argc, argv);
  CefRefPtr<andromeda::App> app = new andromeda::App();

  // Subprocesos de Chromium (renderer, GPU, utilidades): terminan aquí.
  const int exit_code = CefExecuteProcess(main_args, app, nullptr);
  if (exit_code >= 0) return exit_code;

  andromeda::Settings& settings = andromeda::Settings::Get();
  settings.Load();

  std::error_code ec;
  std::filesystem::create_directories(andromeda::Settings::ProfileDir(), ec);

  CefSettings cs;
  CefString(&cs.root_cache_path) = andromeda::Settings::DataDir();
  // Con hiperprivacidad no se escribe nada del perfil en disco: Chromium
  // usa un contexto en memoria cuando cache_path queda vacío.
  const bool persist = settings.GetBool("save_cookies") || settings.GetBool("save_cache") ||
                       settings.GetBool("save_history");
  if (persist) CefString(&cs.cache_path) = andromeda::Settings::ProfileDir();
  CefString(&cs.locale) = "es";
  CefString(&cs.accept_language_list) = "es-ES,es,en";
  cs.persist_session_cookies = settings.GetBool("save_cookies");
  cs.log_severity = LOGSEVERITY_WARNING;
#if !defined(ANDROMEDA_USE_SANDBOX)
  // El sandbox de Chromium necesita chrome-sandbox con SUID root (ver README).
  cs.no_sandbox = true;
#endif

  if (!CefInitialize(main_args, cs, app, nullptr)) return CefGetExitCode();

  CefRunMessageLoop();
  CefShutdown();

  // "Borrar todo al cerrar": se elimina el perfil una vez cerrado Chromium.
  if (settings.GetBool("clear_on_exit"))
    std::filesystem::remove_all(andromeda::Settings::ProfileDir(), ec);
  return 0;
}

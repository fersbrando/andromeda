#include "app/browser.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <functional>
#include <sys/stat.h>
#include <spawn.h>
#include <sys/wait.h>
#include <thread>
extern char** environ;

#include "include/base/cef_callback.h"
#include "include/cef_app.h"
#include "include/cef_command_line.h"
#include "include/cef_cookie.h"
#include "include/cef_devtools_message_observer.h"
#include "include/cef_image.h"
#include "include/cef_parser.h"
#include "include/cef_path_util.h"
#include "include/cef_request_context.h"
#include "include/cef_version.h"
#include "include/views/cef_box_layout.h"
#include "include/views/cef_fill_layout.h"
#include "include/wrapper/cef_closure_task.h"
#include "include/wrapper/cef_helpers.h"

#include "app/commands.h"
#include "app/pageinfo.h"
#include "app/scheme.h"
#include "app/settings.h"
#include "app/store.h"
#include "app/util.h"

namespace andromeda {

namespace {

const int kZoomSteps[] = {25, 33, 50, 67, 75, 80, 90, 100, 110, 125,
                          150, 175, 200, 250, 300, 400, 500};

CefRefPtr<CefImage> LoadIcon() {
  CefString exe_dir;
  CefGetPath(PK_DIR_EXE, exe_dir);
  std::ifstream in(exe_dir.ToString() + "/ui/img/andromeda.png", std::ios::binary);
  if (!in) return nullptr;
  std::string png((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
  CefRefPtr<CefImage> img = CefImage::CreateImage();
  img->AddPNG(1.0f, png.data(), png.size());
  return img;
}

void SetWmClass(CefLinuxWindowProperties& p) {
  CefString(&p.wm_class_name).FromASCII("andromeda");
  CefString(&p.wm_class_class).FromASCII("Andromeda");
  CefString(&p.wayland_app_id).FromASCII("andromeda");
}

// Direcciones locales o de redes privadas (incluida la red de Tailscale
// 100.64.0.0/10 y *.ts.net): no se fuerzan a HTTPS.
bool IsLocalHost(const std::string& host) {
  if (host == "localhost" || host.empty()) return true;
  auto ends = [&](const std::string& s) {
    return host.size() >= s.size() && host.compare(host.size() - s.size(), s.size(), s) == 0;
  };
  if (ends(".localhost") || ends(".local") || ends(".lan") || ends(".internal") ||
      ends(".ts.net") || ends(".test"))
    return true;
  unsigned a, b, c, d;
  if (std::sscanf(host.c_str(), "%u.%u.%u.%u", &a, &b, &c, &d) == 4) {
    if (a == 10 || a == 127) return true;
    if (a == 192 && b == 168) return true;
    if (a == 172 && b >= 16 && b <= 31) return true;
    if (a == 100 && b >= 64 && b <= 127) return true;  // CGNAT / Tailscale
    if (a == 169 && b == 254) return true;
  }
  if (host.front() == '[') return true;  // IPv6 literal: sin forzar
  return false;
}

// Recibe el resultado de Page.captureScreenshot y guarda el PNG.
class ScreenshotObserver : public CefDevToolsMessageObserver {
 public:
  ScreenshotObserver(int message_id, int browser_id, std::string url, std::string title,
                     std::string mode)
      : message_id_(message_id), browser_id_(browser_id), url_(std::move(url)),
        title_(std::move(title)), mode_(std::move(mode)) {}
  void set_registration(CefRefPtr<CefRegistration> r) { registration_ = r; }

  void OnDevToolsMethodResult(CefRefPtr<CefBrowser>, int message_id, bool success,
                              const void* result, size_t result_size) override {
    if (message_id != message_id_) return;
    std::string message = "No se pudo capturar la página";
    if (success && result) {
      CefRefPtr<CefValue> v = CefParseJSON(result, result_size, JSON_PARSER_RFC);
      if (v && v->GetType() == VTYPE_DICTIONARY) {
        CefRefPtr<CefBinaryValue> png = CefBase64Decode(v->GetDictionary()->GetString("data"));
        if (png) {
          std::vector<char> bytes(png->GetSize());
          png->GetData(bytes.data(), bytes.size(), 0);
          const std::string dir = Store::ScreenshotsDir();
          std::error_code ec;
          std::filesystem::create_directories(dir, ec);
          char name[64];
          std::time_t now = std::time(nullptr);
          std::strftime(name, sizeof(name), "captura-%Y%m%d-%H%M%S", std::localtime(&now));
          std::string file = std::string(name) + ".png";
          for (int n = 2; std::filesystem::exists(dir + "/" + file, ec); ++n)
            file = std::string(name) + "-" + std::to_string(n) + ".png";
          const std::string path = dir + "/" + file;
          std::ofstream out(path, std::ios::binary);
          out.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
          out.close();
          if (out) {
            // Ancho y alto desde la cabecera IHDR del PNG.
            auto be32 = [&](size_t o) {
              return bytes.size() < o + 4 ? 0 : (static_cast<unsigned char>(bytes[o]) << 24) |
                     (static_cast<unsigned char>(bytes[o + 1]) << 16) |
                     (static_cast<unsigned char>(bytes[o + 2]) << 8) | static_cast<unsigned char>(bytes[o + 3]);
            };
            Store::Get().AddScreenshot(file, url_, title_, mode_, be32(16), be32(20));
            static const std::map<std::string, std::string> kNames = {
                {"crop", "Recorte"}, {"visible", "Captura"}, {"full", "Página completa"}};
            auto it = kNames.find(mode_);
            message = (it != kNames.end() ? it->second : "Captura") + " guardada en " + path;
          }
        }
      }
    }
    if (MainWindow* w = Browser::Get().WindowForBrowserId(browser_id_)) {
      CefRefPtr<CefDictionaryValue> d = CefDictionaryValue::Create();
      d->SetString("text", message);
      w->SendCommand("toast", Json(d));
    }
    registration_ = nullptr;  // libera el observador
  }

 private:
  int message_id_, browser_id_;
  std::string url_, title_, mode_;
  CefRefPtr<CefRegistration> registration_;
  IMPLEMENT_REFCOUNTING(ScreenshotObserver);
};

}  // namespace

// ===========================================================================
// Browser (controlador)
// ===========================================================================

Browser& Browser::Get() {
  static Browser instance;
  return instance;
}

void Browser::Start() {
  CEF_REQUIRE_UI_THREAD();
  client_ = new Client();
  Store::Get().Load();
  ApplyPrivacyPreferences();
  splash_ = new SplashWindow();
  splash_->Show();
}

void Browser::OnSplashDone() {
  if (!windows_.empty() || all_closed_) return;
  const bool first_run = !Settings::Get().GetBool("setup_done");
  // URLs pasadas por línea de comandos: andromeda https://ejemplo.com ...
  std::vector<std::string> urls;
  CefCommandLine::ArgumentList args;
  CefCommandLine::GetGlobalCommandLine()->GetArguments(args);
  for (const auto& a : args) {
    std::string u = a.ToString();
    if (u.empty() || IsInternalUrl(u)) continue;
    if (u.front() == '/') u = "file://" + u;
    else if (u.find("://") == std::string::npos) u = "https://" + u;
    urls.push_back(u);
  }
  std::string first = first_run ? "andromeda://setup/" : kNewTabUrl;
  if (!first_run && !urls.empty()) {
    first = urls.front();
    urls.erase(urls.begin());
  }
  MainWindow* w = NewWindow(first);
  for (const auto& u : urls) w->NewTab(u, false);
  if (splash_) {
    splash_->Close();
    splash_ = nullptr;
  }
}

MainWindow* Browser::NewWindow(const std::string& url) {
  CefRefPtr<MainWindow> w = new MainWindow(url);
  windows_.push_back(w);
  last_active_ = w.get();
  w->Show();
  return w.get();
}

void Browser::NewWindowWithTab(int tab_id, int x, int y) {
  MainWindow* owner = nullptr;
  if (!FindTab(tab_id, &owner) || !owner) return;
  // Tamaño de la ventana de origen, con la esquina cerca del puntero.
  CefRect src = owner->ScreenBounds();
  CefRect r(x - 120, y - 20, src.width > 0 ? src.width : 1280, src.height > 0 ? src.height : 820);
  CefRefPtr<MainWindow> w = new MainWindow("", tab_id, r);
  windows_.push_back(w);
  last_active_ = w.get();
  w->Show();
}

void Browser::OnWindowActivated(MainWindow* w) { last_active_ = w; }

void Browser::OnWindowClosed(MainWindow* w) {
  if (last_active_ == w) last_active_ = nullptr;
  windows_.erase(std::remove_if(windows_.begin(), windows_.end(),
                                [w](const CefRefPtr<MainWindow>& x) { return x.get() == w; }),
                 windows_.end());
  if (!windows_.empty()) {
    if (!last_active_) last_active_ = windows_.back().get();
    return;
  }
  // Última ventana: se cierran también las auxiliares y se sale.
  all_closed_ = true;
  std::vector<CefRefPtr<AuxWindow>> aux = aux_;
  for (auto& a : aux) a->CloseAux();
  MaybeQuit();
}

void Browser::Quit() {
  std::vector<CefRefPtr<MainWindow>> ws = windows_;
  for (auto& w : ws)
    if (w->window()) w->window()->Close();
}

MainWindow* Browser::main() {
  if (last_active_) return last_active_;
  return windows_.empty() ? nullptr : windows_.back().get();
}

std::vector<MainWindow*> Browser::Windows() {
  std::vector<MainWindow*> out;
  for (auto& w : windows_) out.push_back(w.get());
  return out;
}

MainWindow* Browser::WindowFor(CefRefPtr<CefBrowser> b) {
  if (!b) return nullptr;
  for (auto& w : windows_)
    if (w->OwnsBrowser(b)) return w.get();
  return nullptr;
}

MainWindow* Browser::WindowForBrowserId(int id) {
  for (auto& w : windows_)
    if (w->FindByBrowserId(id)) return w.get();
  return nullptr;
}

Tab* Browser::FindTab(int tab_id, MainWindow** owner) {
  for (auto& w : windows_)
    if (Tab* t = w->FindTab(tab_id)) {
      if (owner) *owner = w.get();
      return t;
    }
  return nullptr;
}

void Browser::Broadcast(const std::string& name, const std::string& json) {
  for (auto& w : windows_) w->SendCommand(name, json);
}

void Browser::RemoveAux(AuxWindow* p) {
  CefRefPtr<AuxWindow> keep;  // se libera al salir, no dentro del vector
  for (auto it = aux_.begin(); it != aux_.end(); ++it)
    if (it->get() == p) {
      keep = *it;
      aux_.erase(it);
      break;
    }
}

void Browser::OnBrowserDestroyed() {
  --live_browsers_;
  MaybeQuit();
}

void Browser::MaybeQuit() {
  if (all_closed_ && live_browsers_ <= 0) CefQuitMessageLoop();
}

bool Browser::IsSplash(CefRefPtr<CefBrowser> b) {
  return splash_ && b && b->GetIdentifier() == splash_->browser_id();
}

void Browser::AllowInternalOnce(int id) {
  std::lock_guard<std::mutex> g(allow_lock_);
  allow_internal_.insert(id);
}
bool Browser::ConsumeInternalAllowance(int id) {
  std::lock_guard<std::mutex> g(allow_lock_);
  return allow_internal_.erase(id) > 0;
}
void Browser::AllowOriginalOnce(int id) {
  std::lock_guard<std::mutex> g(allow_lock_);
  allow_original_.insert(id);
}
bool Browser::ConsumeOriginalAllowance(int id) {
  std::lock_guard<std::mutex> g(allow_lock_);
  return allow_original_.erase(id) > 0;
}

void Browser::ApplyPrivacyPreferences() {
  CEF_REQUIRE_UI_THREAD();
  CefRefPtr<CefRequestContext> ctx = CefRequestContext::GetGlobalContext();
  Settings& s = Settings::Get();
  CefString error;
  auto set = [&](const char* name, CefRefPtr<CefValue> value) {
    if (ctx->HasPreference(name) && ctx->CanSetPreference(name))
      ctx->SetPreference(name, value, error);
  };
  CefRefPtr<CefValue> v = CefValue::Create();
  // 0 = permitir todo, 1 = bloquear cookies de terceros.
  v->SetInt(s.GetBool("block_third_party_cookies") ? 1 : 0);
  set("profile.cookie_controls_mode", v);
  CefRefPtr<CefValue> b = CefValue::Create();
  b->SetBool(s.GetBool("block_third_party_cookies"));
  set("profile.block_third_party_cookies", b);
  CefRefPtr<CefValue> w = CefValue::Create();
  w->SetString(s.GetBool("webrtc_hide_ip") ? "disable_non_proxied_udp" : "default");
  set("webrtc.ip_handling_policy", w);
}

void Browser::ClearBrowsingData(CefRefPtr<CefBrowser> any) {
  CefCookieManager::GetGlobalManager(nullptr)->DeleteCookies("", "", nullptr);
  if (any) {
    any->GetHost()->ExecuteDevToolsMethod(0, "Network.clearBrowserCache", nullptr);
  }
}

// ===========================================================================
// Splash
// ===========================================================================

void SplashWindow::Show() {
  CefWindow::CreateTopLevelWindow(this);
}

void SplashWindow::OnWindowCreated(CefRefPtr<CefWindow> window) {
  window_ = window;
  CefBrowserSettings bs;
  bs.background_color = CefColorSetARGB(255, 2, 3, 10);
  view_ = CefBrowserView::CreateBrowserView(Browser::Get().client(), "andromeda://splash/",
                                            bs, nullptr, nullptr, this);
  window->SetToFillLayout();
  window->AddChildView(view_);
  window->SetTitle("Andromeda");
  if (auto icon = LoadIcon()) window->SetWindowAppIcon(icon);
  window->CenterWindow(CefSize(kSplashWidth, kSplashHeight));
  window->Show();
}

bool SplashWindow::CanClose(CefRefPtr<CefWindow>) {
  CefRefPtr<CefBrowser> b = view_ ? view_->GetBrowser() : nullptr;
  return !b || b->GetHost()->TryCloseBrowser();
}

void SplashWindow::Close() {
  if (window_) window_->Close();
}

bool SplashWindow::GetLinuxWindowProperties(CefRefPtr<CefWindow>, CefLinuxWindowProperties& p) {
  SetWmClass(p);
  CefString(&p.wm_role_name).FromASCII("splash");
  return true;
}

// ===========================================================================
// Ventana principal
// ===========================================================================

namespace {
int g_next_window_id = 1;
int g_next_tab_id = 1;
}  // namespace

MainWindow::MainWindow(std::string first_url, int adopt_tab, CefRect bounds)
    : id_(g_next_window_id++), first_url_(std::move(first_url)), adopt_tab_(adopt_tab),
      bounds_(bounds) {}

void MainWindow::Show() {
  CefWindow::CreateTopLevelWindow(this);
}

void MainWindow::OnWindowCreated(CefRefPtr<CefWindow> window) {
  window_ = window;
  CefBoxLayoutSettings ls;
  ls.horizontal = false;
  CefRefPtr<CefBoxLayout> layout = window->SetToBoxLayout(ls);

  CefBrowserSettings bs;
  bs.background_color = CefColorSetARGB(255, 13, 15, 26);
  // La interfaz copia al portapapeles (menú contextual "Copiar dirección").
  bs.javascript_access_clipboard = STATE_ENABLED;
  shell_ = CefBrowserView::CreateBrowserView(Browser::Get().client(), "andromeda://shell/", bs,
                                             nullptr, nullptr, this);
  content_ = CefPanel::CreatePanel(nullptr);
  content_->SetToFillLayout();
  content_->SetBackgroundColor(CefColorSetARGB(255, 13, 15, 26));

  window->AddChildView(shell_);
  window->AddChildView(content_);
  layout->SetFlexForView(shell_, 0);
  layout->SetFlexForView(content_, 1);

  window->SetTitle("Andromeda");
  if (auto icon = LoadIcon()) {
    window->SetWindowIcon(icon);
    window->SetWindowAppIcon(icon);
  }
  // Pestaña traída de otra ventana, o una nueva.
  Tab moved;
  MainWindow* owner = nullptr;
  if (adopt_tab_ > 0 && Browser::Get().FindTab(adopt_tab_, &owner) && owner &&
      owner->DetachTab(adopt_tab_, moved)) {
    AttachTab(moved);
  } else {
    NewTab(first_url_.empty() ? kNewTabUrl : first_url_);
  }
  ApplyMenuTheme(window);
  window->ThemeChanged();
  if (bounds_.width > 0) window->SetBounds(bounds_);
  else window->CenterWindow(CefSize(1280, 820));
  window->Show();
}

void MainWindow::OnWindowDestroyed(CefRefPtr<CefWindow>) {
  std::vector<Tab> dying;
  dying.swap(tabs_);  // tabs_ queda vacío antes de destruir las vistas
  shell_ = nullptr;
  content_ = nullptr;
  window_ = nullptr;
  dying.clear();
  Browser::Get().OnWindowClosed(this);
}

void MainWindow::OnThemeColorsChanged(CefRefPtr<CefWindow> window, bool) {
  ApplyMenuTheme(window);
}

void MainWindow::OnWindowActivationChanged(CefRefPtr<CefWindow>, bool active) {
  if (active) Browser::Get().OnWindowActivated(this);
}

bool MainWindow::CanClose(CefRefPtr<CefWindow>) {
  closing_window_ = true;
  bool ready = true;
  for (auto& t : tabs_)
    if (t.browser && !t.browser->GetHost()->TryCloseBrowser()) ready = false;
  if (shell_ && shell_->GetBrowser() && !shell_->GetBrowser()->GetHost()->TryCloseBrowser())
    ready = false;
  return ready;
}

CefSize MainWindow::GetPreferredSize(CefRefPtr<CefView> view) {
  if (shell_ && view->IsSame(shell_)) return CefSize(800, shell_height_);
  return CefSize();
}

CefSize MainWindow::GetMinimumSize(CefRefPtr<CefView> view) {
  if (shell_ && view->IsSame(shell_)) return CefSize(400, shell_height_);
  if (window_ && view->IsSame(window_)) return CefSize(480, 360);
  return CefSize();
}

bool MainWindow::GetLinuxWindowProperties(CefRefPtr<CefWindow>, CefLinuxWindowProperties& p) {
  SetWmClass(p);
  CefString(&p.wm_role_name).FromASCII("browser");
  return true;
}

void MainWindow::OnBrowserCreated(CefRefPtr<CefBrowserView> view, CefRefPtr<CefBrowser> b) {
  for (auto& t : tabs_) {
    if (t.view && t.view->IsSame(view)) {
      t.browser = b;
      if (t.id == active_) b->GetHost()->SetFocus(true);
    }
  }
}

CefRefPtr<CefBrowserViewDelegate> MainWindow::GetDelegateForPopupBrowserView(
    CefRefPtr<CefBrowserView>, const CefBrowserSettings&, CefRefPtr<CefClient>, bool is_devtools) {
  if (is_devtools) return CreateDevToolsDelegate();
  return this;
}

bool MainWindow::OnPopupBrowserViewCreated(CefRefPtr<CefBrowserView>,
                                           CefRefPtr<CefBrowserView> popup, bool is_devtools) {
  if (!is_devtools) return false;
  return HostDevTools(popup);
}

int MainWindow::NewTab(const std::string& url, bool activate, int after_tab) {
  Tab t;
  t.id = g_next_tab_id++;
  t.url = url.empty() ? kNewTabUrl : url;
  t.title = "Nueva pestaña";
  t.favicon = Store::Get().FaviconUrl(HostOf(t.url));
  CefBrowserSettings bs;
  // Las páginas que no definen fondo se ven sobre blanco, como en la web.
  bs.background_color = CefColorSetARGB(255, 255, 255, 255);
  // Opciones que necesita el proceso renderizador (temas de sitios).
  CefRefPtr<CefDictionaryValue> extra = CefDictionaryValue::Create();
  extra->SetBool("theme_google", Settings::Get().GetBool("theme_google"));
  // Las páginas internas que se abren desde el navegador están permitidas.
  t.view = CefBrowserView::CreateBrowserView(Browser::Get().client(), t.url, bs, extra,
                                             nullptr, this);
  t.view->SetVisible(false);
  content_->AddChildView(t.view);
  // Posición: a la derecha de after_tab (enlaces, código fuente) o al final.
  auto pos = tabs_.end();
  for (auto it = tabs_.begin(); it != tabs_.end(); ++it)
    if (it->id == after_tab) pos = it + 1;
  const int id = t.id;
  tabs_.insert(pos, t);
  if (activate || active_ < 0) SelectTab(id);
  PushState();
  return id;
}

int MainWindow::TabCount() {
  int n = 0;
  for (auto& t : tabs_) n += t.closing ? 0 : 1;
  return n;
}

void MainWindow::MoveTab(int id, int index) {
  auto it = std::find_if(tabs_.begin(), tabs_.end(), [id](const Tab& t) { return t.id == id; });
  if (it == tabs_.end()) return;
  Tab t = *it;
  tabs_.erase(it);
  index = std::clamp(index, 0, static_cast<int>(tabs_.size()));
  tabs_.insert(tabs_.begin() + index, t);
  PushState();
}

bool MainWindow::DetachTab(int id, Tab& out) {
  Tab* t = FindTab(id);
  if (!t || t->closing || !t->browser) return false;
  if (id == active_) {
    // Activar la vecina antes de sacarla.
    int idx = 0;
    for (size_t i = 0; i < tabs_.size(); ++i)
      if (tabs_[i].id == id) idx = static_cast<int>(i);
    int next = -1;
    for (int i = idx + 1; i < static_cast<int>(tabs_.size()) && next < 0; ++i)
      if (!tabs_[i].closing) next = tabs_[i].id;
    for (int i = idx - 1; i >= 0 && next < 0; --i)
      if (!tabs_[i].closing) next = tabs_[i].id;
    if (next >= 0) SelectTab(next);
    else active_ = -1;
  }
  t = FindTab(id);
  out = *t;
  content_->RemoveChildView(out.view);
  tabs_.erase(std::remove_if(tabs_.begin(), tabs_.end(), [id](const Tab& x) { return x.id == id; }),
              tabs_.end());
  PushState();
  // La ventana se queda sin pestañas: se cierra.
  if (TabCount() == 0 && window_) {
    CefRefPtr<CefWindow> win = window_;
    CefPostTask(TID_UI, base::BindOnce([](CefRefPtr<CefWindow> w) { w->Close(); }, win));
  }
  return true;
}

void MainWindow::AttachTab(Tab tab, int index) {
  tab.closing = false;
  tab.view->SetVisible(false);
  content_->AddChildView(tab.view);
  index = index < 0 ? static_cast<int>(tabs_.size())
                    : std::clamp(index, 0, static_cast<int>(tabs_.size()));
  const int id = tab.id;
  tabs_.insert(tabs_.begin() + index, tab);
  SelectTab(id);
  PushState();
}

void MainWindow::SelectTab(int id) {
  Tab* t = FindTab(id);
  if (!t || t->closing) return;
  active_ = id;
  for (auto& x : tabs_) x.view->SetVisible(x.id == id);
  content_->Layout();
  t->view->RequestFocus();
  if (t->browser) t->browser->GetHost()->SetFocus(true);
  SetTitle(t->title);
  PushState();
  if (t->browser) Browser::Get().client()->PushWeight(t->browser->GetIdentifier());
}

void MainWindow::SelectRelative(int delta) {
  if (tabs_.empty()) return;
  int idx = 0;
  for (size_t i = 0; i < tabs_.size(); ++i)
    if (tabs_[i].id == active_) idx = static_cast<int>(i);
  const int n = static_cast<int>(tabs_.size());
  SelectTab(tabs_[((idx + delta) % n + n) % n].id);
}

void MainWindow::CloseTab(int id) {
  Tab* t = FindTab(id);
  if (!t || t->closing) return;
  if (TabCount() <= 1) {  // última pestaña: se cierra la ventana
    window_->Close();
    return;
  }
  t->closing = true;
  if (id == active_) {
    // Activar la pestaña vecina (derecha, o izquierda si era la última).
    int idx = 0;
    for (size_t i = 0; i < tabs_.size(); ++i)
      if (tabs_[i].id == id) idx = static_cast<int>(i);
    int next = -1;
    for (int i = idx + 1; i < static_cast<int>(tabs_.size()) && next < 0; ++i)
      if (!tabs_[i].closing) next = tabs_[i].id;
    for (int i = idx - 1; i >= 0 && next < 0; --i)
      if (!tabs_[i].closing) next = tabs_[i].id;
    if (next >= 0) SelectTab(next);
  }
  t = FindTab(id);
  if (t->browser) {
    t->browser->GetHost()->CloseBrowser(false);  // ejecuta onbeforeunload → DoClose
  } else {
    CefRefPtr<CefBrowserView> view = t->view;  // ver HandleTabDoClose
    content_->RemoveChildView(view);
    tabs_.erase(std::remove_if(tabs_.begin(), tabs_.end(),
                               [id](const Tab& x) { return x.id == id; }),
                tabs_.end());
  }
  PushState();
}

bool MainWindow::HandleTabDoClose(CefRefPtr<CefBrowser> b) {
  if (closing_window_) return false;  // cierre normal de la ventana
  Tab* t = FindByBrowser(b);
  if (!t) return false;
  // Se cierra solo esta pestaña: quitar su vista termina de destruir el navegador.
  const int id = t->id;
  CefPostTask(TID_UI, base::BindOnce(
                          [](CefRefPtr<MainWindow> self, int id) {
                            Tab* t = self->FindTab(id);
                            if (!t || !self->content_) return;
                            // Se conserva la vista hasta que el vector quede consistente:
                            // al destruirla se llama OnBeforeClose, que recorre tabs_.
                            CefRefPtr<CefBrowserView> view = t->view;
                            self->content_->RemoveChildView(view);
                            self->tabs_.erase(
                                std::remove_if(self->tabs_.begin(), self->tabs_.end(),
                                               [id](const Tab& x) { return x.id == id; }),
                                self->tabs_.end());
                            self->PushState();
                          },
                          CefRefPtr<MainWindow>(this), id));
  return true;
}

void MainWindow::OnBrowserClosed(CefRefPtr<CefBrowser> b) {
  for (auto& t : tabs_)
    if (t.browser && t.browser->IsSame(b)) t.browser = nullptr;
}

Tab* MainWindow::Active() { return FindTab(active_); }

Tab* MainWindow::FindTab(int id) {
  for (auto& t : tabs_)
    if (t.id == id) return &t;
  return nullptr;
}

Tab* MainWindow::FindByBrowserId(int bid) {
  for (auto& t : tabs_)
    if (t.browser && t.browser->GetIdentifier() == bid) return &t;
  return nullptr;
}

Tab* MainWindow::FindByBrowser(CefRefPtr<CefBrowser> b) {
  if (!b) return nullptr;
  for (auto& t : tabs_)
    if (t.browser && t.browser->IsSame(b)) return &t;
  // Puede llegar antes de OnBrowserCreated: buscar por vista.
  CefRefPtr<CefBrowserView> v = CefBrowserView::GetForBrowser(b);
  if (v)
    for (auto& t : tabs_)
      if (t.view->IsSame(v)) {
        t.browser = b;
        return &t;
      }
  return nullptr;
}

bool MainWindow::IsShell(CefRefPtr<CefBrowser> b) {
  return shell_ && b && shell_->GetBrowser() && shell_->GetBrowser()->IsSame(b);
}

bool MainWindow::OwnsBrowser(CefRefPtr<CefBrowser> b) {
  return IsShell(b) || FindByBrowser(b) != nullptr;
}

void MainWindow::Navigate(const std::string& url) {
  Tab* t = Active();
  if (!t) return;
  if (!t->browser) return;
  if (IsInternalUrl(url)) Browser::Get().AllowInternalOnce(t->browser->GetIdentifier());
  t->browser->GetMainFrame()->LoadURL(url);
  t->browser->GetHost()->SetFocus(true);
}

void MainWindow::SetZoom(int percent) {
  Tab* t = Active();
  if (!t || !t->browser) return;
  t->zoom = percent;
  t->browser->GetHost()->SetZoomLevel(std::log(percent / 100.0) / std::log(1.2));
  PushState();
}

void MainWindow::ZoomStep(int dir) {
  Tab* t = Active();
  if (!t) return;
  if (dir == 0) return SetZoom(100);
  const int n = sizeof(kZoomSteps) / sizeof(kZoomSteps[0]);
  int i = 0;
  while (i < n - 1 && kZoomSteps[i] < t->zoom) ++i;
  if (dir > 0 && kZoomSteps[i] <= t->zoom && i < n - 1) ++i;
  if (dir < 0) i = std::max(0, (kZoomSteps[i] >= t->zoom ? i - 1 : i));
  SetZoom(kZoomSteps[i]);
}

void MainWindow::PushState() {
  if (!shell_ready_ || !shell_ || !shell_->GetBrowser()) return;
  CefRefPtr<CefListValue> list = CefListValue::Create();
  size_t i = 0;
  for (auto& t : tabs_) {
    if (t.closing) continue;
    CefRefPtr<CefDictionaryValue> d = CefDictionaryValue::Create();
    d->SetInt("id", t.id);
    d->SetString("url", t.url);
    d->SetString("title", t.title);
    d->SetString("favicon", t.favicon);
    d->SetBool("loading", t.loading);
    d->SetBool("canBack", t.can_back);
    d->SetBool("canForward", t.can_forward);
    d->SetInt("zoom", t.zoom);
    d->SetBool("bookmarked", Store::Get().IsBookmarked(t.url));
    list->SetDictionary(i++, d);
  }
  CefRefPtr<CefDictionaryValue> state = CefDictionaryValue::Create();
  state->SetList("tabs", list);
  state->SetInt("active", active_);
  state->SetInt("window", id_);
  state->SetInt("windows", static_cast<int>(Browser::Get().Windows().size()));
  shell_->GetBrowser()->GetMainFrame()->ExecuteJavaScript(
      "andromeda.onState(" + Json(state) + ")", "andromeda://shell/", 0);
}

void MainWindow::SendCommand(const std::string& name, const std::string& json_data) {
  if (!shell_ready_ || !shell_ || !shell_->GetBrowser()) return;
  // Comandos que escriben en la barra: el foco del teclado pasa a la interfaz.
  if (name == "focus-url" || name == "find") {
    shell_->RequestFocus();
    shell_->GetBrowser()->GetHost()->SetFocus(true);
  }
  shell_->GetBrowser()->GetMainFrame()->ExecuteJavaScript(
      "andromeda.onCommand(" + JsonString(name) + "," + json_data + ")", "andromeda://shell/", 0);
}

void MainWindow::SetShellHeight(int px) {
  shell_height_ = std::clamp(px, 60, 400);
  if (shell_) shell_->InvalidateLayout();
  if (window_) window_->Layout();
}

void MainWindow::SetTitle(const std::string& title) {
  if (window_) window_->SetTitle(title.empty() ? "Andromeda" : title + " — Andromeda");
}

void MainWindow::ShowAppMenu(const std::string& name, int x, int y) {
  if (!shell_) return;
  CefPoint pt(x, y);
  shell_->ConvertPointToScreen(pt);
  andromeda::ShowAppMenu(this, name, pt);
}

void MainWindow::UpdateFavicon(const std::string& host, const std::string& url) {
  bool changed = false;
  for (auto& t : tabs_)
    if (!t.closing && HostOf(t.url) == host && t.favicon != url) {
      t.favicon = url;
      changed = true;
    }
  if (changed) PushState();
}

CefRect MainWindow::ScreenBounds() {
  return window_ ? window_->GetBoundsInScreen() : CefRect();
}

// ===========================================================================
// Client
// ===========================================================================

Client::Client() {
  router_ = CefMessageRouterBrowserSide::Create(CefMessageRouterConfig());
  router_->AddHandler(this, false);
}

bool Client::OnProcessMessageReceived(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame> frame,
                                      CefProcessId source,
                                      CefRefPtr<CefProcessMessage> message) {
  return router_->OnProcessMessageReceived(browser, frame, source, message);
}

bool Client::OnBeforePopup(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame>, int,
                           const CefString& target_url, const CefString&,
                           cef_window_open_disposition_t disposition, bool,
                           const CefPopupFeatures&, CefWindowInfo&, CefRefPtr<CefClient>&,
                           CefBrowserSettings&, CefRefPtr<CefDictionaryValue>&, bool*) {
  // Las ventanas emergentes se abren como pestañas nuevas (Shift+clic: ventana nueva,
  // Ctrl+clic o clic del medio: pestaña en segundo plano).
  const std::string url = target_url.ToString();
  if (IsInternalUrl(url)) return true;  // las webs no abren páginas internas
  const int bid = browser ? browser->GetIdentifier() : -1;
  CefPostTask(TID_UI, base::BindOnce(
                          [](std::string url, int bid, cef_window_open_disposition_t d) {
                            Browser& app = Browser::Get();
                            if (d == CEF_WOD_NEW_WINDOW) { app.NewWindow(url); return; }
                            MainWindow* w = app.WindowForBrowserId(bid);
                            if (!w) w = app.main();
                            if (!w) return;
                            Tab* t = w->FindByBrowserId(bid);
                            w->NewTab(url, d != CEF_WOD_NEW_BACKGROUND_TAB, t ? t->id : -1);
                          },
                          url, bid, disposition));
  return true;
}

void Client::OnAfterCreated(CefRefPtr<CefBrowser>) {
  Browser::Get().OnBrowserCreated();
}

bool Client::DoClose(CefRefPtr<CefBrowser> browser) {
  if (MainWindow* w = Browser::Get().WindowFor(browser)) return w->HandleTabDoClose(browser);
  return false;
}

void Client::OnBeforeClose(CefRefPtr<CefBrowser> browser) {
  router_->OnBeforeClose(browser);
  pending_shot_.erase(browser->GetIdentifier());
  Weights::Get().Remove(browser->GetIdentifier());
  if (MainWindow* w = Browser::Get().WindowFor(browser)) w->OnBrowserClosed(browser);
  Browser::Get().OnBrowserDestroyed();
}

void Client::OnLoadingStateChange(CefRefPtr<CefBrowser> browser, bool loading, bool can_back,
                                  bool can_forward) {
  MainWindow* w = Browser::Get().WindowFor(browser);
  Tab* t = w ? w->FindByBrowser(browser) : nullptr;
  if (!t) return;
  t->loading = loading;
  t->can_back = can_back;
  t->can_forward = can_forward;
  w->PushState();
  if (!loading) {
    Weights::Get().Finished(browser->GetIdentifier());
    PushWeight(browser->GetIdentifier());
  }
}

void Client::OnLoadError(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame> frame,
                         ErrorCode code, const CefString& text, const CefString& url) {
  if (code == ERR_ABORTED || !frame->IsMain()) return;
  MainWindow* w = Browser::Get().WindowFor(browser);
  if (!w || !w->FindByBrowser(browser)) return;
  if (IsInternalUrl(url.ToString())) return;
  std::string name = text.ToString();
  if (name.rfind("net::", 0) == 0) name = name.substr(5);
  // Chromium convierte las respuestas 4xx/5xx sin cuerpo en un error de red:
  // se muestra como error HTTP con el código real.
  if (code == ERR_HTTP_RESPONSE_CODE_FAILURE) {
    int status = 0;
    {
      std::lock_guard<std::mutex> g(status_lock_);
      status = main_status_[browser->GetIdentifier()];
    }
    if (status >= 400 && !Settings::Get().browser_error_pages) return;
    if (status > 0) {
      pending_errors_[browser->GetIdentifier()] = {true, status, "", url.ToString()};
      return;
    }
  }
  // Se dibuja cuando termine de cargar el documento de error de Chromium.
  pending_errors_[browser->GetIdentifier()] = {false, code, name, url.ToString()};
}

void Client::OnLoadEnd(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame> frame,
                       int http_status) {
  if (!frame->IsMain()) return;
  // Herramientas de desarrollador con los colores de Andromeda.
  const std::string frame_url = frame->GetURL().ToString();
  if (frame_url.rfind("devtools://", 0) == 0) {
    ApplyPageThemes(browser, frame, frame_url);
    return;
  }
  MainWindow* w = Browser::Get().WindowFor(browser);
  if (!w || !w->FindByBrowser(browser)) return;
  const int id = browser->GetIdentifier();
  auto it = pending_errors_.find(id);
  if (it != pending_errors_.end()) {
    const PendingError& e = it->second;
    if (e.http)
      ShowErrorPage(frame, "http", e.code, "", e.url);
    else
      ShowErrorPage(frame, "net", e.code, e.name, e.url);
    pending_errors_.erase(it);
    return;
  }
  const std::string url = frame->GetURL().ToString();
  if (Tab* vt = w->FindByBrowser(browser); vt && vt->url.rfind("view-source:", 0) == 0) {
    ApplyPageThemes(browser, frame, vt->url);
    return;
  }
  ApplyPageThemes(browser, frame, url);
  if (IsInternalUrl(url) || url.rfind("http", 0) != 0) return;
  if (http_status < 400) {
    Tab* t = w->FindByBrowser(browser);
    Store::Get().AddVisit(url, t ? t->title : "");
    w->PushState();  // estado de favorito de la nueva URL
    InjectPasswordScripts(browser, frame, url, t ? t->id : -1);
    return;
  }
  // Respuestas HTTP de error (4xx/5xx) → página propia de Andromeda.
  if (!Settings::Get().browser_error_pages) return;
  if (Browser::Get().ConsumeOriginalAllowance(id)) return;
  ShowErrorPage(frame, "http", http_status, "", url);
}

void Client::InjectPasswordScripts(CefRefPtr<CefBrowser>, CefRefPtr<CefFrame> frame,
                                   const std::string& url, int tab_id) {
  Store& store = Store::Get();
  const std::string origin = Store::OriginOf(url);
  // Detección de inicios de sesión para ofrecer guardar.
  if (Settings::Get().GetBool("save_passwords")) {
    static const std::string capture = ReadUiFile("js/password-capture.js");
    if (!capture.empty())
      frame->ExecuteJavaScript(capture, "andromeda://ui/js/password-capture.js", 0);
  }
  // Lista de usuarios guardados para este sitio (solo nombres, nunca contraseñas).
  CefRefPtr<CefListValue> users = store.UsersFor(origin);
  if (users->GetSize() > 0) {
    static const std::string fill = ReadUiFile("js/password-fill.js");
    if (!fill.empty()) {
      CefRefPtr<CefValue> v = CefValue::Create();
      v->SetList(users);
      frame->ExecuteJavaScript(fill + "(" + CefWriteJSON(v, JSON_WRITER_DEFAULT).ToString() + ");",
                               "andromeda://ui/js/password-fill.js", 0);
    }
  }
  // "Ir e ingresar" desde andromeda://passwords.
  auto it = pending_login_.find(tab_id);
  if (it != pending_login_.end()) {
    Store::Credential c;
    if (store.GetCredential(it->second.first, c) && c.origin == origin) {
      FillPassword(frame, c.id, /*submit=*/true);
      pending_login_.erase(it);
    } else if (--it->second.second <= 0) {
      pending_login_.erase(it);
    }
  }
}

void Client::FillPassword(CefRefPtr<CefFrame> frame, int id, bool submit) {
  Store::Credential c;
  if (!Store::Get().GetCredential(id, c)) return;
  CefRefPtr<CefDictionaryValue> d = CefDictionaryValue::Create();
  d->SetString("user", c.user);
  d->SetString("pass", Store::Get().RevealPassword(id));
  d->SetBool("submit", submit);
  // Se reintenta unos segundos: muchos formularios se crean después de cargar.
  frame->ExecuteJavaScript(
      "(function(d,n){function go(){if(window.__andromedaFill&&window.__andromedaFill(d))return;"
      "if(n-->0)setTimeout(go,300);}go();})(" + Json(d) + ",20);",
      "andromeda://ui/js/password-fill.js", 0);
  Store::Get().MarkUsed(id, frame->GetURL().ToString());
}

void Client::ShowErrorPage(CefRefPtr<CefFrame> frame, const std::string& type, int code,
                           const std::string& name, const std::string& url) {
  static const std::string script = ReadUiFile("js/error-page.js");
  if (script.empty()) return;
  CefRefPtr<CefDictionaryValue> d = CefDictionaryValue::Create();
  d->SetString("type", type);
  d->SetInt("code", code);
  d->SetString("name", name);
  d->SetString("url", url);
  frame->ExecuteJavaScript(script + "(" + Json(d) + ");", "andromeda://ui/js/error-page.js", 0);
}

void Client::OnAddressChange(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame> frame,
                             const CefString& url) {
  if (!frame->IsMain()) return;
  MainWindow* w = Browser::Get().WindowFor(browser);
  Tab* t = w ? w->FindByBrowser(browser) : nullptr;
  if (!t) return;
  const std::string u = url.ToString();
  if (u.rfind("chrome-error://", 0) == 0) return;  // se mantiene la URL que falló
  // El código fuente se informa sin el prefijo: se conserva "view-source:".
  if (t->url.rfind("view-source:", 0) == 0 && t->url.compare(12, std::string::npos, u) == 0) return;
  if (HostOf(u) != HostOf(t->url) || t->favicon.empty())
    t->favicon = Store::Get().FaviconUrl(HostOf(u));
  t->url = u;
  w->PushState();
}

void Client::OnTitleChange(CefRefPtr<CefBrowser> browser, const CefString& title) {
  MainWindow* w = Browser::Get().WindowFor(browser);
  Tab* t = w ? w->FindByBrowser(browser) : nullptr;
  if (!t) return;
  t->title = title.ToString();
  if (t->url.rfind("http", 0) == 0) Store::Get().UpdateTitle(t->url, t->title);
  if (w->Active() == t) w->SetTitle(t->title);
  w->PushState();
}

bool Client::OnConsoleMessage(CefRefPtr<CefBrowser> browser, cef_log_severity_t,
                              const CefString& message, const CefString&, int) {
  // Botón "Ver respuesta original del servidor" de la página de error HTTP.
  if (message == "andromeda:show-original") {
    MainWindow* w = Browser::Get().WindowFor(browser);
    if (w && w->FindByBrowser(browser)) {
      Browser::Get().AllowOriginalOnce(browser->GetIdentifier());
      browser->Reload();
    }
    return true;
  }
  // Inicio de sesión detectado por password-capture.js.
  const std::string msg = message.ToString();
  if (msg.rfind("andromeda:pw:", 0) == 0) {
    MainWindow* w = Browser::Get().WindowFor(browser);
    if (!w || !w->FindByBrowser(browser) || !Settings::Get().GetBool("save_passwords")) return true;
    CefRefPtr<CefValue> v = CefParseJSON(msg.substr(13), JSON_PARSER_RFC);
    if (!v || v->GetType() != VTYPE_DICTIONARY) return true;
    // El origen sale de la URL real de la pestaña, nunca del mensaje.
    const std::string page = browser->GetMainFrame()->GetURL().ToString();
    const std::string origin = Store::OriginOf(page);
    if (origin.empty()) return true;
    const std::string user = v->GetDictionary()->GetString("user").ToString();
    const std::string pass = v->GetDictionary()->GetString("pass").ToString();
    if (pass.empty() || Store::Get().HasPassword(origin, user, pass)) return true;
    bool exists = false;
    auto users = Store::Get().UsersFor(origin);
    for (size_t i = 0; i < users->GetSize(); ++i)
      if (users->GetDictionary(i)->GetString("user").ToString() == user) exists = true;
    pending_pw_ = {origin, page, user, pass};
    CefRefPtr<CefDictionaryValue> d = CefDictionaryValue::Create();
    d->SetString("origin", origin);
    d->SetString("user", user);
    d->SetBool("update", exists);
    w->SendCommand("password-prompt", Json(d));
    return true;
  }
  // Selector de captura (screenshot-picker.js): solo vale con el nonce que generó el navegador.
  if (msg.rfind("andromeda:shot:", 0) == 0) {
    auto it = pending_shot_.find(browser->GetIdentifier());
    if (it == pending_shot_.end()) return true;
    CefRefPtr<CefValue> v = CefParseJSON(msg.substr(15), JSON_PARSER_RFC);
    if (!v || v->GetType() != VTYPE_DICTIONARY) return true;
    CefRefPtr<CefDictionaryValue> d = v->GetDictionary();
    if (d->GetString("nonce").ToString() != it->second) return true;
    pending_shot_.erase(it);
    const std::string mode = d->GetString("mode").ToString();
    MainWindow* w = Browser::Get().WindowFor(browser);
    if (mode == "gallery") {
      if (w) w->NewTab("andromeda://screenshots/");
    } else if (mode == "visible") {
      CaptureScreenshot(browser, mode, nullptr);
    } else if (mode == "full" || mode == "crop") {
      // Valores numéricos de JSON: pueden llegar como int o double.
      CefRefPtr<CefDictionaryValue> clip = CefDictionaryValue::Create();
      for (const char* k : {"x", "y", "w", "h"}) {
        const double n = d->GetType(k) == VTYPE_INT ? d->GetInt(k)
                         : d->GetType(k) == VTYPE_DOUBLE ? d->GetDouble(k) : 0;
        clip->SetDouble(k, n);
      }
      CaptureScreenshot(browser, mode, clip);
    }
    return true;
  }
  // El usuario eligió una cuenta en la lista del formulario (password-fill.js).
  if (msg.rfind("andromeda:pwfill:", 0) == 0) {
    MainWindow* w = Browser::Get().WindowFor(browser);
    if (!w || !w->FindByBrowser(browser)) return true;
    const int id = std::atoi(msg.c_str() + 17);
    Store::Credential c;
    // Solo se completa si la contraseña pertenece al sitio que está abierto.
    if (Store::Get().GetCredential(id, c) &&
        c.origin == Store::OriginOf(browser->GetMainFrame()->GetURL().ToString()))
      FillPassword(browser->GetMainFrame(), id, /*submit=*/false);
    return true;
  }
  return false;
}

bool Client::OnPreKeyEvent(CefRefPtr<CefBrowser> browser, const CefKeyEvent& e,
                           CefEventHandle, bool*) {
  MainWindow* w = Browser::Get().WindowFor(browser);
  if (!w) return false;
  const int k = e.windows_key_code;
  const bool ctrl = e.modifiers & EVENTFLAG_CONTROL_DOWN;
  const bool shift = e.modifiers & EVENTFLAG_SHIFT_DOWN;
  const bool alt = e.modifiers & EVENTFLAG_ALT_DOWN;

  // Alt sola (apretar y soltar sin otra tecla): muestra u oculta la barra de menú.
  if (k == 0x12) {  // VK_MENU
    if (e.type == KEYEVENT_RAWKEYDOWN) alt_alone_ = !ctrl && !shift;
    if (e.type == KEYEVENT_KEYUP && alt_alone_) {
      alt_alone_ = false;
      if (Settings::Get().GetString("menubar") != "never") w->SendCommand("menubar-toggle");
    }
    return false;
  }
  if (e.type == KEYEVENT_RAWKEYDOWN) alt_alone_ = false;
  if (e.type != KEYEVENT_RAWKEYDOWN) return false;

  Tab* t = w->Active();
  CefRefPtr<CefBrowser> tb = t ? t->browser : nullptr;

  if (ctrl && !alt) {
    switch (k) {
      case 'T': RunCommand(w, CMD_NEW_TAB); return true;
      case 'N': RunCommand(w, CMD_NEW_WINDOW); return true;
      case 'W': RunCommand(w, shift ? CMD_CLOSE_WINDOW : CMD_CLOSE_TAB); return true;
      case 'Q': RunCommand(w, CMD_QUIT); return true;
      case 'L': w->SendCommand("focus-url"); return true;
      case 'F': w->SendCommand("find"); return true;
      case 'R': if (tb) shift ? tb->ReloadIgnoreCache() : tb->Reload(); return true;
      case 0x09: w->SelectRelative(shift ? -1 : 1); return true;          // Tab
      case 0x21: w->SelectRelative(-1); return true;                       // RePág
      case 0x22: w->SelectRelative(1); return true;                        // AvPág
      case 0xBB: case 0x6B: w->ZoomStep(1); return true;                   // +
      case 0xBD: case 0x6D: w->ZoomStep(-1); return true;                  // -
      case '0': case 0x60: w->ZoomStep(0); return true;                    // 0
      case 'I': RunCommand(w, shift ? CMD_DEVTOOLS : CMD_PAGE_INFO); return true;
      case 'P': if (shift) w->NewTab("andromeda://setup/"); else RunCommand(w, CMD_PRINT); return true;
      case 'S': RunCommand(w, shift ? CMD_SCREENSHOT : CMD_SAVE_PDF); return true;
      case 'U': RunCommand(w, CMD_VIEW_SOURCE); return true;
      case 'E': if (shift) { RunCommand(w, CMD_TOGGLE_WEIGHT); return true; } return false;
      case 'H': RunCommand(w, CMD_HISTORY); return true;
      case 'D': RunCommand(w, CMD_TOGGLE_BOOKMARK); return true;
      case 'O': RunCommand(w, shift ? CMD_BOOKMARKS : CMD_OPEN_FILE); return true;
    }
  }
  if (alt && !ctrl) {
    if (k == 0x25 && tb) { tb->GoBack(); return true; }     // Alt+←
    if (k == 0x27 && tb) { tb->GoForward(); return true; }  // Alt+→
    if (k == 0x24) { w->Navigate(kNewTabUrl); return true; }  // Alt+Inicio
    // Alt+letra: abre ese menú de la barra de menú.
    static const std::map<int, const char*> kMenus = {
        {'A', "file"}, {'E', "edit"}, {'V', "view"}, {'H', "history"},
        {'F', "bookmarks"}, {'R', "tools"}, {'Y', "help"}};
    auto it = kMenus.find(k);
    if (it != kMenus.end() && !shift && Settings::Get().GetString("menubar") != "never") {
      CefRefPtr<CefDictionaryValue> d = CefDictionaryValue::Create();
      d->SetString("name", it->second);
      w->SendCommand("menubar-open", Json(d));
      return true;
    }
  }
  if (!ctrl && !alt) {
    if (k == 0x74 && tb) { tb->Reload(); return true; }  // F5
    if (k == 0x7B && tb) {                                // F12
      if (tb->GetHost()->HasDevTools()) tb->GetHost()->CloseDevTools();
      else OpenDevTools(tb);
      return true;
    }
    if (k == 0x7A) { RunCommand(w, CMD_FULLSCREEN); return true; }  // F11
  }
  return false;
}

void Client::OnFindResult(CefRefPtr<CefBrowser> browser, int, int count, const CefRect&, int active,
                          bool) {
  if (MainWindow* w = Browser::Get().WindowFor(browser)) {
    CefRefPtr<CefDictionaryValue> d = CefDictionaryValue::Create();
    d->SetInt("count", count);
    d->SetInt("active", active);
    w->SendCommand("find-result", Json(d));
  }
}

bool Client::OnBeforeBrowse(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame> frame,
                            CefRefPtr<CefRequest> request, bool, bool) {
  router_->OnBeforeBrowse(browser, frame);
  const std::string target = request->GetURL().ToString();
  if (!IsInternalUrl(target)) return false;
  // Páginas internas: solo desde el propio navegador, otra página interna,
  // historial (atrás/adelante/recargar) o una pestaña recién creada.
  if (Browser::Get().ConsumeInternalAllowance(browser->GetIdentifier())) return false;
  const std::string current = frame->GetURL().ToString();
  if (current.empty() || current == "about:blank" || IsInternalUrl(current)) return false;
  const int tt = request->GetTransitionType();
  if ((tt & TT_FORWARD_BACK_FLAG) || (tt & TT_SOURCE_MASK) == TT_RELOAD) return false;
  return true;  // bloqueada
}

CefRefPtr<CefResourceRequestHandler> Client::GetResourceRequestHandler(
    CefRefPtr<CefBrowser>, CefRefPtr<CefFrame>, CefRefPtr<CefRequest>, bool, bool,
    const CefString&, bool&) {
  return this;
}

void Client::OnRenderProcessTerminated(CefRefPtr<CefBrowser> browser, TerminationStatus, int,
                                       const CefString&) {
  router_->OnRenderProcessTerminated(browser);
}

CefResourceRequestHandler::ReturnValue Client::OnBeforeResourceLoad(
    CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame> frame, CefRefPtr<CefRequest> request,
    CefRefPtr<CefCallback>) {
  // Peso del sitio: una carga nueva del documento principal reinicia la cuenta, y en el
  // modo "sin multimedia" se bloquean imágenes y videos.
  if (browser) {
    const int bid = browser->GetIdentifier();
    const cef_resource_type_t type = request->GetResourceType();
    if (type == RT_MAIN_FRAME) Weights::Get().StartPage(bid);
    else if (Weights::IsMediaType(type) && Weights::Get().NoMedia(bid)) {
      Weights::Get().Blocked(bid);
      return RV_CANCEL;
    }
  }
  Settings& s = Settings::Get();
  if (s.send_gpc) {
    request->SetHeaderByName("Sec-GPC", "1", true);
    request->SetHeaderByName("DNT", "1", true);
  }
  if (s.https_only && request->GetResourceType() == RT_MAIN_FRAME) {
    const std::string url = request->GetURL().ToString();
    CefURLParts parts;
    if (url.rfind("http://", 0) == 0 && CefParseURL(url, parts) &&
        !IsLocalHost(CefString(&parts.host).ToString())) {
      request->SetURL("https://" + url.substr(7));
    }
  }
  return RV_CONTINUE;
}

bool Client::OnResourceResponse(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame>,
                                CefRefPtr<CefRequest> request, CefRefPtr<CefResponse> response) {
  if (browser && request->GetResourceType() == RT_MAIN_FRAME) {
    std::lock_guard<std::mutex> g(status_lock_);
    main_status_[browser->GetIdentifier()] = response->GetStatus();
  }
  return false;
}

void Client::OnResourceLoadComplete(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame>,
                                    CefRefPtr<CefRequest> request,
                                    CefRefPtr<CefResponse> response, URLRequestStatus status,
                                    int64_t received) {
  if (!browser || status == UR_CANCELED) return;
  const std::string url = request->GetURL().ToString();
  if (url.rfind("andromeda:", 0) == 0 || url.rfind("devtools:", 0) == 0) return;
  const std::string mime = response ? response->GetMimeType().ToString() : "";
  const int bid = browser->GetIdentifier();
  Weights::Get().Add(bid, Weights::CategoryFor(request->GetResourceType(), mime), received, url);
  CefPostTask(TID_UI, base::BindOnce(
                          [](CefRefPtr<Client> c, int bid) { c->ScheduleWeightPush(bid); },
                          CefRefPtr<Client>(this), bid));
}

void Client::ScheduleWeightPush(int bid) {
  // Como mucho una actualización cada 400 ms por pestaña.
  if (!weight_push_pending_.insert(bid).second) return;
  CefPostDelayedTask(TID_UI, base::BindOnce(
                                 [](CefRefPtr<Client> c, int bid) {
                                   c->weight_push_pending_.erase(bid);
                                   c->PushWeight(bid);
                                 },
                                 CefRefPtr<Client>(this), bid),
                     400);
}

void Client::PushWeight(int bid) {
  if (!Settings::Get().GetBool("weightbar")) return;
  MainWindow* w = Browser::Get().WindowForBrowserId(bid);
  if (!w) return;
  Tab* t = w->Active();
  if (!t || !t->browser || t->browser->GetIdentifier() != bid) return;
  CefRefPtr<CefDictionaryValue> d = Weights::Get().Stats(bid, false);
  d->SetString("url", t->url);
  w->SendCommand("weight", Json(d));
}

int Client::HttpStatus(int bid) {
  std::lock_guard<std::mutex> g(status_lock_);
  auto it = main_status_.find(bid);
  return it == main_status_.end() ? 0 : it->second;
}

namespace {
// Recibe el favicon descargado y lo guarda por host.
class FaviconDone : public CefDownloadImageCallback {
 public:
  explicit FaviconDone(std::string host) : host_(std::move(host)) {}
  void OnDownloadImageFinished(const CefString&, int, CefRefPtr<CefImage> image) override {
    if (!image || image->IsEmpty()) return;
    int w = 0, h = 0;
    CefRefPtr<CefBinaryValue> png = image->GetAsPNG(2.0f, true, w, h);
    if (!png) png = image->GetAsPNG(1.0f, true, w, h);
    if (!png) return;
    std::string data(png->GetSize(), '\0');
    png->GetData(&data[0], data.size(), 0);
    Store::Get().SetFavicon(host_, data);
    // Todas las pestañas de ese sitio muestran el icono nuevo.
    const std::string url = Store::Get().FaviconUrl(host_);
    for (MainWindow* win : Browser::Get().Windows()) win->UpdateFavicon(host_, url);
  }

 private:
  std::string host_;
  IMPLEMENT_REFCOUNTING(FaviconDone);
};
}  // namespace

void Client::OnFaviconURLChange(CefRefPtr<CefBrowser> browser,
                                const std::vector<CefString>& icon_urls) {
  MainWindow* w = Browser::Get().WindowFor(browser);
  Tab* t = w ? w->FindByBrowser(browser) : nullptr;
  if (!t || icon_urls.empty()) return;
  const std::string host = HostOf(browser->GetMainFrame()->GetURL().ToString());
  if (host.empty() || t->url.rfind("http", 0) != 0) return;
  // Se pide el icono más grande hasta 64 px; al llegar se actualizan las pestañas.
  browser->GetHost()->DownloadImage(icon_urls[0], true, 64, false, new FaviconDone(host));
}

void Client::OnBeforeContextMenu(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame>,
                                 CefRefPtr<CefContextMenuParams> params,
                                 CefRefPtr<CefMenuModel> model) {
  BuildContextMenu(browser, params, model);
}

bool Client::OnContextMenuCommand(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame>,
                                  CefRefPtr<CefContextMenuParams> params, int command_id,
                                  EventFlags) {
  return RunContextCommand(browser, params, command_id);
}

bool Client::OnBeforeDownload(CefRefPtr<CefBrowser>, CefRefPtr<CefDownloadItem>,
                              const CefString& suggested_name,
                              CefRefPtr<CefBeforeDownloadCallback> callback) {
  // Se pregunta dónde guardar, empezando en la carpeta de descargas.
  callback->Continue(UserDir("DOWNLOAD", "Downloads") + "/" + suggested_name.ToString(), true);
  return true;
}

void Client::OnDownloadUpdated(CefRefPtr<CefBrowser> browser, CefRefPtr<CefDownloadItem> item,
                               CefRefPtr<CefDownloadItemCallback>) {
  if (!item->IsComplete()) return;
  MainWindow* w = Browser::Get().WindowFor(browser);
  if (!w) w = Browser::Get().main();
  if (!w) return;
  CefRefPtr<CefDictionaryValue> d = CefDictionaryValue::Create();
  d->SetString("text", "Descarga completa: " + item->GetFullPath().ToString());
  w->SendCommand("toast", Json(d));
}

// Temas propios: código fuente, listados de directorios y DevTools.
void Client::ApplyPageThemes(CefRefPtr<CefBrowser>, CefRefPtr<CefFrame> frame,
                             const std::string& url) {
  Settings& s = Settings::Get();
  auto inject_css = [&](const std::string& css, const char* id) {
    if (css.empty()) return;
    frame->ExecuteJavaScript(
        "(function(c){var s=document.getElementById('" + std::string(id) +
            "')||document.createElement('style');s.id='" + id +
            "';s.textContent=c;(document.head||document.documentElement).appendChild(s);})(" +
            JsonString(css) + ");",
        "andromeda://ui/", 0);
  };
  if (url.rfind("view-source:", 0) == 0) {
    if (s.GetBool("theme_viewsource")) inject_css(ReadUiFile("css/view-source.css"), "andromeda-vs");
  } else if (url.rfind("devtools://", 0) == 0) {
    if (s.GetBool("theme_devtools")) {
      // DevTools en modo oscuro (una sola vez: se guarda en sus preferencias) y con la paleta.
      frame->ExecuteJavaScript(
          "try{if(!document.documentElement.classList.contains('theme-with-dark-background')"
          "&&!sessionStorage.andromedaDark&&window.InspectorFrontendHost){sessionStorage."
          "andromedaDark=1;InspectorFrontendHost.setPreference('uiTheme','\\\"dark\\\"');"
          "location.reload();}}catch(e){}",
          url, 0);
      inject_css(ReadUiFile("css/devtools.css"), "andromeda-dt");
    }
  } else if (url.rfind("http", 0) == 0 || url.rfind("file:", 0) == 0) {
    if (s.GetBool("theme_dirlist")) {
      static const std::string js = ReadUiFile("js/dirlist.js");
      if (!js.empty()) frame->ExecuteJavaScript(js, "andromeda://ui/js/dirlist.js", 0);
    }
  }
}

void Client::TakeScreenshot(CefRefPtr<CefBrowser> browser) {
  static const std::string picker = ReadUiFile("js/screenshot-picker.js");
  if (picker.empty()) { CaptureScreenshot(browser, "visible", nullptr); return; }
  // Nonce aleatorio: solo el selector inyectado por el navegador puede pedir la captura.
  unsigned char raw[16];
  std::ifstream rnd("/dev/urandom", std::ios::binary);
  rnd.read(reinterpret_cast<char*>(raw), sizeof(raw));
  static const char kHex[] = "0123456789abcdef";
  std::string nonce;
  for (unsigned char c : raw) { nonce += kHex[c >> 4]; nonce += kHex[c & 15]; }
  pending_shot_[browser->GetIdentifier()] = nonce;
  CefRefPtr<CefDictionaryValue> d = CefDictionaryValue::Create();
  d->SetString("nonce", nonce);
  browser->GetMainFrame()->ExecuteJavaScript(picker + "(" + Json(d) + ");",
                                             "andromeda://ui/js/screenshot-picker.js", 0);
  browser->GetHost()->SetFocus(true);
}

void Client::CaptureScreenshot(CefRefPtr<CefBrowser> browser, const std::string& mode,
                               CefRefPtr<CefDictionaryValue> clip) {
  static int next_id = 1000;
  const int id = ++next_id;
  MainWindow* w = Browser::Get().WindowFor(browser);
  Tab* t = w ? w->FindByBrowser(browser) : nullptr;
  CefRefPtr<ScreenshotObserver> obs = new ScreenshotObserver(
      id, browser->GetIdentifier(), browser->GetMainFrame()->GetURL().ToString(),
      t ? t->title : "", mode);
  obs->set_registration(browser->GetHost()->AddDevToolsMessageObserver(obs));
  CefRefPtr<CefDictionaryValue> params = CefDictionaryValue::Create();
  params->SetString("format", "png");
  if (clip) {
    CefRefPtr<CefDictionaryValue> c = CefDictionaryValue::Create();
    c->SetDouble("x", std::max(0.0, clip->GetDouble("x")));
    c->SetDouble("y", std::max(0.0, clip->GetDouble("y")));
    c->SetDouble("width", std::clamp(clip->GetDouble("w"), 1.0, 16000.0));
    c->SetDouble("height", std::clamp(clip->GetDouble("h"), 1.0, 16000.0));
    c->SetDouble("scale", 1);
    params->SetDictionary("clip", c);
    params->SetBool("captureBeyondViewport", true);
  } else {
    params->SetBool("captureBeyondViewport", false);
  }
  browser->GetHost()->ExecuteDevToolsMethod(id, "Page.captureScreenshot", params);
}

bool Client::OnQuery(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame> frame, int64_t,
                     const CefString& request, bool, CefRefPtr<Callback> callback) {
  // Solo las páginas andromeda:// pueden hablar con el navegador.
  if (!IsInternalUrl(frame->GetURL().ToString())) {
    callback->Failure(403, "solo para páginas internas");
    return true;
  }
  CefRefPtr<CefValue> parsed = CefParseJSON(request, JSON_PARSER_RFC);
  if (!parsed || parsed->GetType() != VTYPE_DICTIONARY) {
    callback->Failure(400, "petición inválida");
    return true;
  }
  CefRefPtr<CefDictionaryValue> msg = parsed->GetDictionary();
  const std::string cmd = msg->GetString("cmd").ToString();
  CefRefPtr<CefDictionaryValue> args = msg->GetDictionary("args");
  if (!args) args = CefDictionaryValue::Create();

  Browser& app = Browser::Get();
  if (cmd == "splash.done") {
    CefPostTask(TID_UI, base::BindOnce([] { Browser::Get().OnSplashDone(); }));
    callback->Success("");
    return true;
  }

  Settings& settings = Settings::Get();
  if (cmd == "settings.get") {
    callback->Success(Json(settings.ToDictionary()));
    return true;
  }
  if (cmd == "settings.set") {
    settings.Merge(args);
    app.ApplyPrivacyPreferences();
    // Las ventanas actualizan menús, botones y barras al instante.
    app.Broadcast("settings", Json(settings.ToDictionary()));
    callback->Success("true");
    return true;
  }
  // Información de la página (ventana andromeda://pageinfo).
  if (HandlePageInfoQuery(cmd, args, callback)) return true;
  if (cmd == "app.about") {
    CefRefPtr<CefDictionaryValue> d = CefDictionaryValue::Create();
    d->SetString("Versión", kVersion);
    d->SetString("Motor", "CEF " CEF_VERSION);
    d->SetString("Configuración", Settings::ConfigDir());
    d->SetString("Perfil", Settings::ProfileDir());
    callback->Success(Json(d));
    return true;
  }

  // Historial, favoritos y contraseñas (desde las páginas internas).
  Store& store = Store::Get();
  auto reply = [&](CefRefPtr<CefListValue> list) {
    CefRefPtr<CefValue> v = CefValue::Create();
    v->SetList(list);
    callback->Success(CefWriteJSON(v, JSON_WRITER_DEFAULT));
  };
  if (cmd == "history.list") {
    reply(store.History(args->GetString("q").ToString(),
                        args->HasKey("limit") ? args->GetInt("limit") : 500));
    return true;
  }
  if (cmd == "history.top") {
    reply(store.TopSites(args->HasKey("limit") ? args->GetInt("limit") : 8));
    return true;
  }
  if (cmd == "history.remove") { store.RemoveVisit(args->GetDouble("time")); callback->Success("true"); return true; }
  if (cmd == "history.clear") { store.ClearHistory(); callback->Success("true"); return true; }
  if (cmd == "bookmarks.list") { reply(store.Bookmarks()); return true; }
  if (cmd == "bookmarks.add") {
    store.AddBookmark(args->GetString("url").ToString(), args->GetString("title").ToString());
    callback->Success("true");
    return true;
  }
  if (cmd == "bookmarks.remove") {
    store.RemoveBookmark(args->GetString("url").ToString());
    for (MainWindow* mw : app.Windows()) mw->PushState();
    callback->Success("true");
    return true;
  }
  if (cmd == "passwords.list") { reply(store.Passwords()); return true; }
  if (cmd == "passwords.reveal") {
    callback->Success(JsonString(store.RevealPassword(args->GetInt("id"))));
    return true;
  }
  if (cmd == "passwords.history") { reply(store.PasswordHistory(args->GetInt("id"))); return true; }
  if (cmd == "passwords.revealPrevious") {
    callback->Success(JsonString(store.RevealPrevious(args->GetInt("id"), args->GetInt("index"))));
    return true;
  }
  if (cmd == "passwords.update") {
    const bool ok = store.UpdatePassword(args->GetInt("id"), args->GetString("user").ToString(),
                                         args->GetString("pass").ToString());
    ok ? callback->Success("true") : callback->Failure(400, "No se pudo guardar");
    return true;
  }
  if (cmd == "passwords.add") {
    const std::string r = store.SavePassword(args->GetString("url").ToString(),
                                             args->GetString("user").ToString(),
                                             args->GetString("pass").ToString(), "creada");
    r.empty() ? callback->Failure(400, "Dirección o contraseña inválida, o ya existe igual")
              : callback->Success(JsonString(r));
    return true;
  }
  if (cmd == "passwords.report") { reply(store.PasswordsForReport()); return true; }
  if (cmd == "passwords.export") {
    const std::string format = args->GetString("format").ToString() == "json" ? "json" : "csv";
    const std::string def = UserDir("DOWNLOAD", "Downloads") + "/andromeda-contraseñas-" + Today() + "." + format;
    CefRefPtr<Callback> cb = callback;
    browser->GetHost()->RunFileDialog(
        FILE_DIALOG_SAVE, "Exportar contraseñas", def, {"." + format},
        new FileDialog([cb, format](std::string path) {
          if (path.empty()) { cb->Failure(499, "cancelado"); return; }
          WritePrivateFile(path, Store::Get().ExportPasswords(format))
              ? cb->Success(JsonString(path)) : cb->Failure(500, "No se pudo escribir el archivo");
        }, "." + format));
    return true;
  }
  if (cmd == "passwords.import") {
    CefRefPtr<Callback> cb = callback;
    browser->GetHost()->RunFileDialog(
        FILE_DIALOG_OPEN, "Importar contraseñas", UserDir("DOWNLOAD", "Downloads") + "/",
        {".csv", ".json"},
        new FileDialog([cb](std::string path) {
          if (path.empty()) { cb->Failure(499, "cancelado"); return; }
          std::ifstream in(path, std::ios::binary);
          std::string data((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
          cb->Success(Json(Store::Get().ImportPasswords(data)));
        }));
    return true;
  }
  if (cmd == "page.pdf") {
    // Guarda la página interna que lo pide (por ejemplo, el informe) como PDF A4.
    std::string name = args->GetString("name").ToString();
    if (name.empty()) name = "andromeda-" + Today() + ".pdf";
    CefRefPtr<Callback> cb = callback;
    CefRefPtr<CefBrowser> target = browser;
    browser->GetHost()->RunFileDialog(
        FILE_DIALOG_SAVE, "Guardar PDF", UserDir("DOCUMENTS", "Documents") + "/" + name, {".pdf"},
        new FileDialog([cb, target](std::string path) {
          if (path.empty()) { cb->Failure(499, "cancelado"); return; }
          CefPdfPrintSettings ps;
          ps.paper_width = 8.27;    // A4 en pulgadas
          ps.paper_height = 11.69;
          ps.print_background = 1;
          ps.prefer_css_page_size = 1;
          ps.margin_type = PDF_PRINT_MARGIN_NONE;
          target->GetHost()->PrintToPDF(path, ps, new PdfDone([cb](std::string p, bool ok) {
            if (ok) chmod(p.c_str(), 0600);
            ok ? cb->Success(JsonString(p)) : cb->Failure(500, "No se pudo generar el PDF");
          }));
        }, ".pdf"));
    return true;
  }
  if (cmd == "screenshots.list") { reply(store.Screenshots()); return true; }
  if (cmd == "screenshots.remove") {
    if (auto files = args->GetList("files"))
      for (size_t i = 0; i < files->GetSize(); ++i) store.RemoveScreenshot(files->GetString(i).ToString());
    callback->Success("true");
    return true;
  }
  if (cmd == "screenshots.folder") {
    const std::string dir = Store::ScreenshotsDir();
    std::error_code ec;
    std::filesystem::create_directories(dir, ec);
    // Sin shell: la ruta va como argumento directo de xdg-open.
    pid_t pid;
    char* argv[] = {const_cast<char*>("xdg-open"), const_cast<char*>(dir.c_str()), nullptr};
    if (posix_spawnp(&pid, "xdg-open", nullptr, nullptr, argv, environ) == 0)
      std::thread([pid] { int st; waitpid(pid, &st, 0); }).detach();  // sin zombis
    callback->Success("true");
    return true;
  }
  if (cmd == "passwords.remove") { store.RemovePassword(args->GetInt("id")); callback->Success("true"); return true; }

  MainWindow* w = app.WindowFor(browser);
  if (!w) w = app.main();
  if (!w) {
    callback->Failure(503, "ventana no disponible");
    return true;
  }
  // Pestaña destino: la activa si el pedido viene de la interfaz; si no, la propia.
  Tab* t = w->IsShell(browser) ? w->Active() : w->FindByBrowser(browser);
  CefRefPtr<CefBrowser> tb = t ? t->browser : nullptr;

  if (cmd == "shell.ready") w->OnShellReady();
  else if (cmd == "tab.new") w->NewTab(args->GetString("url").ToString());
  else if (cmd == "window.new") app.NewWindow(args->HasKey("url") ? args->GetString("url").ToString() : kNewTabUrl);
  else if (cmd == "menu.show") w->ShowAppMenu(args->GetString("name").ToString(), args->GetInt("x"), args->GetInt("y"));
  else if (cmd == "command") {
    // Por nombre, para no depender de los números en la interfaz.
    static const std::map<std::string, int> kNames = {
        {"toggle-weight", CMD_TOGGLE_WEIGHT}, {"devtools", CMD_DEVTOOLS},
        {"view-source", CMD_VIEW_SOURCE},     {"print", CMD_PRINT},
        {"save-pdf", CMD_SAVE_PDF},           {"new-window", CMD_NEW_WINDOW},
        {"page-info", CMD_PAGE_INFO},         {"open-file", CMD_OPEN_FILE}};
    auto it = kNames.find(args->GetString("name").ToString());
    if (it != kNames.end()) RunCommand(w, it->second);
  }
  else if (cmd == "page.info" && t) OpenPageInfo(t->id, args->GetString("section").ToString());
  else if (cmd == "weight.reload" && tb) {
    const std::string mode = args->GetString("mode").ToString();
    Weights::Get().SetNoMediaNext(tb->GetIdentifier(), mode == "nomedia");
    mode == "normal" ? tb->Reload() : tb->ReloadIgnoreCache();
  } else if (cmd == "weight.get" && tb) {
    PushWeight(tb->GetIdentifier());
  } else if (cmd == "tab.drop") {
    // Pestaña soltada en la barra de pestañas de esta ventana (de esta u otra ventana).
    const int id = args->GetInt("tab");
    const int index = args->GetInt("index");
    MainWindow* owner = nullptr;
    if (app.FindTab(id, &owner) && owner) {
      if (owner == w) {
        w->MoveTab(id, index);
      } else {
        Tab moved;
        if (owner->DetachTab(id, moved)) w->AttachTab(moved, index);
      }
    }
  } else if (cmd == "tab.dragout") {
    // Pestaña soltada fuera de las barras de pestañas: otra ventana o una ventana nueva.
    const int id = args->GetInt("tab");
    const int x = args->GetInt("x"), y = args->GetInt("y");
    MainWindow* owner = nullptr;
    if (app.FindTab(id, &owner) && owner) {
      MainWindow* target = nullptr;
      for (MainWindow* x2 : app.Windows()) {
        const CefRect r = x2->ScreenBounds();
        if (x >= r.x && x < r.x + r.width && y >= r.y && y < r.y + r.height) target = x2;
      }
      if (target == owner) {
        // soltada dentro de su propia ventana: no se mueve
      } else if (target) {
        Tab moved;
        if (owner->DetachTab(id, moved)) target->AttachTab(moved);
      } else if (owner->TabCount() > 1) {
        app.NewWindowWithTab(id, x, y);
      }
    }
  }
  else if (cmd == "tab.close") w->CloseTab(args->GetInt("id"));
  else if (cmd == "tab.select") w->SelectTab(args->GetInt("id"));
  else if (cmd == "nav.go") {
    const std::string url = args->GetString("url").ToString();
    if (t && w->Active() != t) w->SelectTab(t->id);
    if (!url.empty()) w->Navigate(url);
  } else if (cmd == "nav.back" && tb) tb->GoBack();
  else if (cmd == "nav.forward" && tb) tb->GoForward();
  else if (cmd == "nav.reload" && tb) tb->Reload();
  else if (cmd == "nav.stop" && tb) tb->StopLoad();
  else if (cmd == "zoom.reset") w->ZoomStep(0);
  else if (cmd == "find.start" && tb) {
    tb->GetHost()->Find(args->GetString("text"), args->GetBool("forward"),
                        args->GetBool("matchCase"), args->GetBool("findNext"));
  } else if (cmd == "find.stop" && tb) tb->GetHost()->StopFinding(true);
  else if (cmd == "ui.height") w->SetShellHeight(args->GetInt("px"));
  else if (cmd == "page.screenshot" && tb) TakeScreenshot(tb);
  else if (cmd == "devtools.open" && tb)
    OpenDevTools(tb);
  else if (cmd == "data.clear") app.ClearBrowsingData(tb ? tb : browser);
  else if (cmd == "bookmark.toggle") {
    if (t && t->url.rfind("http", 0) == 0) Store::Get().ToggleBookmark(t->url, t->title);
    w->PushState();
  } else if (cmd == "password.save") {
    if (!pending_pw_.pass.empty())
      Store::Get().SavePassword(pending_pw_.url, pending_pw_.user, pending_pw_.pass);
    pending_pw_ = {};
  } else if (cmd == "screenshots.open") {
    const std::string f = args->GetString("file").ToString();
    if (!f.empty() && f.find('/') == std::string::npos) w->NewTab("andromeda://shots/" + f);
  } else if (cmd == "passwords.go") {
    Store::Credential c;
    if (Store::Get().GetCredential(args->GetInt("id"), c)) {
      const int tab = w->NewTab(c.url.empty() ? c.origin : c.url);
      pending_login_[tab] = {c.id, 4};
    }
  } else if (cmd == "password.dismiss") {
    pending_pw_ = {};
  }
  else {
    callback->Failure(404, "comando desconocido: " + cmd);
    return true;
  }
  callback->Success("true");
  return true;
}

}  // namespace andromeda

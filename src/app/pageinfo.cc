#include "app/pageinfo.h"

#include <algorithm>
#include <chrono>
#include <openssl/evp.h>

#include "include/cef_cookie.h"
#include "include/cef_image.h"
#include "include/cef_parser.h"
#include "include/cef_request_context.h"
#include "include/views/cef_browser_view.h"
#include "include/views/cef_fill_layout.h"
#include "include/views/cef_window.h"
#include "include/wrapper/cef_closure_task.h"
#include "include/base/cef_callback.h"

#include "app/browser.h"
#include "app/settings.h"
#include "app/util.h"

namespace andromeda {

namespace {

double NowMs() {
  return static_cast<double>(std::chrono::duration_cast<std::chrono::milliseconds>(
                                 std::chrono::system_clock::now().time_since_epoch())
                                 .count());
}

// CefBaseTime (µs desde 1601) → ms desde 1970.
double BaseTimeMs(const CefBaseTime& t) {
  if (t.val == 0) return 0;
  return static_cast<double>(t.val - 11644473600000000LL) / 1000.0;
}

std::string Hex(const void* data, size_t n, const char* sep = ":") {
  static const char kHex[] = "0123456789ABCDEF";
  const unsigned char* p = static_cast<const unsigned char*>(data);
  std::string out;
  for (size_t i = 0; i < n; ++i) {
    if (i) out += sep;
    out += kHex[p[i] >> 4];
    out += kHex[p[i] & 15];
  }
  return out;
}

CefRefPtr<CefImage> AppIcon() {
  const std::string png = ReadUiFile("img/andromeda.png");
  if (png.empty()) return nullptr;
  CefRefPtr<CefImage> img = CefImage::CreateImage();
  img->AddPNG(1.0f, png.data(), png.size());
  return img;
}

void SetWmClass(CefLinuxWindowProperties& p, const char* role) {
  CefString(&p.wm_class_name).FromASCII("andromeda");
  CefString(&p.wm_class_class).FromASCII("Andromeda");
  CefString(&p.wayland_app_id).FromASCII("andromeda");
  CefString(&p.wm_role_name).FromASCII(role);
}

const char* const kCatKeys[] = {"html", "css", "js", "img", "font", "media", "xhr", "other"};
const char* const kCatLabels[] = {"HTML", "CSS", "JavaScript", "Imágenes",
                                  "Fuentes", "Multimedia", "XHR / Fetch", "Otros"};

// ---------------------------------------------------------------------------
// Ventana "Información de la página"
// ---------------------------------------------------------------------------
class PageInfoWindow : public CefWindowDelegate, public CefBrowserViewDelegate, public AuxWindow {
 public:
  void CloseAux() override { if (window_) window_->Close(); }
  PageInfoWindow(int tab_id, std::string section)
      : tab_id_(tab_id), section_(std::move(section)) {}
  void Show() { CefWindow::CreateTopLevelWindow(this); }

  void OnWindowCreated(CefRefPtr<CefWindow> window) override {
    window_ = window;
    CefBrowserSettings bs;
    bs.background_color = CefColorSetARGB(255, 13, 15, 26);
    std::string url = "andromeda://pageinfo/#" + std::to_string(tab_id_);
    if (!section_.empty()) url += "/" + section_;
    view_ = CefBrowserView::CreateBrowserView(Browser::Get().client(), url, bs, nullptr,
                                              nullptr, this);
    window->SetToFillLayout();
    window->AddChildView(view_);
    window->SetTitle("Información de la página — Andromeda");
    if (auto icon = AppIcon()) {
      window->SetWindowIcon(icon);
      window->SetWindowAppIcon(icon);
    }
    window->CenterWindow(CefSize(900, 680));
    window->Show();
  }
  void OnWindowDestroyed(CefRefPtr<CefWindow>) override {
    view_ = nullptr;
    window_ = nullptr;
    Browser::Get().RemoveAux(this);
  }
  bool CanClose(CefRefPtr<CefWindow>) override {
    CefRefPtr<CefBrowser> b = view_ ? view_->GetBrowser() : nullptr;
    return !b || b->GetHost()->TryCloseBrowser();
  }
  CefSize GetMinimumSize(CefRefPtr<CefView>) override { return CefSize(560, 420); }
  cef_runtime_style_t GetWindowRuntimeStyle() override { return CEF_RUNTIME_STYLE_ALLOY; }
  cef_runtime_style_t GetBrowserRuntimeStyle() override { return CEF_RUNTIME_STYLE_ALLOY; }
  bool GetLinuxWindowProperties(CefRefPtr<CefWindow>, CefLinuxWindowProperties& p) override {
    SetWmClass(p, "pageinfo");
    return true;
  }

 private:
  int tab_id_;
  std::string section_;
  CefRefPtr<CefWindow> window_;
  CefRefPtr<CefBrowserView> view_;
  IMPLEMENT_REFCOUNTING(PageInfoWindow);
};

// ---------------------------------------------------------------------------
// Ventana de DevTools. CEF solo permite DevTools con estilo Chrome, y una ventana
// Alloy no puede alojar vistas Chrome: por eso va en su propia ventana (estilo Chrome),
// con el icono y el nombre de Andromeda.
// ---------------------------------------------------------------------------
class DevToolsWindow : public CefWindowDelegate, public CefBrowserViewDelegate, public AuxWindow {
 public:
  void CloseAux() override { if (window_) window_->Close(); }
  void Host(CefRefPtr<CefBrowserView> view) {
    view_ = view;
    CefWindow::CreateTopLevelWindow(this);
  }
  void OnWindowCreated(CefRefPtr<CefWindow> window) override {
    window_ = window;
    window->SetToFillLayout();
    window->AddChildView(view_);
    window->SetTitle("Herramientas de desarrollador — Andromeda");
    if (auto icon = AppIcon()) {
      window->SetWindowIcon(icon);
      window->SetWindowAppIcon(icon);
    }
    window->CenterWindow(CefSize(1180, 760));
    window->Show();
  }
  void OnWindowDestroyed(CefRefPtr<CefWindow>) override {
    view_ = nullptr;
    window_ = nullptr;
    Browser::Get().RemoveAux(this);
  }
  bool CanClose(CefRefPtr<CefWindow>) override {
    CefRefPtr<CefBrowser> b = view_ ? view_->GetBrowser() : nullptr;
    return !b || b->GetHost()->TryCloseBrowser();
  }
  cef_runtime_style_t GetWindowRuntimeStyle() override { return CEF_RUNTIME_STYLE_CHROME; }
  cef_runtime_style_t GetBrowserRuntimeStyle() override { return CEF_RUNTIME_STYLE_CHROME; }
  bool GetLinuxWindowProperties(CefRefPtr<CefWindow>, CefLinuxWindowProperties& p) override {
    SetWmClass(p, "devtools");
    return true;
  }

 private:
  CefRefPtr<CefWindow> window_;
  CefRefPtr<CefBrowserView> view_;
  IMPLEMENT_REFCOUNTING(DevToolsWindow);
};

// Junta las cookies de una URL y responde cuando terminó la visita.
class CookieCollector : public CefCookieVisitor {
 public:
  explicit CookieCollector(CefRefPtr<CefMessageRouterBrowserSide::Callback> cb)
      : cb_(cb), list_(CefListValue::Create()) {}
  ~CookieCollector() override {
    CefRefPtr<CefMessageRouterBrowserSide::Callback> cb = cb_;
    std::string json = JsonList(list_);
    CefPostTask(TID_UI, base::BindOnce(
                            [](CefRefPtr<CefMessageRouterBrowserSide::Callback> cb,
                               std::string json) { cb->Success(json); },
                            cb, json));
  }
  bool Visit(const CefCookie& c, int, int, bool&) override {
    CefRefPtr<CefDictionaryValue> d = CefDictionaryValue::Create();
    d->SetString("name", CefString(&c.name));
    std::string value = CefString(&c.value).ToString();
    if (value.size() > 300) value = value.substr(0, 300) + "…";
    d->SetString("value", value);
    d->SetString("domain", CefString(&c.domain));
    d->SetString("path", CefString(&c.path));
    d->SetBool("secure", c.secure);
    d->SetBool("httponly", c.httponly);
    d->SetDouble("expires", c.has_expires ? BaseTimeMs(c.expires) : 0);
    d->SetDouble("created", BaseTimeMs(c.creation));
    static const char* const kSame[] = {"Sin especificar", "Ninguna", "Lax", "Estricta"};
    d->SetString("samesite", kSame[std::clamp(static_cast<int>(c.same_site), 0, 3)]);
    list_->SetDictionary(list_->GetSize(), d);
    return true;
  }

 private:
  CefRefPtr<CefMessageRouterBrowserSide::Callback> cb_;
  CefRefPtr<CefListValue> list_;
  IMPLEMENT_REFCOUNTING(CookieCollector);
};

struct PermissionType {
  const char* key;
  const char* label;
  cef_content_setting_types_t type;
};
const PermissionType kPermissions[] = {
    {"geolocation", "Ubicación", CEF_CONTENT_SETTING_TYPE_GEOLOCATION},
    {"notifications", "Notificaciones", CEF_CONTENT_SETTING_TYPE_NOTIFICATIONS},
    {"camera", "Cámara", CEF_CONTENT_SETTING_TYPE_MEDIASTREAM_CAMERA},
    {"mic", "Micrófono", CEF_CONTENT_SETTING_TYPE_MEDIASTREAM_MIC},
    {"popups", "Ventanas emergentes", CEF_CONTENT_SETTING_TYPE_POPUPS},
    {"javascript", "JavaScript", CEF_CONTENT_SETTING_TYPE_JAVASCRIPT},
    {"images", "Imágenes", CEF_CONTENT_SETTING_TYPE_IMAGES},
    {"sound", "Sonido", CEF_CONTENT_SETTING_TYPE_SOUND},
    {"downloads", "Descargas automáticas", CEF_CONTENT_SETTING_TYPE_AUTOMATIC_DOWNLOADS},
    {"clipboard", "Portapapeles", CEF_CONTENT_SETTING_TYPE_CLIPBOARD_READ_WRITE},
};
const char* const kValues[] = {"default", "allow", "block", "ask"};

// Datos del documento que se leen dentro de la página (vía DevTools, sin mensajes
// que la página pueda falsificar hacia el navegador).
constexpr char kDomCollector[] = R"JS((() => {
  const abs = (u) => { try { return new URL(u, location.href).href; } catch (e) { return u; } };
  const meta = [...document.querySelectorAll('meta')].map((m) => ({
    name: m.getAttribute('name') || m.getAttribute('property') || m.getAttribute('http-equiv') ||
      (m.hasAttribute('charset') ? 'charset' : ''),
    content: m.getAttribute('content') || m.getAttribute('charset') || '' })).filter((m) => m.name);
  const media = [], seen = new Set();
  const add = (type, url, alt, w, h) => {
    if (!url || url.startsWith('data:') && url.length > 200000) return;
    const k = type + url; if (seen.has(k)) return; seen.add(k);
    media.push({ type, url: abs(url), alt: alt || '', w: w || 0, h: h || 0 });
  };
  document.querySelectorAll('img').forEach((i) => add('Imagen', i.currentSrc || i.src, i.alt, i.naturalWidth, i.naturalHeight));
  document.querySelectorAll('picture source, img[srcset]').forEach(() => {});
  document.querySelectorAll('video').forEach((v) => add('Video', v.currentSrc || v.src || (v.querySelector('source') || {}).src, v.title, v.videoWidth, v.videoHeight));
  document.querySelectorAll('video[poster]').forEach((v) => add('Póster', v.poster));
  document.querySelectorAll('audio').forEach((a) => add('Audio', a.currentSrc || a.src || (a.querySelector('source') || {}).src, a.title));
  document.querySelectorAll('link[rel~="icon"], link[rel="apple-touch-icon"]').forEach((l) => add('Icono', l.href));
  document.querySelectorAll('svg image').forEach((i) => add('Imagen', i.href && i.href.baseVal));
  let n = 0;
  for (const el of document.querySelectorAll('body *')) {
    if (++n > 4000) break;
    const bg = getComputedStyle(el).backgroundImage;
    if (bg && bg !== 'none') for (const m of bg.matchAll(/url\(["']?([^"')]+)["']?\)/g)) add('Fondo', m[1]);
  }
  const nav = performance.getEntriesByType('navigation')[0] || {};
  let ls = -1, ss = -1;
  try { ls = localStorage.length; } catch (e) {}
  try { ss = sessionStorage.length; } catch (e) {}
  return {
    charset: document.characterSet, mode: document.compatMode === 'CSS1Compat' ? 'Estándar' : 'Compatibilidad (quirks)',
    type: document.contentType, modified: document.lastModified, referrer: document.referrer,
    lang: document.documentElement.lang || '', dir: document.dir || 'ltr',
    meta, media: media.slice(0, 600),
    counts: { links: document.links.length, scripts: document.scripts.length,
      styles: document.styleSheets.length, forms: document.forms.length,
      iframes: document.querySelectorAll('iframe').length, images: document.images.length,
      elements: document.getElementsByTagName('*').length },
    storage: { local: ls, session: ss },
    timing: { ttfb: nav.responseStart || 0, dcl: nav.domContentLoadedEventEnd || 0,
      load: nav.loadEventEnd || 0, transfer: nav.transferSize || 0,
      encoded: nav.encodedBodySize || 0, decoded: nav.decodedBodySize || 0,
      protocol: nav.nextHopProtocol || '' }
  };
})())JS";

CefRefPtr<CefBrowser> TabBrowser(CefRefPtr<CefDictionaryValue> args, std::string* url = nullptr) {
  Tab* t = Browser::Get().FindTab(args->GetInt("tab"));
  if (!t || !t->browser) return nullptr;
  if (url) *url = t->browser->GetMainFrame()->GetURL().ToString();
  return t->browser;
}

}  // namespace

// ===========================================================================
// Weights
// ===========================================================================

Weights& Weights::Get() {
  static Weights w;
  return w;
}

Weights::Cat Weights::CategoryFor(cef_resource_type_t type, const std::string& mime) {
  if (mime.rfind("video/", 0) == 0 || mime.rfind("audio/", 0) == 0) return kMedia;
  switch (type) {
    case RT_MAIN_FRAME:
    case RT_SUB_FRAME: return kHtml;
    case RT_STYLESHEET: return kCss;
    case RT_SCRIPT:
    case RT_WORKER:
    case RT_SHARED_WORKER:
    case RT_SERVICE_WORKER: return kJs;
    case RT_IMAGE:
    case RT_FAVICON: return kImg;
    case RT_FONT_RESOURCE: return kFont;
    case RT_MEDIA: return kMedia;
    case RT_XHR:
    case RT_PING:
    case RT_CSP_REPORT: return kXhr;
    default: break;
  }
  if (mime.rfind("image/", 0) == 0) return kImg;
  if (mime.find("javascript") != std::string::npos) return kJs;
  if (mime == "text/css") return kCss;
  if (mime.rfind("font/", 0) == 0) return kFont;
  return kOther;
}

bool Weights::IsMediaType(cef_resource_type_t type) {
  return type == RT_IMAGE || type == RT_MEDIA;
}

void Weights::StartPage(int id) {
  std::lock_guard<std::mutex> g(lock_);
  Page p;
  p.start = NowMs();
  auto it = next_no_media_.find(id);
  if (it != next_no_media_.end()) {
    p.no_media = it->second;
    next_no_media_.erase(it);
  }
  pages_[id] = p;
}

void Weights::Add(int id, Cat cat, int64_t bytes, const std::string& url) {
  std::lock_guard<std::mutex> g(lock_);
  Page& p = pages_[id];
  ++p.requests;
  p.bytes[cat] += std::max<int64_t>(0, bytes);
  ++p.count[cat];
  if (p.resources.size() < 2000) p.resources.push_back({url.substr(0, 600), bytes, cat});
}

void Weights::Blocked(int id) {
  std::lock_guard<std::mutex> g(lock_);
  ++pages_[id].blocked;
}

void Weights::Finished(int id) {
  std::lock_guard<std::mutex> g(lock_);
  auto it = pages_.find(id);
  if (it != pages_.end() && it->second.start > 0) it->second.end = NowMs();
}

void Weights::SetNoMediaNext(int id, bool v) {
  std::lock_guard<std::mutex> g(lock_);
  next_no_media_[id] = v;
}

bool Weights::NoMedia(int id) {
  std::lock_guard<std::mutex> g(lock_);
  auto it = pages_.find(id);
  return it != pages_.end() && it->second.no_media;
}

void Weights::Remove(int id) {
  std::lock_guard<std::mutex> g(lock_);
  pages_.erase(id);
  next_no_media_.erase(id);
}

CefRefPtr<CefDictionaryValue> Weights::Stats(int id, bool with_resources) {
  std::lock_guard<std::mutex> g(lock_);
  CefRefPtr<CefDictionaryValue> d = CefDictionaryValue::Create();
  auto it = pages_.find(id);
  Page empty;
  const Page& p = it != pages_.end() ? it->second : empty;
  int64_t total = 0;
  CefRefPtr<CefListValue> cats = CefListValue::Create();
  for (int c = 0; c < kCount; ++c) {
    total += p.bytes[c];
    CefRefPtr<CefDictionaryValue> e = CefDictionaryValue::Create();
    e->SetString("key", kCatKeys[c]);
    e->SetString("label", kCatLabels[c]);
    e->SetDouble("bytes", static_cast<double>(p.bytes[c]));
    e->SetInt("count", p.count[c]);
    cats->SetDictionary(c, e);
  }
  d->SetList("cats", cats);
  d->SetDouble("total", static_cast<double>(total));
  d->SetDouble("withoutMedia", static_cast<double>(total - p.bytes[kImg] - p.bytes[kMedia]));
  d->SetInt("requests", p.requests);
  d->SetInt("blocked", p.blocked);
  d->SetBool("noMedia", p.no_media);
  d->SetBool("finished", p.end > 0);
  d->SetDouble("elapsed", p.start <= 0 ? 0 : (p.end > 0 ? p.end : NowMs()) - p.start);
  if (with_resources) {
    std::vector<Resource> r = p.resources;
    std::sort(r.begin(), r.end(), [](const Resource& a, const Resource& b) { return a.bytes > b.bytes; });
    if (r.size() > 400) r.resize(400);
    CefRefPtr<CefListValue> list = CefListValue::Create();
    for (size_t i = 0; i < r.size(); ++i) {
      CefRefPtr<CefDictionaryValue> e = CefDictionaryValue::Create();
      e->SetString("url", r[i].url);
      e->SetDouble("bytes", static_cast<double>(r[i].bytes));
      e->SetString("cat", kCatLabels[r[i].cat]);
      list->SetDictionary(i, e);
    }
    d->SetList("resources", list);
  }
  return d;
}

// ===========================================================================
// Ventanas
// ===========================================================================

void OpenPageInfo(int tab_id, const std::string& section) {
  CefRefPtr<PageInfoWindow> w = new PageInfoWindow(tab_id, section);
  Browser::Get().AddAux(w.get());
  w->Show();
}

void OpenDevTools(CefRefPtr<CefBrowser> browser, int x, int y) {
  if (!browser) return;
  CefWindowInfo wi;
  wi.runtime_style = CEF_RUNTIME_STYLE_CHROME;
  CefBrowserSettings bs;
  bs.background_color = CefColorSetARGB(255, 13, 15, 26);
  browser->GetHost()->ShowDevTools(wi, Browser::Get().client(), bs,
                                   x >= 0 ? CefPoint(x, y) : CefPoint());
}

CefRefPtr<CefBrowserViewDelegate> CreateDevToolsDelegate() {
  return new DevToolsWindow();
}

bool HostDevTools(CefRefPtr<CefBrowserView> view) {
  CefRefPtr<DevToolsWindow> w = new DevToolsWindow();
  Browser::Get().AddAux(w);
  w->Host(view);
  return true;
}

// ===========================================================================
// Comandos de andromeda://pageinfo
// ===========================================================================

bool HandlePageInfoQuery(const std::string& cmd, CefRefPtr<CefDictionaryValue> args,
                         CefRefPtr<CefMessageRouterBrowserSide::Callback> callback) {
  if (cmd.rfind("pageinfo.", 0) != 0) return false;
  std::string url;
  CefRefPtr<CefBrowser> b = TabBrowser(args, &url);
  if (!b) {
    callback->Failure(404, "La pestaña ya no está abierta.");
    return true;
  }
  const int bid = b->GetIdentifier();

  if (cmd == "pageinfo.basic") {
    Tab* t = Browser::Get().FindTab(args->GetInt("tab"));
    CefRefPtr<CefDictionaryValue> d = CefDictionaryValue::Create();
    d->SetString("url", url);
    d->SetString("title", t->title);
    d->SetString("favicon", t->favicon);
    d->SetInt("zoom", t->zoom);
    d->SetInt("status", Browser::Get().client()->HttpStatus(bid));
    CefRefPtr<CefNavigationEntry> e = b->GetHost()->GetVisibleNavigationEntry();
    if (e && e->IsValid()) {
      if (e->GetHttpStatusCode()) d->SetInt("status", e->GetHttpStatusCode());
      d->SetDouble("completed", BaseTimeMs(e->GetCompletionTime()));
      d->SetString("originalUrl", e->GetOriginalURL());
      CefRefPtr<CefSSLStatus> ssl = e->GetSSLStatus();
      CefRefPtr<CefDictionaryValue> s = CefDictionaryValue::Create();
      if (ssl) {
        s->SetBool("secure", ssl->IsSecureConnection());
        static const char* const kVer[] = {"Desconocida", "SSL 2", "SSL 3", "TLS 1.0",
                                           "TLS 1.1", "TLS 1.2", "TLS 1.3", "QUIC"};
        const int v = std::clamp(static_cast<int>(ssl->GetSSLVersion()), 0, 7);
        s->SetString("version", kVer[v]);
        const int cs = ssl->GetCertStatus();
        CefRefPtr<CefListValue> errs = CefListValue::Create();
        struct { int bit; const char* text; } kErr[] = {
            {CERT_STATUS_COMMON_NAME_INVALID, "El nombre del certificado no coincide con el sitio"},
            {CERT_STATUS_DATE_INVALID, "El certificado está vencido o todavía no es válido"},
            {CERT_STATUS_AUTHORITY_INVALID, "La autoridad que lo emitió no es de confianza"},
            {CERT_STATUS_REVOKED, "El certificado fue revocado"},
            {CERT_STATUS_INVALID, "El certificado no es válido"},
            {CERT_STATUS_WEAK_SIGNATURE_ALGORITHM, "Algoritmo de firma débil"},
            {CERT_STATUS_WEAK_KEY, "Clave débil"},
            {CERT_STATUS_CT_COMPLIANCE_FAILED, "No cumple con Certificate Transparency"}};
        for (auto& x : kErr)
          if (cs & x.bit) errs->SetString(errs->GetSize(), x.text);
        s->SetList("errors", errs);
        s->SetBool("ev", cs & CERT_STATUS_IS_EV);
        const int content = ssl->GetContentStatus();
        s->SetBool("mixedShown", content & SSL_CONTENT_DISPLAYED_INSECURE_CONTENT);
        s->SetBool("mixedRan", content & SSL_CONTENT_RAN_INSECURE_CONTENT);
        if (CefRefPtr<CefX509Certificate> c = ssl->GetX509Certificate()) {
          auto principal = [](CefRefPtr<CefX509CertPrincipal> p) {
            CefRefPtr<CefDictionaryValue> x = CefDictionaryValue::Create();
            if (!p) return x;
            x->SetString("cn", p->GetCommonName());
            std::vector<CefString> orgs;
            p->GetOrganizationNames(orgs);
            x->SetString("o", orgs.empty() ? CefString() : orgs[0]);
            x->SetString("country", p->GetCountryName());
            x->SetString("display", p->GetDisplayName());
            return x;
          };
          s->SetDictionary("subject", principal(c->GetSubject()));
          s->SetDictionary("issuer", principal(c->GetIssuer()));
          s->SetDouble("validFrom", BaseTimeMs(c->GetValidStart()));
          s->SetDouble("validTo", BaseTimeMs(c->GetValidExpiry()));
          if (auto sn = c->GetSerialNumber()) {
            std::vector<unsigned char> raw(sn->GetSize());
            sn->GetData(raw.data(), raw.size(), 0);
            s->SetString("serial", Hex(raw.data(), raw.size()));
          }
          if (auto der = c->GetDEREncoded()) {
            std::vector<unsigned char> raw(der->GetSize());
            der->GetData(raw.data(), raw.size(), 0);
            unsigned char md[EVP_MAX_MD_SIZE];
            unsigned int len = 0;
            EVP_Digest(raw.data(), raw.size(), md, &len, EVP_sha256(), nullptr);
            s->SetString("sha256", Hex(md, len));
          }
          s->SetInt("chain", static_cast<int>(c->GetIssuerChainSize()));
        }
      }
      d->SetDictionary("ssl", s);
    }
    d->SetDictionary("weight", Weights::Get().Stats(bid, false));
    callback->Success(Json(d));
    return true;
  }

  if (cmd == "pageinfo.weight") {
    callback->Success(Json(Weights::Get().Stats(bid, true)));
    return true;
  }

  if (cmd == "pageinfo.dom") {
    CefRefPtr<CefDictionaryValue> p = CefDictionaryValue::Create();
    p->SetString("expression", kDomCollector);
    p->SetBool("returnByValue", true);
    DevToolsCall(b, "Runtime.evaluate", p, [callback](bool ok, CefRefPtr<CefDictionaryValue> r) {
      CefRefPtr<CefDictionaryValue> res = r->GetDictionary("result");
      CefRefPtr<CefDictionaryValue> value = res ? res->GetDictionary("value") : nullptr;
      if (!ok || !value) { callback->Failure(500, "No se pudo leer la página."); return; }
      callback->Success(Json(value));
    });
    return true;
  }

  if (cmd == "pageinfo.cookies") {
    CefCookieManager::GetGlobalManager(nullptr)->VisitUrlCookies(url, true,
                                                                 new CookieCollector(callback));
    return true;
  }

  if (cmd == "pageinfo.cookies.delete") {
    CefCookieManager::GetGlobalManager(nullptr)->DeleteCookies(url, args->GetString("name"),
                                                                nullptr);
    callback->Success("true");
    return true;
  }

  const std::string origin = [&] {
    CefURLParts parts;
    if (!CefParseURL(url, parts)) return std::string();
    std::string o = CefString(&parts.origin).ToString();
    while (!o.empty() && o.back() == '/') o.pop_back();
    return o;
  }();

  if (cmd == "pageinfo.storage") {
    CefRefPtr<CefDictionaryValue> p = CefDictionaryValue::Create();
    p->SetString("origin", origin);
    DevToolsCall(b, "Storage.getUsageAndQuota", p, [callback](bool ok, CefRefPtr<CefDictionaryValue> r) {
      ok ? callback->Success(Json(r)) : callback->Failure(500, "Sin datos de almacenamiento.");
    });
    return true;
  }

  if (cmd == "pageinfo.storage.clear") {
    CefRefPtr<CefDictionaryValue> p = CefDictionaryValue::Create();
    p->SetString("origin", origin);
    std::string types = args->GetString("types").ToString();
    p->SetString("storageTypes", types.empty() ? "all" : types);
    DevToolsCall(b, "Storage.clearDataForOrigin", p, [callback](bool ok, CefRefPtr<CefDictionaryValue>) {
      ok ? callback->Success("true") : callback->Failure(500, "No se pudieron borrar los datos.");
    });
    return true;
  }

  if (cmd == "pageinfo.permissions") {
    CefRefPtr<CefRequestContext> ctx = CefRequestContext::GetGlobalContext();
    CefRefPtr<CefListValue> list = CefListValue::Create();
    for (const auto& pt : kPermissions) {
      CefRefPtr<CefDictionaryValue> d = CefDictionaryValue::Create();
      d->SetString("key", pt.key);
      d->SetString("label", pt.label);
      const int v = std::clamp(static_cast<int>(ctx->GetContentSetting(url, url, pt.type)), 0, 3);
      d->SetString("value", kValues[v]);
      list->SetDictionary(list->GetSize(), d);
    }
    callback->Success(JsonList(list));
    return true;
  }

  if (cmd == "pageinfo.permission.set") {
    const std::string key = args->GetString("key").ToString();
    const std::string value = args->GetString("value").ToString();
    int v = 0;
    for (int i = 0; i < 4; ++i)
      if (value == kValues[i]) v = i;
    for (const auto& pt : kPermissions)
      if (key == pt.key)
        CefRequestContext::GetGlobalContext()->SetContentSetting(
            url, url, pt.type, static_cast<cef_content_setting_values_t>(v));
    callback->Success("true");
    return true;
  }

  if (cmd == "pageinfo.reload") {
    const std::string mode = args->GetString("mode").ToString();
    Weights::Get().SetNoMediaNext(bid, mode == "nomedia");
    mode == "normal" ? b->Reload() : b->ReloadIgnoreCache();
    callback->Success("true");
    return true;
  }

  if (cmd == "pageinfo.download") {
    b->GetHost()->StartDownload(args->GetString("url"));
    callback->Success("true");
    return true;
  }

  if (cmd == "pageinfo.open") {
    if (MainWindow* w = Browser::Get().WindowFor(b)) w->NewTab(args->GetString("url").ToString());
    callback->Success("true");
    return true;
  }

  callback->Failure(404, "comando desconocido: " + cmd);
  return true;
}

}  // namespace andromeda

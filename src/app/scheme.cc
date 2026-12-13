#include "app/scheme.h"

#include <algorithm>
#include <cstring>
#include <filesystem>

#include "include/cef_parser.h"
#include "include/cef_path_util.h"
#include "include/cef_stream.h"
#include "include/wrapper/cef_stream_resource_handler.h"
#include "app/store.h"

namespace andromeda {

namespace {

std::string UiRoot() {
  CefString exe_dir;
  CefGetPath(PK_DIR_EXE, exe_dir);
  return exe_dir.ToString() + "/ui";
}

std::string MimeFor(const std::string& path) {
  const auto dot = path.rfind('.');
  if (dot == std::string::npos) return "application/octet-stream";
  const std::string ext = path.substr(dot + 1);
  if (ext == "html") return "text/html";
  if (ext == "js") return "text/javascript";
  if (ext == "css") return "text/css";
  if (ext == "svg") return "image/svg+xml";
  const std::string m = CefGetMimeType(ext).ToString();
  return m.empty() ? "application/octet-stream" : m;
}

// Lector de datos en memoria (los favicons no están en disco cuando no se guarda nada).
class StringReader : public CefReadHandler {
 public:
  explicit StringReader(std::string data) : data_(std::move(data)) {}
  size_t Read(void* ptr, size_t size, size_t n) override {
    const size_t want = size * n;
    const size_t got = std::min(want, data_.size() - pos_);
    memcpy(ptr, data_.data() + pos_, got);
    pos_ += got;
    return size ? got / size : 0;
  }
  int Seek(int64_t offset, int whence) override {
    int64_t base = whence == SEEK_CUR ? pos_ : whence == SEEK_END ? data_.size() : 0;
    const int64_t p = base + offset;
    if (p < 0 || p > static_cast<int64_t>(data_.size())) return -1;
    pos_ = static_cast<size_t>(p);
    return 0;
  }
  int64_t Tell() override { return static_cast<int64_t>(pos_); }
  int Eof() override { return pos_ >= data_.size(); }
  bool MayBlock() override { return false; }

 private:
  std::string data_;
  size_t pos_ = 0;
  IMPLEMENT_REFCOUNTING(StringReader);
};

class SchemeFactory : public CefSchemeHandlerFactory {
 public:
  CefRefPtr<CefResourceHandler> Create(CefRefPtr<CefBrowser>,
                                       CefRefPtr<CefFrame> frame,
                                       const CefString&,
                                       CefRefPtr<CefRequest> request) override {
    CefURLParts parts;
    if (!CefParseURL(request->GetURL(), parts)) return nullptr;
    const std::string host = CefString(&parts.host).ToString();
    std::string path = CefString(&parts.path).ToString();

    // andromeda://favicon/<host>: iconos de los sitios, solo para la interfaz y páginas internas.
    if (host == "favicon") {
      if (!frame || !IsInternalUrl(frame->GetURL().ToString())) return NotFound();
      std::string png = Store::Get().Favicon(path.size() > 1 ? path.substr(1) : "");
      if (png.empty()) return NotFound();
      CefResponse::HeaderMap headers;
      headers.insert({"Cache-Control", "max-age=86400"});
      const std::string origin = request->GetHeaderByName("Origin").ToString();
      if (origin.rfind(std::string(kScheme) + "://", 0) == 0)
        headers.insert({"Access-Control-Allow-Origin", origin});
      return new CefStreamResourceHandler(
          200, "OK", "image/png", headers,
          CefStreamReader::CreateForHandler(new StringReader(std::move(png))));
    }

    // andromeda://shots/<archivo>.png: capturas guardadas, solo para páginas internas
    // (o abiertas directamente en una pestaña). Ningún sitio web puede incrustarlas.
    if (host == "shots") {
      const bool internal_frame = frame && IsInternalUrl(frame->GetURL().ToString());
      const bool top_level = request->GetResourceType() == RT_MAIN_FRAME;
      if (!internal_frame && !top_level) return NotFound();
      return ServeFrom(Store::ScreenshotsDir(), CefURIDecode(path, true,
          static_cast<cef_uri_unescape_rule_t>(UU_SPACES | UU_PATH_SEPARATORS |
              UU_URL_SPECIAL_CHARS_EXCEPT_PATH_SEPARATORS)).ToString(), request, true);
    }

    std::string rel;
    if (host == "ui") {
      rel = path;  // recurso estático
    } else {
      rel = "/" + host + ".html";  // página interna
    }

    return ServeFrom(UiRoot(), rel, request, false);
  }

 private:
  static CefRefPtr<CefResourceHandler> ServeFrom(const std::string& dir, const std::string& rel,
                                                 CefRefPtr<CefRequest> request, bool png_only) {
    // Evitar salir de la carpeta (../).
    namespace fs = std::filesystem;
    if (rel.size() < 2) return NotFound();
    std::error_code ec;
    const fs::path root = fs::weakly_canonical(dir, ec);
    const fs::path file = fs::weakly_canonical(root / rel.substr(1), ec);
    const std::string rs = root.string() + "/", fsr = file.string();
    if (ec || fsr.compare(0, rs.size(), rs) != 0 || !fs::is_regular_file(file, ec))
      return NotFound();
    if (png_only && file.extension() != ".png") return NotFound();

    CefRefPtr<CefStreamReader> stream = CefStreamReader::CreateForFile(fsr);
    if (!stream) return NotFound();
    CefResponse::HeaderMap headers;
    headers.insert({"Cache-Control", "no-store"});
    // CORS solo entre páginas internas (las máscaras CSS de los iconos se piden
    // con CORS). Las webs no reciben el encabezado y no pueden leer estos archivos.
    const std::string origin = request->GetHeaderByName("Origin").ToString();
    if (origin.rfind(std::string(kScheme) + "://", 0) == 0)
      headers.insert({"Access-Control-Allow-Origin", origin});
    return new CefStreamResourceHandler(200, "OK", MimeFor(fsr), headers, stream);
  }

  static CefRefPtr<CefResourceHandler> NotFound() {
    static const char kBody[] = "<h1>andromeda: recurso no encontrado</h1>";
    CefRefPtr<CefStreamReader> s = CefStreamReader::CreateForData(
        const_cast<char*>(kBody), sizeof(kBody) - 1);
    return new CefStreamResourceHandler(404, "Not Found", "text/html",
                                        CefResponse::HeaderMap(), s);
  }

  IMPLEMENT_REFCOUNTING(SchemeFactory);
};

}  // namespace

void RegisterSchemes(CefRawPtr<CefSchemeRegistrar> registrar) {
  registrar->AddCustomScheme(kScheme, CEF_SCHEME_OPTION_STANDARD |
                                          CEF_SCHEME_OPTION_SECURE |
                                          CEF_SCHEME_OPTION_CORS_ENABLED |
                                          CEF_SCHEME_OPTION_FETCH_ENABLED);
}

void InstallSchemeHandler() {
  CefRegisterSchemeHandlerFactory(kScheme, "", new SchemeFactory());
}

bool IsInternalUrl(const std::string& url) {
  return url.rfind(std::string(kScheme) + "://", 0) == 0;
}

}  // namespace andromeda

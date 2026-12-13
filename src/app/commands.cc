#include "app/commands.h"

#include <algorithm>

#include "include/cef_color_ids.h"
#include "include/cef_parser.h"
#include "include/views/cef_window.h"

#include "app/browser.h"
#include "app/pageinfo.h"
#include "app/settings.h"
#include "app/store.h"
#include "app/util.h"

namespace andromeda {

namespace {

// Paleta de Andromeda.
const cef_color_t kBg = CefColorSetARGB(255, 20, 23, 40);         // --bg-2
const cef_color_t kBgHover = CefColorSetARGB(255, 46, 42, 92);    // violeta oscuro
const cef_color_t kText = CefColorSetARGB(255, 230, 233, 248);    // --text
const cef_color_t kMuted = CefColorSetARGB(255, 139, 146, 184);   // --muted
const cef_color_t kAccent = CefColorSetARGB(255, 185, 168, 255);  // acento claro

// Teclas (códigos de Windows) para mostrar los atajos en los menús.
constexpr int VK_F5 = 0x74, VK_F11 = 0x7A, VK_F12 = 0x7B, VK_HOME = 0x24,
              VK_LEFT = 0x25, VK_RIGHT = 0x27, VK_PLUS = 0xBB, VK_MINUS = 0xBD;

void SetBool(const char* key, bool v) {
  CefRefPtr<CefDictionaryValue> d = CefDictionaryValue::Create();
  d->SetBool(key, v);
  Settings::Get().Merge(d);
  Browser::Get().Broadcast("settings", Json(Settings::Get().ToDictionary()));
}

std::string Shorten(std::string s, size_t n = 60) {
  if (s.size() <= n) return s;
  // No cortar en medio de un carácter UTF-8.
  size_t cut = n;
  while (cut > 0 && (static_cast<unsigned char>(s[cut]) & 0xC0) == 0x80) --cut;
  return s.substr(0, cut) + "…";
}

// Delegado de los menús de la aplicación: guarda la ventana y las URLs dinámicas.
class AppMenuDelegate : public CefMenuModelDelegate {
 public:
  explicit AppMenuDelegate(int window_id) : window_id_(window_id) {}
  std::vector<std::string> urls;

  void ExecuteCommand(CefRefPtr<CefMenuModel>, int cmd, cef_event_flags_t) override {
    MainWindow* w = Find();
    if (!w) return;
    if (cmd >= CMD_URL_FIRST && cmd <= CMD_URL_LAST) {
      const size_t i = static_cast<size_t>(cmd - CMD_URL_FIRST);
      if (i < urls.size()) w->Navigate(urls[i]);
      return;
    }
    RunCommand(w, cmd);
  }
  void MenuClosed(CefRefPtr<CefMenuModel>) override {
    if (MainWindow* w = Find()) w->SendCommand("menu-closed");
  }

 private:
  MainWindow* Find() {
    for (MainWindow* w : Browser::Get().Windows())
      if (w->id() == window_id_) return w;
    return nullptr;
  }
  int window_id_;
  IMPLEMENT_REFCOUNTING(AppMenuDelegate);
};

void Add(CefRefPtr<CefMenuModel> m, int cmd, const char* label, int key = 0, bool ctrl = false,
         bool shift = false, bool alt = false) {
  m->AddItem(cmd, label);
  if (key) m->SetAccelerator(cmd, key, shift, ctrl, alt);
}

void BuildFile(CefRefPtr<CefMenuModel> m) {
  Add(m, CMD_NEW_TAB, "Nueva pestaña", 'T', true);
  Add(m, CMD_NEW_WINDOW, "Nueva ventana", 'N', true);
  Add(m, CMD_OPEN_FILE, "Abrir archivo…", 'O', true);
  m->AddSeparator();
  Add(m, CMD_SAVE_PDF, "Guardar página como PDF…", 'S', true);
  Add(m, CMD_PRINT, "Imprimir…", 'P', true);
  Add(m, CMD_SCREENSHOT, "Captura de pantalla…", 'S', true, true);
  m->AddSeparator();
  Add(m, CMD_CLOSE_TAB, "Cerrar pestaña", 'W', true);
  Add(m, CMD_CLOSE_WINDOW, "Cerrar ventana", 'W', true, true);
  Add(m, CMD_QUIT, "Salir de Andromeda", 'Q', true);
}

void BuildEdit(CefRefPtr<CefMenuModel> m) {
  Add(m, CMD_UNDO, "Deshacer", 'Z', true);
  Add(m, CMD_REDO, "Rehacer", 'Z', true, true);
  m->AddSeparator();
  Add(m, CMD_CUT, "Cortar", 'X', true);
  Add(m, CMD_COPY, "Copiar", 'C', true);
  Add(m, CMD_PASTE, "Pegar", 'V', true);
  Add(m, CMD_SELECT_ALL, "Seleccionar todo", 'A', true);
  m->AddSeparator();
  Add(m, CMD_FIND, "Buscar en la página…", 'F', true);
}

void BuildView(CefRefPtr<CefMenuModel> m, MainWindow* w) {
  Add(m, CMD_ZOOM_IN, "Acercar", VK_PLUS, true);
  Add(m, CMD_ZOOM_OUT, "Alejar", VK_MINUS, true);
  Add(m, CMD_ZOOM_RESET, "Tamaño real", '0', true);
  m->AddSeparator();
  Add(m, CMD_FULLSCREEN, "Pantalla completa", VK_F11);
  m->AddCheckItem(CMD_TOGGLE_MENUBAR, "Barra de menú siempre visible");
  m->SetChecked(CMD_TOGGLE_MENUBAR, Settings::Get().GetString("menubar") == "always");
  m->AddCheckItem(CMD_TOGGLE_WEIGHT, "Barra de peso del sitio");
  m->SetAccelerator(CMD_TOGGLE_WEIGHT, 'E', true, true, false);
  m->SetChecked(CMD_TOGGLE_WEIGHT, Settings::Get().GetBool("weightbar"));
  m->AddSeparator();
  Add(m, CMD_VIEW_SOURCE, "Código fuente de la página", 'U', true);
  Add(m, CMD_PAGE_INFO, "Información de la página", 'I', true);
  Tab* t = w ? w->Active() : nullptr;
  const bool web = t && t->url.rfind("http", 0) == 0;
  m->SetEnabled(CMD_VIEW_SOURCE, t && t->url.rfind("view-source:", 0) != 0);
  m->SetEnabled(CMD_PAGE_INFO, t != nullptr);
  (void)web;
}

void BuildHistory(CefRefPtr<CefMenuModel> m, AppMenuDelegate* d, MainWindow* w) {
  Tab* t = w ? w->Active() : nullptr;
  Add(m, CMD_BACK, "Atrás", VK_LEFT, false, false, true);
  Add(m, CMD_FORWARD, "Adelante", VK_RIGHT, false, false, true);
  Add(m, CMD_HOME, "Inicio", VK_HOME, false, false, true);
  m->SetEnabled(CMD_BACK, t && t->can_back);
  m->SetEnabled(CMD_FORWARD, t && t->can_forward);
  m->AddSeparator();
  Add(m, CMD_HISTORY, "Mostrar todo el historial", 'H', true);
  CefRefPtr<CefListValue> recent = Store::Get().History("", 15);
  if (recent->GetSize()) {
    m->AddSeparator();
    for (size_t i = 0; i < recent->GetSize(); ++i) {
      auto e = recent->GetDictionary(i);
      const std::string url = e->GetString("url").ToString();
      std::string title = e->GetString("title").ToString();
      if (title.empty()) title = url;
      m->AddItem(CMD_URL_FIRST + static_cast<int>(d->urls.size()), Shorten(title));
      d->urls.push_back(url);
    }
  }
}

void BuildBookmarks(CefRefPtr<CefMenuModel> m, AppMenuDelegate* d, MainWindow* w) {
  Tab* t = w ? w->Active() : nullptr;
  const bool on = t && Store::Get().IsBookmarked(t->url);
  Add(m, CMD_TOGGLE_BOOKMARK, on ? "Quitar esta página de favoritos" : "Agregar esta página a favoritos",
      'D', true);
  m->SetEnabled(CMD_TOGGLE_BOOKMARK, t && t->url.rfind("http", 0) == 0);
  Add(m, CMD_BOOKMARKS, "Mostrar todos los favoritos", 'O', true, true);
  CefRefPtr<CefListValue> list = Store::Get().Bookmarks();
  if (list->GetSize()) {
    m->AddSeparator();
    for (size_t i = 0; i < list->GetSize() && i < 40; ++i) {
      auto e = list->GetDictionary(i);
      const std::string url = e->GetString("url").ToString();
      std::string title = e->GetString("title").ToString();
      if (title.empty()) title = url;
      m->AddItem(CMD_URL_FIRST + static_cast<int>(d->urls.size()), Shorten(title));
      d->urls.push_back(url);
    }
  }
}

void BuildTools(CefRefPtr<CefMenuModel> m) {
  Add(m, CMD_PASSWORDS, "Contraseñas");
  Add(m, CMD_SCREENSHOTS, "Capturas");
  Add(m, CMD_PAGE_INFO, "Información de la página", 'I', true);
  Add(m, CMD_TOGGLE_WEIGHT, "Peso del sitio", 'E', true, true);
  Add(m, CMD_RELOAD_NO_MEDIA, "Recargar sin multimedia");
  m->AddSeparator();
  Add(m, CMD_DEVTOOLS, "Herramientas de desarrollador", VK_F12);
  Add(m, CMD_VIEW_SOURCE, "Código fuente de la página", 'U', true);
  m->AddSeparator();
  Add(m, CMD_CLEAR_DATA, "Privacidad y datos de navegación");
  Add(m, CMD_INTERFACE, "Personalizar la interfaz");
  Add(m, CMD_SETTINGS, "Configuración");
}

void BuildHelp(CefRefPtr<CefMenuModel> m) {
  Add(m, CMD_SHORTCUTS, "Atajos de teclado");
  Add(m, CMD_SOURCE_CODE, "Código fuente de Andromeda (GitHub)");
  Add(m, CMD_LICENSE, "Licencia");
  m->AddSeparator();
  Add(m, CMD_ABOUT, "Acerca de Andromeda");
}

void BuildMain(CefRefPtr<CefMenuModel> m, AppMenuDelegate* d, MainWindow* w) {
  Add(m, CMD_NEW_TAB, "Nueva pestaña", 'T', true);
  Add(m, CMD_NEW_WINDOW, "Nueva ventana", 'N', true);
  m->AddSeparator();
  BuildHistory(m->AddSubMenu(28450, "Historial"), d, w);
  BuildBookmarks(m->AddSubMenu(28451, "Favoritos"), d, w);
  Add(m, CMD_PASSWORDS, "Contraseñas");
  Add(m, CMD_SCREENSHOTS, "Capturas");
  m->AddSeparator();
  Add(m, CMD_ZOOM_IN, "Acercar", VK_PLUS, true);
  Add(m, CMD_ZOOM_OUT, "Alejar", VK_MINUS, true);
  Add(m, CMD_ZOOM_RESET, "Tamaño real", '0', true);
  Add(m, CMD_FULLSCREEN, "Pantalla completa", VK_F11);
  m->AddSeparator();
  Add(m, CMD_FIND, "Buscar en la página…", 'F', true);
  Add(m, CMD_PRINT, "Imprimir…", 'P', true);
  Add(m, CMD_SAVE_PDF, "Guardar como PDF…", 'S', true);
  Add(m, CMD_SCREENSHOT, "Captura de pantalla…", 'S', true, true);
  m->AddSeparator();
  BuildTools(m->AddSubMenu(28452, "Más herramientas"));
  BuildHelp(m->AddSubMenu(28453, "Ayuda"));
  m->AddSeparator();
  Add(m, CMD_SETTINGS, "Configuración");
  Add(m, CMD_QUIT, "Salir", 'Q', true);
}

CefRefPtr<CefFrame> EditFrame(CefRefPtr<CefBrowser> b) {
  if (!b) return nullptr;
  CefRefPtr<CefFrame> f = b->GetFocusedFrame();
  return f ? f : b->GetMainFrame();
}

}  // namespace

void ApplyMenuTheme(CefRefPtr<CefWindow> w) {
  if (!w) return;
  w->SetThemeColor(CEF_ColorMenuBackground, kBg);
  w->SetThemeColor(CEF_ColorMenuBorder, CefColorSetARGB(255, 38, 43, 69));
  w->SetThemeColor(CEF_ColorMenuSeparator, CefColorSetARGB(255, 38, 43, 69));
  w->SetThemeColor(CEF_ColorMenuItemBackgroundHighlighted, kBgHover);
  w->SetThemeColor(CEF_ColorMenuItemBackgroundSelected, kBgHover);
  w->SetThemeColor(CEF_ColorMenuItemForeground, kText);
  w->SetThemeColor(CEF_ColorMenuItemForegroundHighlighted, CefColorSetARGB(255, 255, 255, 255));
  w->SetThemeColor(CEF_ColorMenuItemForegroundSelected, CefColorSetARGB(255, 255, 255, 255));
  w->SetThemeColor(CEF_ColorMenuItemForegroundSecondary, kMuted);
  w->SetThemeColor(CEF_ColorMenuItemForegroundDisabled, CefColorSetARGB(255, 74, 80, 120));
  w->SetThemeColor(CEF_ColorMenuIcon, kMuted);
  w->SetThemeColor(CEF_ColorMenuDropmarker, kMuted);
}

void StyleMenu(CefRefPtr<CefMenuModel> m) {
  if (!m) return;
  m->SetColorAt(-1, CEF_MENU_COLOR_BACKGROUND, kBg);
  m->SetColorAt(-1, CEF_MENU_COLOR_BACKGROUND_HOVERED, kBgHover);
  m->SetColorAt(-1, CEF_MENU_COLOR_TEXT, kText);
  m->SetColorAt(-1, CEF_MENU_COLOR_TEXT_HOVERED, CefColorSetARGB(255, 255, 255, 255));
  m->SetColorAt(-1, CEF_MENU_COLOR_TEXT_ACCELERATOR, kMuted);
  m->SetColorAt(-1, CEF_MENU_COLOR_TEXT_ACCELERATOR_HOVERED, kAccent);
  m->SetFontListAt(-1, "Inter, Cantarell, Noto Sans, 13px");
  for (size_t i = 0; i < m->GetCount(); ++i)
    if (m->GetTypeAt(i) == MENUITEMTYPE_SUBMENU) StyleMenu(m->GetSubMenuAt(i));
}

void ShowAppMenu(MainWindow* w, const std::string& name, const CefPoint& pt) {
  if (!w || !w->window()) return;
  CefRefPtr<AppMenuDelegate> d = new AppMenuDelegate(w->id());
  CefRefPtr<CefMenuModel> m = CefMenuModel::CreateMenuModel(d);
  if (name == "file") BuildFile(m);
  else if (name == "edit") BuildEdit(m);
  else if (name == "view") BuildView(m, w);
  else if (name == "history") BuildHistory(m, d.get(), w);
  else if (name == "bookmarks") BuildBookmarks(m, d.get(), w);
  else if (name == "tools") BuildTools(m);
  else if (name == "help") BuildHelp(m);
  else BuildMain(m, d.get(), w);
  StyleMenu(m);
  CefPoint at = pt;
  if (name == "main") {
    // Alineado al borde derecho del botón: CEF ubica siempre la esquina izquierda,
    // así que se estima el ancho a partir de los textos (fuente de 13 px).
    size_t label = 0, accel = 0;
    for (size_t i = 0; i < m->GetCount(); ++i) {
      label = std::max(label, m->GetLabelAt(i).ToString().size());
      int key = 0;
      bool sh = false, ct = false, al = false;
      if (m->GetAcceleratorAt(i, key, sh, ct, al))
        accel = std::max<size_t>(accel, 1 + (ct ? 5 : 0) + (sh ? 6 : 0) + (al ? 4 : 0) + (key >= 0x70 ? 2 : 0));
    }
    const int width = std::clamp(static_cast<int>(label * 6 + accel * 6 + 45), 180, 460);
    at.x -= width;
  }
  w->window()->ShowMenu(m, at, CEF_MENU_ANCHOR_TOPLEFT);
}

void SavePagePdf(CefRefPtr<CefBrowser> b) {
  if (!b) return;
  std::string name = "pagina";
  if (MainWindow* w = Browser::Get().WindowFor(b))
    if (Tab* t = w->FindByBrowser(b)) name = t->title.empty() ? HostOf(t->url) : t->title;
  for (char& c : name)
    if (c == '/' || c == '\\' || c == ':' || c == '*' || c == '?' || c == '"' || c == '<' ||
        c == '>' || c == '|')
      c = '-';
  const int bid = b->GetIdentifier();
  b->GetHost()->RunFileDialog(
      FILE_DIALOG_SAVE, "Guardar página como PDF",
      UserDir("DOCUMENTS", "Documents") + "/" + Shorten(name, 80) + ".pdf", {".pdf"},
      new FileDialog([b, bid](std::string path) {
        if (path.empty()) return;
        CefPdfPrintSettings ps;
        ps.paper_width = 8.27;  // A4
        ps.paper_height = 11.69;
        ps.print_background = 1;
        ps.margin_type = PDF_PRINT_MARGIN_DEFAULT;
        b->GetHost()->PrintToPDF(path, ps, new PdfDone([bid](std::string p, bool ok) {
          if (MainWindow* w = Browser::Get().WindowForBrowserId(bid)) {
            CefRefPtr<CefDictionaryValue> d = CefDictionaryValue::Create();
            d->SetString("text", ok ? "PDF guardado en " + p : "No se pudo guardar el PDF");
            w->SendCommand("toast", Json(d));
          }
        }));
      }, ".pdf"));
}

void CopyToClipboard(MainWindow* w, const std::string& text) {
  if (!w) return;
  CefRefPtr<CefDictionaryValue> d = CefDictionaryValue::Create();
  d->SetString("text", text);
  w->SendCommand("copy", Json(d));
}

void RunCommand(MainWindow* w, int cmd) {
  if (!w) return;
  Tab* t = w->Active();
  CefRefPtr<CefBrowser> b = t ? t->browser : nullptr;
  Browser& app = Browser::Get();
  switch (cmd) {
    case CMD_NEW_TAB: w->NewTab(kNewTabUrl); w->SendCommand("focus-url"); break;
    case CMD_NEW_WINDOW: app.NewWindow(kNewTabUrl); break;
    case CMD_OPEN_FILE:
      if (b) {
        const int wid = w->id();
        b->GetHost()->RunFileDialog(
            FILE_DIALOG_OPEN, "Abrir archivo", UserDir("DOCUMENTS", "Documents") + "/", {},
            new FileDialog([wid](std::string path) {
              if (path.empty()) return;
              for (MainWindow* x : Browser::Get().Windows())
                if (x->id() == wid) x->NewTab("file://" + path);
            }));
      }
      break;
    case CMD_SAVE_PDF: SavePagePdf(b); break;
    case CMD_PRINT: if (b) b->GetHost()->Print(); break;
    case CMD_SCREENSHOT: if (b) app.client()->TakeScreenshot(b); break;
    case CMD_CLOSE_TAB: if (t) w->CloseTab(t->id); break;
    case CMD_CLOSE_WINDOW: if (w->window()) w->window()->Close(); break;
    case CMD_QUIT: app.Quit(); break;
    case CMD_UNDO: if (auto f = EditFrame(b)) f->Undo(); break;
    case CMD_REDO: if (auto f = EditFrame(b)) f->Redo(); break;
    case CMD_CUT: if (auto f = EditFrame(b)) f->Cut(); break;
    case CMD_COPY: if (auto f = EditFrame(b)) f->Copy(); break;
    case CMD_PASTE: if (auto f = EditFrame(b)) f->Paste(); break;
    case CMD_SELECT_ALL: if (auto f = EditFrame(b)) f->SelectAll(); break;
    case CMD_FIND: w->SendCommand("find"); break;
    case CMD_ZOOM_IN: w->ZoomStep(1); break;
    case CMD_ZOOM_OUT: w->ZoomStep(-1); break;
    case CMD_ZOOM_RESET: w->ZoomStep(0); break;
    case CMD_FULLSCREEN:
      if (auto win = w->window()) win->SetFullscreen(!win->IsFullscreen());
      break;
    case CMD_TOGGLE_MENUBAR: {
      CefRefPtr<CefDictionaryValue> d = CefDictionaryValue::Create();
      d->SetString("menubar", Settings::Get().GetString("menubar") == "always" ? "alt" : "always");
      Settings::Get().Merge(d);
      app.Broadcast("settings", Json(Settings::Get().ToDictionary()));
      break;
    }
    case CMD_TOGGLE_WEIGHT: SetBool("weightbar", !Settings::Get().GetBool("weightbar")); break;
    case CMD_VIEW_SOURCE:
      if (t && t->url.rfind("view-source:", 0) != 0) w->NewTab("view-source:" + t->url, true, t->id);
      break;
    case CMD_PAGE_INFO: if (t) OpenPageInfo(t->id); break;
    case CMD_BACK: if (b) b->GoBack(); break;
    case CMD_FORWARD: if (b) b->GoForward(); break;
    case CMD_HOME: w->Navigate(kNewTabUrl); break;
    case CMD_RELOAD: if (b) b->Reload(); break;
    case CMD_RELOAD_NOCACHE: if (b) b->ReloadIgnoreCache(); break;
    case CMD_RELOAD_NO_MEDIA:
      if (b) {
        Weights::Get().SetNoMediaNext(b->GetIdentifier(), true);
        b->ReloadIgnoreCache();
        if (!Settings::Get().GetBool("weightbar")) SetBool("weightbar", true);
      }
      break;
    case CMD_HISTORY: w->NewTab("andromeda://history/"); break;
    case CMD_TOGGLE_BOOKMARK:
      if (t && t->url.rfind("http", 0) == 0) Store::Get().ToggleBookmark(t->url, t->title);
      w->PushState();
      break;
    case CMD_BOOKMARKS: w->NewTab("andromeda://bookmarks/"); break;
    case CMD_PASSWORDS: w->NewTab("andromeda://passwords/"); break;
    case CMD_SCREENSHOTS: w->NewTab("andromeda://screenshots/"); break;
    case CMD_DEVTOOLS: OpenDevTools(b); break;
    case CMD_CLEAR_DATA: w->NewTab("andromeda://settings/#privacidad"); break;
    case CMD_SETTINGS: w->NewTab("andromeda://settings/"); break;
    case CMD_INTERFACE: w->NewTab("andromeda://settings/#interfaz"); break;
    case CMD_SHORTCUTS: w->NewTab("andromeda://settings/#atajos"); break;
    case CMD_ABOUT: w->NewTab("andromeda://settings/#acerca"); break;
    case CMD_SOURCE_CODE: w->NewTab("https://github.com/fersbrando/andromeda"); break;
    case CMD_LICENSE: w->NewTab("https://github.com/fersbrando/andromeda/blob/main/LICENSE"); break;
    default: break;
  }
}

// ---------------------------------------------------------------------------
// Menú contextual
// ---------------------------------------------------------------------------

void BuildContextMenu(CefRefPtr<CefBrowser> browser, CefRefPtr<CefContextMenuParams> p,
                      CefRefPtr<CefMenuModel> m) {
  MainWindow* w = Browser::Get().WindowFor(browser);
  const bool shell = w && w->IsShell(browser);
  const int flags = p->GetTypeFlags();
  const int edit = p->GetEditStateFlags();
  m->Clear();

  // Interfaz del navegador: solo edición en la barra de direcciones.
  if (p->IsEditable()) {
    std::vector<CefString> sugg;
    if (!p->GetMisspelledWord().empty() && p->GetDictionarySuggestions(sugg)) {
      for (size_t i = 0; i < sugg.size() && i < 5; ++i)
        m->AddItem(MENU_ID_SPELLCHECK_SUGGESTION_0 + static_cast<int>(i), sugg[i]);
      if (sugg.empty()) {
        m->AddItem(MENU_ID_NO_SPELLING_SUGGESTIONS, "Sin sugerencias");
        m->SetEnabled(MENU_ID_NO_SPELLING_SUGGESTIONS, false);
      }
      m->AddItem(MENU_ID_ADD_TO_DICTIONARY, "Agregar al diccionario");
      m->AddSeparator();
    }
    Add(m, MENU_ID_UNDO, "Deshacer", 'Z', true);
    Add(m, MENU_ID_REDO, "Rehacer", 'Z', true, true);
    m->AddSeparator();
    Add(m, MENU_ID_CUT, "Cortar", 'X', true);
    Add(m, MENU_ID_COPY, "Copiar", 'C', true);
    Add(m, MENU_ID_PASTE, "Pegar", 'V', true);
    Add(m, MENU_ID_SELECT_ALL, "Seleccionar todo", 'A', true);
    m->SetEnabled(MENU_ID_UNDO, edit & CM_EDITFLAG_CAN_UNDO);
    m->SetEnabled(MENU_ID_REDO, edit & CM_EDITFLAG_CAN_REDO);
    m->SetEnabled(MENU_ID_CUT, edit & CM_EDITFLAG_CAN_CUT);
    m->SetEnabled(MENU_ID_COPY, edit & CM_EDITFLAG_CAN_COPY);
    m->SetEnabled(MENU_ID_PASTE, edit & CM_EDITFLAG_CAN_PASTE);
    StyleMenu(m);
    return;
  }
  if (shell) return;  // sin menú en el resto de la interfaz

  if (flags & CM_TYPEFLAG_LINK) {
    m->AddItem(CMD_LINK_NEW_TAB, "Abrir enlace en una pestaña nueva");
    m->AddItem(CMD_LINK_NEW_WINDOW, "Abrir enlace en una ventana nueva");
    m->AddSeparator();
    m->AddItem(CMD_LINK_BOOKMARK, "Agregar enlace a favoritos");
    m->AddItem(CMD_LINK_SAVE, "Guardar enlace como…");
    m->AddItem(CMD_LINK_COPY, "Copiar dirección del enlace");
    m->AddSeparator();
  }
  if (p->GetMediaType() == CM_MEDIATYPE_IMAGE && !p->GetSourceUrl().empty()) {
    m->AddItem(CMD_IMAGE_NEW_TAB, "Abrir imagen en una pestaña nueva");
    m->AddItem(CMD_IMAGE_SAVE, "Guardar imagen como…");
    m->AddItem(CMD_IMAGE_COPY_URL, "Copiar dirección de la imagen");
    m->AddSeparator();
  } else if ((p->GetMediaType() == CM_MEDIATYPE_VIDEO || p->GetMediaType() == CM_MEDIATYPE_AUDIO) &&
             !p->GetSourceUrl().empty()) {
    m->AddItem(CMD_MEDIA_NEW_TAB, "Abrir multimedia en una pestaña nueva");
    m->AddItem(CMD_IMAGE_SAVE, "Guardar multimedia como…");
    m->AddItem(CMD_IMAGE_COPY_URL, "Copiar dirección del archivo");
    m->AddSeparator();
  }
  if (flags & CM_TYPEFLAG_SELECTION) {
    Add(m, MENU_ID_COPY, "Copiar", 'C', true);
    std::string sel = p->GetSelectionText().ToString();
    m->AddItem(CMD_SEARCH_SELECTION, "Buscar «" + Shorten(sel, 30) + "» en la web");
    m->AddSeparator();
  }
  if (!(flags & (CM_TYPEFLAG_LINK | CM_TYPEFLAG_SELECTION)) &&
      p->GetMediaType() == CM_MEDIATYPE_NONE) {
    Tab* t = w ? w->FindByBrowser(browser) : nullptr;
    Add(m, MENU_ID_BACK, "Atrás", VK_LEFT, false, false, true);
    Add(m, MENU_ID_FORWARD, "Adelante", VK_RIGHT, false, false, true);
    Add(m, MENU_ID_RELOAD, "Recargar", VK_F5);
    m->SetEnabled(MENU_ID_BACK, browser->CanGoBack());
    m->SetEnabled(MENU_ID_FORWARD, browser->CanGoForward());
    m->AddSeparator();
    Add(m, CMD_SAVE_PDF, "Guardar como PDF…", 'S', true);
    Add(m, CMD_PRINT, "Imprimir…", 'P', true);
    Add(m, CMD_SCREENSHOT, "Captura de pantalla…", 'S', true, true);
    Add(m, CMD_COPY_PAGE_URL, "Copiar dirección de la página");
    if (t && t->url.rfind("http", 0) == 0) {
      const bool on = Store::Get().IsBookmarked(t->url);
      Add(m, CMD_TOGGLE_BOOKMARK, on ? "Quitar de favoritos" : "Agregar a favoritos", 'D', true);
    }
    m->AddSeparator();
    Add(m, CMD_VIEW_SOURCE, "Ver código fuente", 'U', true);
    Add(m, CMD_PAGE_INFO, "Ver información de la página", 'I', true);
    m->SetEnabled(CMD_VIEW_SOURCE, p->GetPageUrl().ToString().rfind("view-source:", 0) != 0);
  }
  if (m->GetCount() && m->GetTypeAt(m->GetCount() - 1) != MENUITEMTYPE_SEPARATOR) m->AddSeparator();
  Add(m, CMD_INSPECT, "Inspeccionar", 'I', true, true);
  StyleMenu(m);
}

bool RunContextCommand(CefRefPtr<CefBrowser> browser, CefRefPtr<CefContextMenuParams> p, int cmd) {
  MainWindow* w = Browser::Get().WindowFor(browser);
  if (!w) return false;
  Tab* t = w->FindByBrowser(browser);
  const std::string link = p->GetLinkUrl().ToString();
  const std::string src = p->GetSourceUrl().ToString();
  switch (cmd) {
    case CMD_LINK_NEW_TAB: w->NewTab(link, false, t ? t->id : -1); return true;
    case CMD_LINK_NEW_WINDOW: Browser::Get().NewWindow(link); return true;
    case CMD_LINK_COPY: CopyToClipboard(w, link); return true;
    case CMD_LINK_BOOKMARK: {
      std::string title = p->GetLinkUrl().ToString();
      Store::Get().AddBookmark(link, title);
      w->PushState();
      return true;
    }
    case CMD_LINK_SAVE: browser->GetHost()->StartDownload(link); return true;
    case CMD_IMAGE_NEW_TAB:
    case CMD_MEDIA_NEW_TAB: w->NewTab(src, false, t ? t->id : -1); return true;
    case CMD_IMAGE_COPY_URL: CopyToClipboard(w, src); return true;
    case CMD_IMAGE_SAVE: browser->GetHost()->StartDownload(src); return true;
    case CMD_COPY_PAGE_URL: CopyToClipboard(w, p->GetPageUrl()); return true;
    case CMD_SEARCH_SELECTION: {
      std::string url = Settings::Get().GetString("search_url");
      const auto pos = url.find("%s");
      if (pos != std::string::npos)
        url.replace(pos, 2, UrlEncode(p->GetSelectionText().ToString()));
      w->NewTab(url, true, t ? t->id : -1);
      return true;
    }
    case CMD_INSPECT: OpenDevTools(browser, p->GetXCoord(), p->GetYCoord()); return true;
    case CMD_SAVE_PDF: SavePagePdf(browser); return true;
    case CMD_PRINT: browser->GetHost()->Print(); return true;
    case CMD_SCREENSHOT: Browser::Get().client()->TakeScreenshot(browser); return true;
    case CMD_TOGGLE_BOOKMARK:
      if (t) Store::Get().ToggleBookmark(t->url, t->title);
      w->PushState();
      return true;
    case CMD_VIEW_SOURCE:
      if (t) w->NewTab("view-source:" + t->url, true, t->id);
      return true;
    case CMD_PAGE_INFO: if (t) OpenPageInfo(t->id); return true;
    default: return false;  // los de CEF (atrás, copiar, ortografía...) siguen por defecto
  }
}

}  // namespace andromeda

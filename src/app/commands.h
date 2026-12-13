// Andromeda — comandos del navegador, menús nativos (barra de menú, menú principal y
// menú contextual) con los colores de Andromeda.
#pragma once

#include <string>
#include <vector>

#include "include/cef_browser.h"
#include "include/cef_context_menu_handler.h"
#include "include/cef_menu_model.h"
#include "include/views/cef_window.h"

namespace andromeda {

class MainWindow;

// Identificadores dentro del rango que CEF reserva para el usuario (26500–28500).
enum Command : int {
  CMD_NEW_TAB = 26500, CMD_NEW_WINDOW, CMD_OPEN_FILE, CMD_SAVE_PDF, CMD_PRINT,
  CMD_SCREENSHOT, CMD_CLOSE_TAB, CMD_CLOSE_WINDOW, CMD_QUIT,
  CMD_UNDO, CMD_REDO, CMD_CUT, CMD_COPY, CMD_PASTE, CMD_SELECT_ALL, CMD_FIND,
  CMD_ZOOM_IN, CMD_ZOOM_OUT, CMD_ZOOM_RESET, CMD_FULLSCREEN, CMD_TOGGLE_MENUBAR,
  CMD_TOGGLE_WEIGHT, CMD_VIEW_SOURCE, CMD_PAGE_INFO,
  CMD_BACK, CMD_FORWARD, CMD_HOME, CMD_RELOAD, CMD_RELOAD_NOCACHE, CMD_RELOAD_NO_MEDIA,
  CMD_HISTORY, CMD_TOGGLE_BOOKMARK, CMD_BOOKMARKS,
  CMD_PASSWORDS, CMD_SCREENSHOTS, CMD_DEVTOOLS, CMD_CLEAR_DATA, CMD_SETTINGS, CMD_INTERFACE,
  CMD_ABOUT, CMD_SHORTCUTS, CMD_SOURCE_CODE, CMD_LICENSE,
  // Menú contextual
  CMD_LINK_NEW_TAB, CMD_LINK_NEW_WINDOW, CMD_LINK_COPY, CMD_LINK_BOOKMARK, CMD_LINK_SAVE,
  CMD_IMAGE_NEW_TAB, CMD_IMAGE_COPY_URL, CMD_IMAGE_SAVE, CMD_MEDIA_NEW_TAB,
  CMD_SEARCH_SELECTION, CMD_INSPECT, CMD_COPY_PAGE_URL,
  // Entradas dinámicas (historial y favoritos en los menús)
  CMD_URL_FIRST = 27500, CMD_URL_LAST = 28400,
};

// Colores de Andromeda para un menú nativo y sus submenús.
// Colores nativos de los menús (fondo, borde y separadores) para una ventana.
void ApplyMenuTheme(CefRefPtr<CefWindow> window);
void StyleMenu(CefRefPtr<CefMenuModel> menu);
// Muestra un menú de la aplicación: file, edit, view, history, bookmarks, tools, help o main.
void ShowAppMenu(MainWindow* w, const std::string& name, const CefPoint& screen_point);
// Ejecuta un comando sobre una ventana y su pestaña activa.
void RunCommand(MainWindow* w, int cmd);
// Guarda la página de un navegador como PDF A4 (pregunta dónde).
void SavePagePdf(CefRefPtr<CefBrowser> browser);
// Menú contextual propio.
void BuildContextMenu(CefRefPtr<CefBrowser> browser, CefRefPtr<CefContextMenuParams> params,
                      CefRefPtr<CefMenuModel> model);
bool RunContextCommand(CefRefPtr<CefBrowser> browser, CefRefPtr<CefContextMenuParams> params,
                       int cmd);
// Copia texto al portapapeles (a través de la interfaz de la ventana).
void CopyToClipboard(MainWindow* w, const std::string& text);

}  // namespace andromeda

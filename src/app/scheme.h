// Andromeda — esquema interno andromeda://
//
//   andromeda://ui/<ruta>        -> archivo en <exe>/ui/<ruta>  (css, js, imágenes)
//   andromeda://<página>/...     -> <exe>/ui/<página>.html       (newtab, settings, error…)
#pragma once

#include "include/cef_scheme.h"

namespace andromeda {

constexpr char kScheme[] = "andromeda";

// Registro del esquema: se llama en TODOS los procesos (OnRegisterCustomSchemes).
void RegisterSchemes(CefRawPtr<CefSchemeRegistrar> registrar);
// Instala la fábrica de respuestas: solo en el proceso del navegador.
void InstallSchemeHandler();

// Devuelve true si la URL pertenece a una página interna de confianza.
bool IsInternalUrl(const std::string& url);

}  // namespace andromeda

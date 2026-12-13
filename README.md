# Andromeda

Navegador web enfocado en la privacidad y en las herramientas para desarrolladores.
Andromeda nació en C como un homenaje a Netscape. Ahora usa el motor de Chromium a través de
[CEF](https://github.com/chromiumembedded/cef) (Chromium Embedded Framework), y toda la
interfaz y las funciones son propias.

| Versión | Nombre | Estado |
|---|---|---|
| Alfa / beta | **M31** | En desarrollo |
| Estable | **NGC 224** | Planificada |

> M31 y NGC 224 son los dos nombres de catálogo de la galaxia de Andrómeda.

## Qué hay en M31 alpha 0.2

- Pantalla de inicio de 450×700 con una galaxia animada y una barra de carga.
- Ventana con pestañas, barra de direcciones (busca o navega), atrás, adelante y recargar.
- **Configuración inicial de privacidad**: muestra todos los registros que guarda el navegador
  (historial, cookies, caché, contraseñas, formularios, descargas, permisos y registro de red).
  Tiene tres niveles: *Estándar*, *Estricta* e *Hiperprivacidad*.
- Protecciones: bloqueo de cookies de terceros, *Global Privacy Control* y *Do Not Track*,
  modo solo HTTPS, IP local oculta en WebRTC y opción de borrar todo al cerrar.
  En hiperprivacidad el perfil vive solo en memoria.
- Páginas de error propias para errores de red y respuestas HTTP 1xx–5xx, con la opción
  "Ver respuesta original del servidor".
- Zoom, buscar en la página, capturas de pantalla, pantalla completa y DevTools de Chromium.
- **Historial**, **favoritos** y **contraseñas** (cifradas con AES-256-GCM y guardadas solo
  después de confirmar), cada uno con su página: `andromeda://history`, `andromeda://bookmarks`
  y `andromeda://passwords`.
- **Contraseñas completas**: en los formularios de inicio de sesión aparece la lista de cuentas
  guardadas del sitio; desde `andromeda://passwords` se puede "Ir e ingresar", editar, ver el
  historial de cambios (fecha, hora y contraseña anterior), exportar a CSV o JSON, importar desde
  Chrome, Firefox o Bitwarden y generar un informe PDF A4 con el diseño de Andromeda.
- **Capturas**: al tocar la cámara (o `Ctrl+Shift+S`) se elige recortar un área, el área visible o
  la página completa. En `andromeda://screenshots` se ven todas, filtradas por fecha, sitio o tipo,
  y se pueden abrir, copiar, eliminar o abrir su carpeta.
- **Buscadores editables**: agregar, quitar y elegir el predeterminado.
- **Nueva pestaña configurable**: galaxia animada o fondo simple, y mostrar u ocultar el logo,
  los atajos y las páginas más visitadas.
- **Temas de sitios**: Google con los colores de Andromeda y su logo dibujado con estrellas.
- **Varias ventanas**: `Ctrl+N` abre otra; las pestañas se reordenan arrastrándolas, pasan a otra
  ventana soltándolas en su barra o se separan en una ventana nueva soltándolas afuera.
- **Menús propios** con los colores de Andromeda: menú principal (botón de menú), menú contextual (enlaces,
  imágenes, selección, edición, ortografía, "Ver código fuente" en una pestaña, imprimir,
  inspeccionar) y **barra de menú** que aparece al apretar `Alt` (`Alt+A`, `E`, `V`, `H`, `F`, `R`, `Y`).
- **Información de la página** (`Ctrl+I` o el candado): general, medios (vista previa y guardar),
  permisos por sitio, seguridad y certificado (con huella SHA-256), cookies y datos del sitio, y peso.
- **Peso del sitio** (`Ctrl+Shift+E`): barra con los bytes por tipo de archivo, peso sin
  multimedia y botones para recargar sin imágenes ni videos o sin caché.
- **Interfaz configurable** (`andromeda://settings/#interfaz`): qué menús tiene la barra de menú,
  qué botones tiene la barra de herramientas y si la barra de menú se muestra siempre, con `Alt` o nunca.
- **Favicons** de los sitios en pestañas, historial, favoritos, contraseñas y nueva pestaña.
- **Estilos propios** para los listados de directorios de servidores (Apache, nginx, Python) y de
  `file://`, para el código fuente (`view-source:`) y para DevTools, que se abre en su propia ventana.
- No usa servicios de Google: sin telemetría, sin pings y sin actualizaciones de componentes.

### Atajos

| Atajo | Acción |
|---|---|
| `Ctrl+T` / `Ctrl+W` | Abrir / cerrar pestaña |
| `Ctrl+N` / `Ctrl+Shift+W` | Abrir / cerrar ventana |
| `Ctrl+Q` | Salir |
| `Alt` | Mostrar la barra de menú |
| `Ctrl+P` / `Ctrl+S` | Imprimir / guardar como PDF |
| `Ctrl+U` | Ver código fuente en una pestaña |
| `Ctrl+I` | Información de la página |
| `Ctrl+Shift+E` | Barra de peso del sitio |
| `Ctrl+O` | Abrir un archivo |
| `Ctrl+Tab`, `Ctrl+RePág/AvPág` | Cambiar de pestaña |
| `Ctrl+L` | Ir a la barra de direcciones |
| `Ctrl+F` | Buscar en la página |
| `Ctrl +` / `Ctrl -` / `Ctrl 0` | Zoom |
| `Ctrl+Shift+S` | Captura: recortar, área visible o página completa (en `~/Imágenes/Andromeda`) |
| `F12`, `Ctrl+Shift+I` | Herramientas de desarrollador |
| `F5`, `Ctrl+R`, `Ctrl+Shift+R` | Recargar (la última opción ignora la caché) |
| `Alt+←` / `Alt+→` | Atrás / adelante |
| `F11` | Pantalla completa |
| `Ctrl+H` | Historial |
| `Ctrl+D` | Agregar o quitar de favoritos |
| `Ctrl+Shift+O` | Favoritos |
| `Ctrl+Shift+P` | Volver a la configuración inicial de privacidad |

## Compilar en Linux

Requisitos: `gcc`/`g++` 11 o superior, `cmake` 3.21 o superior, `make` o `ninja`, `curl` y `python3`.

```bash
scripts/fetch_cef.sh                       # descarga CEF (~340 MB) en third_party/cef
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j$(nproc)
./build/andromeda/andromeda                # también acepta URLs: andromeda https://ejemplo.com
```

### Sandbox de Chromium

En las versiones de desarrollo, Andromeda corre **sin** el sandbox de Chromium, porque
`chrome-sandbox` necesita ser propiedad de root y tener SUID. Para activarlo:

```bash
cmake -B build -DANDROMEDA_USE_SANDBOX=ON
cmake --build build -j$(nproc)              # pide sudo para ajustar chrome-sandbox
```

Los paquetes de M31 beta van a traer el sandbox activado.

## Estructura

```
linux/              punto de entrada para Linux
src/app/            núcleo en C++ (CEF): ventanas, pestañas, privacidad, esquema andromeda://
src/resources/ui/   interfaz en HTML/CSS/JS (splash, barra, configuración, páginas de error)
plugins/            complementos (servidor de desarrollo local, Tailscale…)
windows/, android/  próximas plataformas
docs/               hoja de ruta y documentación
scripts/            utilidades de compilación
```

Las páginas internas se sirven desde el esquema `andromeda://` (`andromeda://settings`,
`andromeda://setup`, `andromeda://newtab`). Solo esas páginas pueden hablar con el
navegador, y las webs no pueden abrirlas por su cuenta.

Configuración y perfil:

- `~/.config/andromeda/settings.json`
- `~/.local/share/andromeda/profile/`

## Hoja de ruta

Ver [docs/ROADMAP.md](docs/ROADMAP.md).

## Créditos

**Desarrollado por [eRíos Sistemas](https://erios.com.ar)**: Fernando S. Brandolini.

- Instagram: [@fernando.brandolini](https://www.instagram.com/fernando.brandolini)
- Facebook: [fersbrando](https://www.facebook.com/fersbrando) · X: [@fersbrando](https://x.com/fersbrando)
- WhatsApp: [+54 345 443-2035](https://wa.me/543454432035) · Email: fersbrando@gmail.com

Desarrollado con [Anthropic Claude Code](https://claude.com/claude-code).
Código fuente: <https://github.com/fersbrando/andromeda>

- Motor: [Chromium](https://www.chromium.org/) a través de [CEF](https://github.com/chromiumembedded/cef) (BSD).
- Iconos: [Lucide](https://lucide.dev) (ISC). Se descargaron una vez desde jsDelivr y vienen
  dentro del navegador, así Andromeda no hace pedidos a ningún CDN mientras lo usás.

## Licencia

Andromeda es **código visible, no código abierto**. Podés ver el código, compilarlo, usarlo,
enviar contribuciones y crear complementos. No se permite redistribuirlo, cambiarle el nombre
o el logo, usarlo como base de otro proyecto ni copiar su código sin permiso escrito.
Ver [LICENSE](LICENSE) y [CONTRIBUTING.md](CONTRIBUTING.md).

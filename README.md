<p align="center">
  <img src="docs/img/andromeda.png" alt="Logo de Andromeda" width="140">
</p>

<h1 align="center">Andromeda</h1>

<p align="center">
  Navegador web enfocado en la privacidad y en las herramientas para desarrolladores.<br>
  Hecho en Argentina por <a href="https://erios.com.ar"><b>eRíos Sistemas</b></a> · Fernando S. Brandolini
</p>

<p align="center">
  <img alt="Versión" src="https://img.shields.io/badge/versión-M31%20alpha%200.2-8c7dff">
  <img alt="Plataforma" src="https://img.shields.io/badge/plataforma-Linux-5b6cff">
  <img alt="Motor" src="https://img.shields.io/badge/motor-Chromium%20(CEF%20158)-4fd6a0">
  <img alt="Lenguaje" src="https://img.shields.io/badge/C%2B%2B-17-ffcf8f">
  <img alt="Licencia" src="https://img.shields.io/badge/licencia-ASAL%201.0-ff6b7d">
  <img alt="Hecho con Claude Code" src="https://img.shields.io/badge/hecho%20con-Claude%20Code-d97757">
</p>

<p align="center">
  <img src="docs/img/capturas/navegacion.png" alt="Andromeda navegando Wikipedia con la barra de menú y la barra de peso del sitio" width="900">
</p>

Andromeda nació en C como un homenaje a Netscape. Ahora usa el motor de Chromium a través de
[CEF](https://github.com/chromiumembedded/cef) (Chromium Embedded Framework), y toda la
interfaz y las funciones son propias.

| Versión | Nombre | Estado |
|---|---|---|
| Alfa / beta | **M31** | En desarrollo |
| Estable | **NGC 224** | Planificada |

> M31 y NGC 224 son los dos nombres de catálogo de la galaxia de Andrómeda.

## Capturas

<table>
  <tr>
    <td width="50%"><img src="docs/img/capturas/nueva-pestana.png" alt="Nueva pestaña con la galaxia animada"><br><sub><b>Nueva pestaña</b>: galaxia animada, buscador y sitios más visitados con su icono.</sub></td>
    <td width="50%"><img src="docs/img/capturas/menu-contextual.png" alt="Menú contextual propio"><br><sub><b>Menú contextual propio</b>: PDF, imprimir, captura, código fuente, información e inspeccionar.</sub></td>
  </tr>
  <tr>
    <td><img src="docs/img/capturas/info-pagina.png" alt="Información de la página, seguridad"><br><sub><b>Información de la página</b>: conexión, certificado y huella SHA-256.</sub></td>
    <td><img src="docs/img/capturas/info-peso.png" alt="Peso del sitio por tipo de archivo"><br><sub><b>Peso del sitio</b>: bytes por tipo, sin multimedia y archivo por archivo.</sub></td>
  </tr>
  <tr>
    <td><img src="docs/img/capturas/devtools.png" alt="Herramientas de desarrollador con el tema de Andromeda"><br><sub><b>DevTools</b> en su propia ventana, con los colores de Andromeda.</sub></td>
    <td><img src="docs/img/capturas/codigo-fuente.png" alt="Código fuente de una página"><br><sub><b>Código fuente</b> en una pestaña (<code>Ctrl+U</code>), con tema oscuro.</sub></td>
  </tr>
  <tr>
    <td><img src="docs/img/capturas/directorios.png" alt="Listado de directorio con estilo"><br><sub><b>Listados de carpetas</b> de servidores y archivos locales, con filtro y orden.</sub></td>
    <td><img src="docs/img/capturas/historial.png" alt="Historial con favicons"><br><sub><b>Historial</b> con los iconos de cada sitio.</sub></td>
  </tr>
  <tr>
    <td><img src="docs/img/capturas/contrasenas.png" alt="Administrador de contraseñas"><br><sub><b>Contraseñas</b> cifradas, con "Ir e ingresar", historial, exportar e importar.</sub></td>
    <td><img src="docs/img/capturas/capturas.png" alt="Gestor de capturas de pantalla"><br><sub><b>Capturas</b>: recorte, área visible o página completa, filtradas por fecha y sitio.</sub></td>
  </tr>
  <tr>
    <td><img src="docs/img/capturas/interfaz.png" alt="Configuración de la interfaz"><br><sub><b>Interfaz configurable</b>: qué menús y botones se muestran.</sub></td>
    <td align="center"><img src="docs/img/capturas/splash.png" alt="Pantalla de inicio" width="230"><br><sub><b>Pantalla de inicio</b> con la galaxia animada.</sub></td>
  </tr>
</table>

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

<table>
  <tr>
    <td align="center" width="140">
      <a href="https://erios.com.ar"><img src="docs/img/erios.svg" alt="Logo de eRíos Sistemas" width="96"></a>
    </td>
    <td>
      <b>Desarrollado por <a href="https://erios.com.ar">eRíos Sistemas</a></b><br>
      Software a medida y análisis de datos.<br><br>
      <b>Fernando S. Brandolini</b>, creador y desarrollador de Andromeda.<br>
      Instagram <a href="https://www.instagram.com/fernando.brandolini">@fernando.brandolini</a> ·
      Facebook <a href="https://www.facebook.com/fersbrando">fersbrando</a> ·
      X <a href="https://x.com/fersbrando">@fersbrando</a><br>
      WhatsApp <a href="https://wa.me/543454432035">+54 345 443-2035</a> ·
      Email <a href="mailto:fersbrando@gmail.com">fersbrando@gmail.com</a>
    </td>
  </tr>
  <tr>
    <td align="center"><img src="docs/img/andromeda.png" alt="Logo de Andromeda" width="72"></td>
    <td>
      Desarrollado con <a href="https://claude.com/claude-code"><b>Anthropic Claude Code</b></a>.<br>
      Código fuente: <a href="https://github.com/fersbrando/andromeda">github.com/fersbrando/andromeda</a>
    </td>
  </tr>
</table>

**Tecnología de terceros**

- Motor: [Chromium](https://www.chromium.org/) a través de [CEF](https://github.com/chromiumembedded/cef) (BSD).
- Iconos: [Lucide](https://lucide.dev) (ISC). Se descargaron una vez desde jsDelivr y vienen
  dentro del navegador, así Andromeda no hace pedidos a ningún CDN mientras lo usás.
- Criptografía: [OpenSSL](https://www.openssl.org/) (Apache 2.0) para cifrar las contraseñas.

El logo de Andromeda y el de eRíos Sistemas son marcas de sus dueños y no se pueden usar sin permiso.

## Licencia

Andromeda es **código visible, no código abierto**. Podés ver el código, compilarlo, usarlo,
enviar contribuciones y crear complementos. No se permite redistribuirlo, cambiarle el nombre
o el logo, usarlo como base de otro proyecto ni copiar su código sin permiso escrito.
Ver [LICENSE](LICENSE) y [CONTRIBUTING.md](CONTRIBUTING.md).

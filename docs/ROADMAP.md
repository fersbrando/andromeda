# Hoja de ruta de Andromeda

## M31 alpha (Linux)

- [x] Proyecto CEF + CMake y esquema interno `andromeda://`
- [x] Pantalla de inicio 450×700 con galaxia animada y barra de carga
- [x] Ventana principal con pestañas y barra de direcciones
- [x] Configuración inicial de privacidad (registros y protecciones)
- [x] Páginas de error propias (red y HTTP 1xx–5xx)
- [x] Zoom, buscar en la página, capturas, DevTools y pantalla completa
- [x] Logo e icono (`src/resources/ui/img/logo.svg`, `andromeda.png`)
- [x] Historial (respeta `save_history`) y página `andromeda://history`
- [x] Favoritos (`Ctrl+D`, `andromeda://bookmarks`)
- [ ] Barra de favoritos y panel lateral
- [ ] Descargas, con panel y `andromeda://downloads`
- [x] Menú principal desplegable y menú contextual propio (colores de Andromeda)
- [x] Barra de menú con `Alt` (Archivo, Editar, Ver, Historial, Favoritos, Herramientas, Ayuda)
- [x] Configuración de la interfaz: qué menús y botones se muestran
- [x] Varias ventanas (`Ctrl+N`) y arrastrar pestañas entre ventanas o afuera para separarlas
- [x] Ver código fuente en una pestaña (`Ctrl+U`) e imprimir (`Ctrl+P`)
- [x] Favicons en pestañas, historial, favoritos, contraseñas y nueva pestaña
- [x] Estilos propios: listados de directorios, código fuente y DevTools (en su ventana)
- [ ] Restaurar la sesión al abrir
- [x] Buscadores editables (agregar, quitar, predeterminado)
- [x] Nueva pestaña configurable (galaxia o simple, logo, atajos, más visitadas)
- [x] Contraseñas cifradas: guardar con confirmación y `andromeda://passwords`
- [x] Autocompletar contraseñas: lista de cuentas del sitio en el formulario de login
- [x] Contraseñas: "Ir e ingresar", edición, historial de cambios con fecha y hora
- [x] Contraseñas: exportar CSV/JSON, importar (Chrome, Firefox, Bitwarden) e informe PDF A4
- [x] Capturas: recortar, área visible o página completa, y `andromeda://screenshots` con filtros
- [x] Temas de sitios: Google con colores de Andromeda

## M31 beta

- [x] **Información de la página** al estilo Firefox: general, medios, permisos, seguridad
  y certificado, y cookies del sitio
- [x] **Peso del sitio**: bytes por tipo (HTML, JS, CSS, imágenes, video, fuentes), y carga
  con y sin multimedia para comparar
- [ ] **Tracert**: ruta de red hasta el servidor del sitio, con latencia por salto y
  geolocalización opcional
- [x] Control de almacenamiento por sitio: cookies, uso y borrado (en información de la página)
- [ ] Registro de navegación y de red consultable
- [ ] Contraseña maestra y almacén del sistema (libsecret / KWallet)
- [ ] Grupos de pestañas (colores y nombres)
- [ ] Barras laterales: marcadores, historial y paneles web
- [ ] Sistema de complementos (ver `plugins/README.md`)
  - [ ] Servidor de desarrollo local: PHP + MySQL/MariaDB + Node/Vue
  - [ ] Tailscale: publicar el servidor local en la tailnet
- [ ] Windows
- [ ] Paquetes `.deb` y AppImage, con sandbox activado

## NGC 224 (estable)

- [ ] Cuenta de usuario y sincronización cifrada de extremo a extremo (servidor propio)
- [ ] Enviar pestaña a otro dispositivo conectado
- [ ] Android (Kotlin + WebView, con el núcleo compartido)
- [ ] Actualizaciones automáticas

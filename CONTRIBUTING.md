# Cómo contribuir a Andromeda

Las mejoras, correcciones, traducciones y complementos son bienvenidos.

## Antes de empezar

Andromeda usa una **licencia de código visible** ([LICENSE](LICENSE)), no una licencia de
código abierto:

- Podés hacer un fork **en GitHub** solo para enviar pull requests a este repositorio.
- No se puede publicar ni mantener una versión aparte, cambiarle el nombre o el logo, ni
  copiar su código a otros proyectos sin permiso escrito.
- Al enviar un pull request aceptás la cláusula 4 de la licencia: tu aporte queda dentro de
  Andromeda, el titular puede usarlo y vos seguís figurando como autor.

## Pasos

1. Abrí un issue para contar qué querés cambiar, sobre todo si es un cambio grande.
2. Hacé un fork en GitHub y creá una rama: `git checkout -b mi-mejora`.
3. Compilá y probá el navegador (ver [README.md](README.md)).
4. Enviá el pull request con una descripción clara del cambio.

## Estilo

- C++: el estilo de CEF/Chromium (2 espacios, `CamelCase` para tipos y métodos). Los
  comentarios van en español.
- Interfaz: HTML/CSS/JS sin frameworks, con los iconos de `src/resources/ui/img/icons`
  (Lucide). **Sin emojis ni caracteres Unicode en los botones.**
- Ningún recurso se carga desde CDN ni servicios externos mientras se usa el navegador.

## Complementos

Los complementos son tuyos y pueden tener la licencia que elijas (cláusula 5 de la
licencia). No pueden incluir código del navegador. Ver [plugins/README.md](plugins/README.md).

## Pedir permisos

Para cualquier uso que la licencia no permite, abrí un issue explicando qué necesitás.

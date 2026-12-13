// Andromeda — página de error propia.
// El navegador inyecta este script en el documento que falló (error de red o
// respuesta HTTP 1xx–5xx) como: (function (E) {...})({type, code, name, url}).
// Así no se crea otra entrada en el historial y "Atrás" funciona normalmente.
// No usa scripts ni estilos en línea, para no chocar con la CSP del sitio.
(function (E) {
'use strict';
  const HTTP = {
    100: ['Continuar', 'El servidor aceptó el inicio de la solicitud pero no envió una respuesta final.'],
    101: ['Cambio de protocolo', 'El servidor pidió cambiar de protocolo y no completó la respuesta.'],
    300: ['Múltiples opciones', 'El recurso tiene varias representaciones y el servidor no eligió ninguna.'],
    304: ['No modificado', 'El servidor indicó que el contenido no cambió, pero no hay copia local.'],
    400: ['Solicitud incorrecta', 'El servidor no entendió la solicitud. Puede haber un error en la dirección.'],
    401: ['Se requiere autenticación', 'Este sitio pide credenciales para acceder.'],
    402: ['Pago requerido', 'El sitio exige un pago para mostrar este contenido.'],
    403: ['Acceso prohibido', 'El servidor entendió la solicitud pero se niega a mostrar este contenido.'],
    404: ['Página no encontrada', 'La dirección no existe en este servidor. Puede haberse movido o eliminado.'],
    405: ['Método no permitido', 'El servidor no acepta este tipo de solicitud en esta dirección.'],
    408: ['Tiempo de espera agotado', 'El servidor se cansó de esperar la solicitud.'],
    410: ['Ya no existe', 'El contenido se eliminó de forma permanente.'],
    413: ['Contenido demasiado grande', 'Lo que se envió supera el tamaño que acepta el servidor.'],
    414: ['Dirección demasiado larga', 'La URL es más larga de lo que el servidor puede procesar.'],
    418: ['Soy una tetera', 'El servidor se niega a preparar café porque es una tetera (RFC 2324).'],
    429: ['Demasiadas solicitudes', 'Hiciste muchas solicitudes en poco tiempo. Esperá un momento.'],
    451: ['No disponible por razones legales', 'El contenido fue bloqueado por motivos legales.'],
    500: ['Error interno del servidor', 'El servidor tuvo un problema inesperado. No es culpa tuya.'],
    501: ['No implementado', 'El servidor no tiene la función necesaria para esta solicitud.'],
    502: ['Puerta de enlace incorrecta', 'Un servidor intermedio recibió una respuesta inválida.'],
    503: ['Servicio no disponible', 'El servidor está saturado o en mantenimiento. Probá más tarde.'],
    504: ['Tiempo de espera de la puerta de enlace', 'Un servidor intermedio no recibió respuesta a tiempo.'],
    505: ['Versión HTTP no soportada', 'El servidor no admite la versión del protocolo usada.'],
    511: ['Autenticación de red requerida', 'La red (por ejemplo, un wifi público) pide iniciar sesión.']
  };
  const FAMILY = {
    1: ['Respuesta informativa', 'El servidor envió una respuesta provisional sin contenido final.'],
    2: ['Respuesta sin contenido', 'El servidor respondió correctamente pero no hay nada que mostrar.'],
    3: ['Redirección incompleta', 'El servidor intentó redirigir a otra dirección y no se pudo seguir.'],
    4: ['Error en la solicitud', 'El servidor rechazó la solicitud.'],
    5: ['Error del servidor', 'El servidor no pudo completar la solicitud.']
  };
  const KIND = { 1: '1xx · Información', 2: '2xx · Éxito', 3: '3xx · Redirección',
    4: '4xx · Error del cliente', 5: '5xx · Error del servidor' };
  const NET = {
    ERR_NAME_NOT_RESOLVED: ['No se encontró el sitio', 'No se pudo resolver el nombre de dominio. Revisá la dirección o tu DNS.'],
    ERR_INTERNET_DISCONNECTED: ['Sin conexión', 'Parece que no estás conectado a Internet.'],
    ERR_CONNECTION_REFUSED: ['Conexión rechazada', 'El servidor rechazó la conexión. Puede estar apagado.'],
    ERR_CONNECTION_RESET: ['Conexión interrumpida', 'La conexión se cortó mientras se cargaba la página.'],
    ERR_CONNECTION_TIMED_OUT: ['El servidor tardó demasiado', 'No hubo respuesta en un tiempo razonable.'],
    ERR_TIMED_OUT: ['Tiempo de espera agotado', 'La operación tardó demasiado.'],
    ERR_ADDRESS_UNREACHABLE: ['Dirección inalcanzable', 'No hay una ruta de red hasta el servidor.'],
    ERR_TOO_MANY_REDIRECTS: ['Demasiadas redirecciones', 'El sitio redirige en un bucle sin fin. Probá borrar sus cookies.'],
    ERR_CERT_AUTHORITY_INVALID: ['Certificado no confiable', 'El certificado del sitio no está firmado por una autoridad reconocida.'],
    ERR_CERT_DATE_INVALID: ['Certificado vencido', 'El certificado del sitio expiró o todavía no es válido.'],
    ERR_CERT_COMMON_NAME_INVALID: ['Certificado de otro sitio', 'El certificado no corresponde a esta dirección.'],
    ERR_SSL_PROTOCOL_ERROR: ['Error de conexión segura', 'No se pudo establecer una conexión cifrada.'],
    ERR_BLOCKED_BY_CLIENT: ['Bloqueado por Andromeda', 'Esta solicitud fue bloqueada por tu configuración de privacidad.'],
    ERR_UNSAFE_PORT: ['Puerto bloqueado', 'Este puerto se bloquea por seguridad.'],
    ERR_FILE_NOT_FOUND: ['Archivo no encontrado', 'El archivo local no existe.']
  };

  let title, desc, kind, codeText, raw;
  if (E.type === 'http') {
    const fam = Math.floor(E.code / 100);
    [title, desc] = HTTP[E.code] || FAMILY[fam] || ['Respuesta inesperada', ''];
    kind = KIND[fam] || 'HTTP';
    codeText = String(E.code);
    raw = 'HTTP ' + E.code + (E.name ? ' ' + E.name : '');
  } else {
    [title, desc] = NET[E.name] || ['No se pudo cargar la página', 'Ocurrió un error de red.'];
    kind = 'Error de red';
    codeText = null;  // se muestra el icono wifi-off
    raw = 'net::' + E.name + ' (' + E.code + ')';
  }

  const CSS = `
    :root { color-scheme: dark; }
    html, body { margin: 0; min-height: 100vh; }
    body { display: flex; align-items: center; justify-content: center; color: #e6e9f8;
      font: 13px/1.45 "Inter", "Cantarell", "DejaVu Sans", system-ui, sans-serif;
      background: radial-gradient(ellipse at 70% 20%, #1a1640 0%, #0d0f1a 55%); }
    .box { max-width: 620px; padding: 32px; }
    .code { font-size: 96px; font-weight: 200; letter-spacing: .04em; line-height: 1;
      background: linear-gradient(90deg, #8c7dff, #ffcf8f); -webkit-background-clip: text;
      color: transparent; }
    .kind { text-transform: uppercase; letter-spacing: .25em; font-size: 11px; color: #8b92b8;
      margin: 14px 0 6px; }
    h1 { font-weight: 400; font-size: 24px; margin: 0 0 10px; }
    p { color: #c3c8e6; }
    .url { font-family: monospace; font-size: 12px; color: #8b92b8; word-break: break-all;
      background: #141728; border: 1px solid #262b45; border-radius: 8px; padding: 8px 10px; }
    .actions { display: flex; gap: 10px; margin-top: 24px; flex-wrap: wrap; }
    button { font: inherit; color: inherit; background: #1c2036; border: 1px solid #262b45;
      border-radius: 8px; padding: 7px 14px; cursor: pointer; }
    button:hover { border-color: #8c7dff; }
    button.primary { background: #5b6cff; border-color: #5b6cff; color: #fff; }
    details { margin-top: 26px; color: #8b92b8; }
    code { color: #e6e9f8; }`;

  document.open();
  document.close();
  const h = (tag, cls, text) => {
    const el = document.createElement(tag);
    if (cls) el.className = cls;
    if (text != null) el.textContent = text;
    return el;
  };
  document.title = title;
  try {
    const sheet = new CSSStyleSheet();
    sheet.replaceSync(CSS);
    document.adoptedStyleSheets = [sheet];
  } catch (e) { /* sin estilos */ }

  const box = h('div', 'box');
  // Icono Lucide "wifi-off" (ISC) incrustado: aquí no se pueden cargar archivos andromeda://.
  const WIFI_OFF = ['M12 20h.01', 'M8.5 16.429a5 5 0 0 1 7 0', 'M5 12.859a10 10 0 0 1 5.17-2.69',
    'M19 12.859a10 10 0 0 0-2.007-1.523', 'M2 8.82a15 15 0 0 1 4.177-2.643',
    'M22 8.82a15 15 0 0 0-11.288-3.764', 'm2 2 20 20'];
  let codeEl;
  if (codeText) {
    codeEl = h('div', 'code', codeText);
  } else {
    const NS = 'http://www.w3.org/2000/svg';
    codeEl = document.createElementNS(NS, 'svg');
    for (const [k, v] of Object.entries({ viewBox: '0 0 24 24', width: '72', height: '72',
      fill: 'none', stroke: '#8c7dff', 'stroke-width': '1.5', 'stroke-linecap': 'round',
      'stroke-linejoin': 'round' })) codeEl.setAttribute(k, v);
    for (const d of WIFI_OFF) {
      const path = document.createElementNS(NS, 'path');
      path.setAttribute('d', d);
      codeEl.append(path);
    }
  }
  box.append(codeEl, h('div', 'kind', kind), h('h1', null, title),
             h('p', null, desc), h('div', 'url', E.url));
  const actions = h('div', 'actions');
  const retry = h('button', 'primary', 'Reintentar');
  retry.onclick = () => { location.href = E.url; };
  const back = h('button', null, 'Volver');
  back.onclick = () => history.back();
  actions.append(retry, back);
  if (E.type === 'http') {
    const orig = h('button', null, 'Ver respuesta original del servidor');
    // El navegador escucha este mensaje de consola (ver Client::OnConsoleMessage).
    orig.onclick = () => console.log('andromeda:show-original');
    actions.append(orig);
  }
  const details = h('details');
  const p = h('p', null, 'Código: ');
  p.append(h('code', null, raw));
  details.append(h('summary', null, 'Detalles técnicos'), p);
  box.append(actions, details);
  document.body.append(box);
})

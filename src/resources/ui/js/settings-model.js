// Definición compartida de las opciones de privacidad (setup y settings).
// Las claves coinciden con las de ~/.config/andromeda/settings.json (src/app/settings.cc).
(function () {
  'use strict';
  const RECORDS = [
    ['save_history', 'Historial de navegación', 'Las páginas que visitás, con fecha y hora.'],
    ['save_cookies', 'Cookies y sesiones', 'Te mantiene conectado a los sitios entre sesiones.'],
    ['save_cache', 'Caché en disco', 'Copias de imágenes y scripts para cargar más rápido.'],
    ['save_passwords', 'Contraseñas', 'Guardadas cifradas en este equipo.'],
    ['save_forms', 'Autocompletar formularios', 'Nombres, direcciones y otros datos que escribís.'],
    ['save_downloads', 'Historial de descargas', 'La lista de archivos descargados (no los archivos).'],
    ['save_site_permissions', 'Permisos de sitios', 'Cámara, micrófono, ubicación y notificaciones concedidos.'],
    ['save_network_log', 'Registro de red', 'Solicitudes y tamaños por página, para las herramientas de análisis.'],
    ['clear_on_exit', 'Borrar todo al cerrar', 'Al salir se eliminan historial, cookies y caché.']
  ];
  const PROTECTION = [
    ['block_third_party_cookies', 'Bloquear cookies de terceros', 'Evita el rastreo entre sitios.'],
    ['send_gpc', 'Enviar Global Privacy Control y Do Not Track', 'Pide a los sitios que no vendan ni compartan tus datos.'],
    ['https_only', 'Modo solo HTTPS', 'Intenta siempre la versión cifrada de cada sitio.'],
    ['webrtc_hide_ip', 'Ocultar IP local en WebRTC', 'Evita que las videollamadas web filtren tu IP real.'],
    ['browser_error_pages', 'Páginas de error de Andromeda', 'Reemplaza las páginas 4xx/5xx de los servidores por las del navegador.']
  ];
  const PRESETS = {
    estandar: { save_history: true, save_cookies: true, save_cache: true, save_passwords: true,
      save_forms: true, save_downloads: true, save_site_permissions: true, save_network_log: true,
      clear_on_exit: false, block_third_party_cookies: true, send_gpc: false, https_only: false,
      webrtc_hide_ip: false },
    estricta: { save_history: true, save_cookies: true, save_cache: true, save_passwords: true,
      save_forms: false, save_downloads: true, save_site_permissions: true, save_network_log: false,
      clear_on_exit: false, block_third_party_cookies: true, send_gpc: true, https_only: true,
      webrtc_hide_ip: true },
    hiper: { save_history: false, save_cookies: false, save_cache: false, save_passwords: false,
      save_forms: false, save_downloads: false, save_site_permissions: false, save_network_log: false,
      clear_on_exit: true, block_third_party_cookies: true, send_gpc: true, https_only: true,
      webrtc_hide_ip: true }
  };
  function renderToggles(container, list, values) {
    container.innerHTML = '';
    for (const [key, title, help] of list) {
      const row = document.createElement('div');
      row.className = 'row';
      row.innerHTML = '<div class="t"><span></span><small></small></div>' +
        '<label class="switch"><input type="checkbox"><span></span></label>';
      row.querySelector('.t span').textContent = title;
      row.querySelector('.t small').textContent = help;
      const cb = row.querySelector('input');
      cb.dataset.key = key;
      cb.checked = !!values[key];
      container.appendChild(row);
    }
  }
  window.SettingsModel = { RECORDS, PROTECTION, PRESETS, renderToggles };
})();

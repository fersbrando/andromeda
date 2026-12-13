// Andromeda — selector de captura de pantalla.
//
// El navegador inyecta: (function (OPT) {...})({nonce}). Muestra sobre la página una barra
// para elegir Recortar (arrastrando un área), Área visible o Página completa. La elección se
// envía al navegador con un mensaje de consola que incluye el nonce: así una página no puede
// disparar capturas por su cuenta. El selector vive en un Shadow DOM cerrado y se quita antes
// de capturar.
(function (OPT) {
  'use strict';
  if (window.__andromedaShot) window.__andromedaShot();  // ya abierto: se reemplaza

  // Iconos Lucide (ISC) incrustados.
  const svg = (body) => `<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round">${body}</svg>`;
  const ICON = {
    crop: svg('<path d="M6 2v14a2 2 0 0 0 2 2h14"/><path d="M18 22V8a2 2 0 0 0-2-2H2"/>'),
    visible: svg('<rect width="20" height="14" x="2" y="3" rx="2"/><line x1="8" x2="16" y1="21" y2="21"/><line x1="12" x2="12" y1="17" y2="21"/>'),
    full: svg('<path d="M15 12h-5"/><path d="M15 8h-5"/><path d="M19 17V5a2 2 0 0 0-2-2H4"/><path d="M8 21h12a2 2 0 0 0 2-2v-1a1 1 0 0 0-1-1H11a1 1 0 0 0-1 1v1a2 2 0 1 1-4 0V5a2 2 0 1 0-4 0v2a1 1 0 0 0 1 1h3"/>'),
    gallery: svg('<path d="m22 11-1.296-1.296a2.4 2.4 0 0 0-3.408 0L11 16"/><path d="M4 8a2 2 0 0 0-2 2v10a2 2 0 0 0 2 2h10a2 2 0 0 0 2-2"/><circle cx="13" cy="7" r="1" fill="currentColor"/><rect x="8" y="2" width="14" height="14" rx="2"/>'),
    close: svg('<path d="M18 6 6 18"/><path d="m6 6 12 12"/>')
  };

  // console nativo de un iframe vacío: algunos sitios reemplazan el de la página.
  const frame = document.createElement('iframe');
  frame.style.cssText = 'display:none';
  document.documentElement.appendChild(frame);
  const nativeLog = (frame.contentWindow && frame.contentWindow.console)
    ? frame.contentWindow.console.log.bind(frame.contentWindow.console) : console.log.bind(console);
  const report = (obj) => {
    nativeLog('andromeda:shot:' + JSON.stringify(Object.assign({ nonce: OPT.nonce }, obj)));
    setTimeout(() => frame.remove(), 500);
  };

  const host = document.createElement('andromeda-screenshot');
  host.style.cssText = 'all:initial;position:fixed;inset:0;z-index:2147483647;';
  const root = host.attachShadow({ mode: 'closed' });
  root.innerHTML = `<style>
    * { box-sizing: border-box; }
    .layer { position: fixed; inset: 0; cursor: crosshair; background: rgba(2, 3, 10, .45); }
    .layer.sel { background: transparent; }
    .rect { position: fixed; display: none; border: 2px solid #8c7dff; border-radius: 2px;
      box-shadow: 0 0 0 9999px rgba(2, 3, 10, .55), 0 0 18px rgba(140, 125, 255, .6); pointer-events: none; }
    .size { position: absolute; right: 0; bottom: -26px; padding: 2px 8px; border-radius: 6px; background: #141728;
      color: #e6e9f8; font: 11px/18px Inter, Cantarell, "DejaVu Sans", sans-serif; white-space: nowrap; }
    .bar { position: fixed; top: 16px; left: 50%; transform: translateX(-50%); display: flex; align-items: center;
      gap: 4px; padding: 6px; background: rgba(20, 23, 40, .96); border: 1px solid #262b45; border-radius: 12px;
      box-shadow: 0 14px 44px rgba(0, 0, 0, .5); font: 13px/1 Inter, Cantarell, "DejaVu Sans", sans-serif; color: #e6e9f8; }
    .brand { padding: 0 10px 0 8px; color: #8b92b8; font-size: 11px; letter-spacing: .18em; }
    button { all: unset; display: flex; align-items: center; gap: 7px; padding: 8px 12px; border-radius: 8px;
      cursor: pointer; color: #e6e9f8; }
    button:hover { background: #1c2036; }
    button.on { background: #5b6cff; color: #fff; }
    button.ico { padding: 8px; color: #8b92b8; }
    button.ico:hover { color: #e6e9f8; }
    svg { width: 16px; height: 16px; flex: none; }
    .sep { width: 1px; height: 22px; background: #262b45; margin: 0 4px; }
    .hint { position: fixed; top: 74px; left: 50%; transform: translateX(-50%); padding: 6px 12px; border-radius: 8px;
      background: rgba(20, 23, 40, .9); color: #8b92b8; font: 12px Inter, Cantarell, "DejaVu Sans", sans-serif;
      pointer-events: none; }
  </style>
  <div class="layer"></div>
  <div class="rect"><span class="size"></span></div>
  <div class="hint">Arrastrá para elegir el área a recortar · Esc para cancelar</div>
  <div class="bar">
    <span class="brand">CAPTURA</span>
    <button class="on" data-m="crop" title="Arrastrá sobre la página para elegir un área">${ICON.crop}Recortar</button>
    <button data-m="visible" title="Lo que se ve en la ventana">${ICON.visible}Área visible</button>
    <button data-m="full" title="Toda la página, de arriba abajo">${ICON.full}Página completa</button>
    <span class="sep"></span>
    <button class="ico" data-m="gallery" title="Ver capturas guardadas">${ICON.gallery}</button>
    <button class="ico" data-m="cancel" title="Cancelar (Esc)">${ICON.close}</button>
  </div>`;
  document.documentElement.appendChild(host);
  // La lista de cuentas guardadas no debe salir en la captura.
  document.querySelectorAll('andromeda-passwords').forEach((e) => { e.style.display = 'none'; });

  const layer = root.querySelector('.layer');
  const rect = root.querySelector('.rect');
  const size = root.querySelector('.size');

  function close() {
    host.remove();
    window.removeEventListener('keydown', onKey, true);
    delete window.__andromedaShot;
  }
  window.__andromedaShot = close;

  function send(mode, clip) {
    close();
    // Dos cuadros para que el selector ya no esté pintado al capturar.
    requestAnimationFrame(() => requestAnimationFrame(() => {
      report(Object.assign({ mode }, clip || {}));
    }));
  }

  function fullClip() {
    const d = document.documentElement, b = document.body || d;
    const w = Math.max(d.scrollWidth, b.scrollWidth, d.clientWidth);
    const h = Math.min(Math.max(d.scrollHeight, b.scrollHeight, d.clientHeight), 16000);
    return { x: 0, y: 0, w, h };
  }

  root.querySelector('.bar').addEventListener('click', (e) => {
    const b = e.target.closest('button');
    if (!b) return;
    const m = b.dataset.m;
    if (m === 'cancel') { close(); report({ mode: 'cancel' }); }
    else if (m === 'gallery') send('gallery');
    else if (m === 'visible') send('visible');
    else if (m === 'full') send('full', fullClip());
  });

  // Recorte: arrastrar sobre la capa.
  let start = null;
  layer.addEventListener('mousedown', (e) => {
    if (e.button !== 0) return;
    start = { x: e.clientX, y: e.clientY };
    layer.classList.add('sel');
    root.querySelector('.hint').style.display = 'none';
    draw(e);
    e.preventDefault();
  });
  function box(e) {
    const x = Math.min(start.x, e.clientX), y = Math.min(start.y, e.clientY);
    return { x, y, w: Math.abs(e.clientX - start.x), h: Math.abs(e.clientY - start.y) };
  }
  function draw(e) {
    const r = box(e);
    Object.assign(rect.style, { display: 'block', left: r.x + 'px', top: r.y + 'px', width: r.w + 'px', height: r.h + 'px' });
    size.textContent = `${Math.round(r.w)} × ${Math.round(r.h)}`;
  }
  layer.addEventListener('mousemove', (e) => { if (start) draw(e); });
  layer.addEventListener('mouseup', (e) => {
    if (!start) return;
    const r = box(e);
    start = null;
    if (r.w < 8 || r.h < 8) {  // clic sin arrastrar: volver a empezar
      rect.style.display = 'none'; layer.classList.remove('sel');
      root.querySelector('.hint').style.display = '';
      return;
    }
    // Coordenadas del documento (incluye el desplazamiento).
    send('crop', { x: r.x + window.scrollX, y: r.y + window.scrollY, w: r.w, h: r.h });
  });

  function onKey(e) {
    if (e.key === 'Escape') { e.preventDefault(); e.stopPropagation(); close(); report({ mode: 'cancel' }); }
    else if (e.key === 'Enter') { e.preventDefault(); send('visible'); }
  }
  window.addEventListener('keydown', onKey, true);
})

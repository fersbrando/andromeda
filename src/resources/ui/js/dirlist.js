// Andromeda — estilo para los listados de directorios de servidores (Apache, nginx,
// lighttpd, Python http.server) y de carpetas locales (file://).
// Se inyecta al terminar de cargar; si la página no es un listado, no hace nada.
(function () {
  'use strict';
  if (window.__andromedaDirlist) return;
  const title = document.title || '';
  const h1 = document.querySelector('h1');
  const h1t = h1 ? h1.textContent.trim() : '';
  const isChromeFile = location.protocol === 'file:' && document.getElementById('tbody') &&
    document.getElementById('parentDirLinkBox');
  const looksLike = /^(Index of|Directory listing for|Listing of)\s/i.test(title) ||
    /^(Index of|Directory listing for)\s/i.test(h1t);
  if (!isChromeFile && !looksLike) return;
  window.__andromedaDirlist = true;

  // Iconos Lucide (ISC), incrustados porque la página no puede leer recursos internos.
  const ICONS = {
  "folder": "<path d=\"M20 20a2 2 0 0 0 2-2V8a2 2 0 0 0-2-2h-7.9a2 2 0 0 1-1.69-.9L9.6 3.9A2 2 0 0 0 7.93 3H4a2 2 0 0 0-2 2v13a2 2 0 0 0 2 2Z\" />",
  "folder-open": "<path d=\"m6 14 1.5-2.9A2 2 0 0 1 9.24 10H20a2 2 0 0 1 1.94 2.5l-1.54 6a2 2 0 0 1-1.95 1.5H4a2 2 0 0 1-2-2V5a2 2 0 0 1 2-2h3.9a2 2 0 0 1 1.69.9l.81 1.2a2 2 0 0 0 1.67.9H18a2 2 0 0 1 2 2v2\" />",
  "folder-up": "<path d=\"M20 20a2 2 0 0 0 2-2V8a2 2 0 0 0-2-2h-7.9a2 2 0 0 1-1.69-.9L9.6 3.9A2 2 0 0 0 7.93 3H4a2 2 0 0 0-2 2v13a2 2 0 0 0 2 2Z\" /> <path d=\"M12 10v6\" /> <path d=\"m9 13 3-3 3 3\" />",
  "file": "<path d=\"M6 22a2 2 0 0 1-2-2V4a2 2 0 0 1 2-2h8a2.4 2.4 0 0 1 1.704.706l3.588 3.588A2.4 2.4 0 0 1 20 8v12a2 2 0 0 1-2 2z\" /> <path d=\"M14 2v5a1 1 0 0 0 1 1h5\" />",
  "file-text": "<path d=\"M6 22a2 2 0 0 1-2-2V4a2 2 0 0 1 2-2h8a2.4 2.4 0 0 1 1.704.706l3.588 3.588A2.4 2.4 0 0 1 20 8v12a2 2 0 0 1-2 2z\" /> <path d=\"M14 2v5a1 1 0 0 0 1 1h5\" /> <path d=\"M10 9H8\" /> <path d=\"M16 13H8\" /> <path d=\"M16 17H8\" />",
  "file-code": "<path d=\"M6 22a2 2 0 0 1-2-2V4a2 2 0 0 1 2-2h8a2.4 2.4 0 0 1 1.704.706l3.588 3.588A2.4 2.4 0 0 1 20 8v12a2 2 0 0 1-2 2z\" /> <path d=\"M14 2v5a1 1 0 0 0 1 1h5\" /> <path d=\"M10 12.5 8 15l2 2.5\" /> <path d=\"m14 12.5 2 2.5-2 2.5\" />",
  "file-archive": "<path d=\"M13.659 22H18a2 2 0 0 0 2-2V8a2.4 2.4 0 0 0-.706-1.706l-3.588-3.588A2.4 2.4 0 0 0 14 2H6a2 2 0 0 0-2 2v11.5\" /> <path d=\"M14 2v5a1 1 0 0 0 1 1h5\" /> <path d=\"M8 12v-1\" /> <path d=\"M8 18v-2\" /> <path d=\"M8 7V6\" /> <circle cx=\"8\" cy=\"20\" r=\"2\" />",
  "image": "<rect width=\"18\" height=\"18\" x=\"3\" y=\"3\" rx=\"2\" ry=\"2\" /> <circle cx=\"9\" cy=\"9\" r=\"2\" /> <path d=\"m21 15-3.086-3.086a2 2 0 0 0-2.828 0L6 21\" />",
  "film": "<rect width=\"18\" height=\"18\" x=\"3\" y=\"3\" rx=\"2\" /> <path d=\"M7 3v18\" /> <path d=\"M3 7.5h4\" /> <path d=\"M3 12h18\" /> <path d=\"M3 16.5h4\" /> <path d=\"M17 3v18\" /> <path d=\"M17 7.5h4\" /> <path d=\"M17 16.5h4\" />",
  "music": "<path d=\"M21 16V3a1 1 0 0 0-1.28-.96l-10 2.917a1 1 0 0 0-.72.96V19\" /> <circle cx=\"18\" cy=\"16\" r=\"3\" /> <circle cx=\"6\" cy=\"19\" r=\"3\" />"
};
  const svg = (n) => '<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round">' + ICONS[n] + '</svg>';

  const DATE_RE = /(\d{4}-\d{2}-\d{2}[ T]\d{2}:\d{2}(:\d{2})?|\d{1,2}-[A-Za-z]{3}-\d{4} \d{2}:\d{2}|\d{1,2}\/\d{1,2}\/\d{2,4},? \d{1,2}:\d{2}(:\d{2})?( ?[AP]M)?)/;
  const SIZE_RE = /^(\d+(\.\d+)?\s*([KMGT]i?B?|B|bytes)?|-)$/i;

  function parseSize(s) {
    if (!s || s === '-') return -1;
    const m = s.trim().match(/^([\d.]+)\s*([KMGT])?/i);
    if (!m) return -1;
    const mult = { K: 1024, M: 1048576, G: 1073741824, T: 1099511627776 }[(m[2] || '').toUpperCase()] || 1;
    return parseFloat(m[1]) * mult;
  }
  function fmtSize(n) {
    if (n < 0) return '';
    if (n < 1024) return Math.round(n) + ' B';
    if (n < 1048576) return (n / 1024).toFixed(n < 10240 ? 1 : 0) + ' KB';
    if (n < 1073741824) return (n / 1048576).toFixed(1) + ' MB';
    return (n / 1073741824).toFixed(2) + ' GB';
  }
  function parseDate(s) {
    if (!s) return 0;
    const t = Date.parse(s.replace(/^(\d{1,2})-([A-Za-z]{3})-(\d{4})/, '$1 $2 $3'));
    return isNaN(t) ? 0 : t;
  }

  // --- Lectura de las entradas ----------------------------------------------------
  const entries = [];
  let parent = null;
  if (isChromeFile) {
    const up = document.querySelector('#parentDirLinkBox a');
    if (up && getComputedStyle(document.getElementById('parentDirLinkBox')).display !== 'none') parent = up.href;
    document.querySelectorAll('#tbody tr').forEach((tr) => {
      const a = tr.querySelector('a');
      if (!a) return;
      const cells = tr.querySelectorAll('td');
      entries.push({ name: a.textContent.replace(/\/$/, ''), href: a.href, dir: a.classList.contains('dir'),
        size: cells[1] ? Number(cells[1].dataset.value || -1) : -1,
        date: cells[2] ? Number(cells[2].dataset.value || 0) * 1000 : 0 });
    });
  } else {
    const here = location.href.split(/[?#]/)[0];
    document.querySelectorAll('body a[href]').forEach((a) => {
      const raw = a.getAttribute('href');
      if (!raw || raw.startsWith('?') || raw.startsWith('#') || /^(mailto|javascript):/i.test(raw)) return;
      let url;
      try { url = new URL(raw, here); } catch (e) { return; }
      if (url.origin !== location.origin) return;
      const text = a.textContent.trim();
      // Enlace al directorio padre.
      if (/parent directory/i.test(text) || raw === '../' || raw === '..' ||
          (here.startsWith(url.href) && url.href.length < here.length && url.pathname.endsWith('/'))) {
        parent = url.href; return;
      }
      if (url.href === here) return;
      let size = -1, date = 0;
      const tr = a.closest('tr');
      if (tr) {
        for (const td of tr.querySelectorAll('td')) {
          const v = td.textContent.trim();
          if (td.contains(a)) continue;
          if (!date && DATE_RE.test(v)) date = parseDate(v.match(DATE_RE)[0]);
          else if (size < 0 && SIZE_RE.test(v) && !/^\d{4}-/.test(v)) size = parseSize(v);
        }
      } else {
        // nginx y otros con <pre>: fecha y tamaño en el texto que sigue al enlace.
        let n = a.nextSibling, txt = '';
        while (n && n.nodeName !== 'A' && txt.indexOf('\n') < 0) { txt += n.textContent; n = n.nextSibling; }
        txt = txt.split('\n')[0];
        const dm = txt.match(DATE_RE);
        if (dm) {
          date = parseDate(dm[0]);
          const rest = txt.slice(txt.indexOf(dm[0]) + dm[0].length).trim();
          if (rest) size = parseSize(rest);
        }
      }
      const dir = url.pathname.endsWith('/');
      let name = decodeURIComponent(url.pathname.replace(/\/$/, '').split('/').pop() || text);
      if (text && !text.endsWith('..>') && !/\.\.$/.test(text)) name = text.replace(/\/$/, '');
      entries.push({ name, href: url.href, dir, size: dir ? -1 : size, date });
    });
  }

  if (!parent && location.pathname !== '/') parent = new URL('../', location.href.split(/[?#]/)[0]).href;

  // --- Ruta con migas ---------------------------------------------------------------
  const path = decodeURIComponent(location.pathname);
  const crumbs = [];
  let acc = location.origin === 'null' || location.protocol === 'file:' ? 'file://' : location.origin;
  crumbs.push({ name: location.protocol === 'file:' ? '/' : location.host, href: acc + '/' });
  path.split('/').filter(Boolean).forEach((p) => { acc += '/' + encodeURIComponent(p); crumbs.push({ name: p, href: acc + '/' }); });

  const KIND = [
    [/\.(png|jpe?g|gif|webp|avif|svg|bmp|ico|tiff?)$/i, 'image', 'Imagen'],
    [/\.(mp4|mkv|webm|avi|mov|m4v)$/i, 'film', 'Video'],
    [/\.(mp3|ogg|flac|wav|m4a|opus|aac)$/i, 'music', 'Audio'],
    [/\.(zip|tar|gz|tgz|bz2|xz|7z|rar|zst|deb|rpm|iso)$/i, 'file-archive', 'Comprimido'],
    [/\.(js|mjs|ts|jsx|tsx|py|c|cc|cpp|h|hpp|rs|go|java|rb|php|sh|css|scss|html?|json|xml|ya?ml|toml|sql|cmake|lua)$/i, 'file-code', 'Código'],
    [/\.(txt|md|rst|log|csv|pdf|docx?|odt|rtf|ini|conf|cfg)$/i, 'file-text', 'Documento'],
  ];
  function kindOf(e) {
    if (e.dir) return ['folder', 'Carpeta'];
    for (const [re, icon, label] of KIND) if (re.test(e.name)) return [icon, label];
    return ['file', 'Archivo'];
  }

  // --- Página nueva -------------------------------------------------------------------
  const css = `
    :root { color-scheme: dark; }
    html, body { margin: 0; background: #0d0f1a; color: #e6e9f8;
      font: 13px/1.45 Inter, Cantarell, "DejaVu Sans", system-ui, sans-serif; }
    .ad-wrap { max-width: 1040px; margin: 0 auto; padding: 28px 28px 60px; }
    .ad-head { display: flex; align-items: center; gap: 14px; margin-bottom: 6px; }
    .ad-head .ad-ico { width: 44px; height: 44px; border-radius: 12px; display: flex; align-items: center;
      justify-content: center; background: linear-gradient(135deg, #5b6cff, #8c7dff); color: #fff; flex: none; }
    .ad-head .ad-ico svg { width: 22px; height: 22px; }
    .ad-head h1 { font-size: 20px; font-weight: 600; margin: 0; }
    .ad-head .ad-sub { color: #8b92b8; font-size: 12px; }
    .ad-crumbs { display: flex; flex-wrap: wrap; align-items: center; gap: 4px; margin: 16px 0 14px; }
    .ad-crumbs a { color: #b9a8ff; text-decoration: none; padding: 3px 8px; border-radius: 6px; background: #141728; }
    .ad-crumbs a:hover { background: #1c2036; }
    .ad-crumbs span { color: #4a5078; }
    .ad-bar { display: flex; gap: 10px; align-items: center; margin-bottom: 12px; }
    .ad-bar input { flex: 1; background: #141728; color: #e6e9f8; border: 1px solid #262b45; border-radius: 8px;
      padding: 8px 12px; font: inherit; outline: none; }
    .ad-bar input:focus { border-color: #8c7dff; }
    .ad-bar .ad-count { color: #8b92b8; font-size: 12px; white-space: nowrap; }
    .ad-card { background: #141728; border: 1px solid #262b45; border-radius: 12px; overflow: hidden; }
    .ad-row { display: grid; grid-template-columns: 28px 1fr 110px 150px 100px; gap: 12px; align-items: center;
      padding: 8px 16px; border-bottom: 1px solid #1a1e33; color: inherit; text-decoration: none; }
    .ad-row:last-child { border-bottom: 0; }
    a.ad-row:hover { background: #1c2036; }
    .ad-row.ad-th { color: #8b92b8; font-size: 12px; background: #11142a; user-select: none; }
    .ad-th button { all: unset; cursor: pointer; }
    .ad-th button:hover, .ad-th button.on { color: #e6e9f8; }
    .ad-row svg { width: 18px; height: 18px; color: #8b92b8; }
    .ad-row.dir svg { color: #8c7dff; }
    .ad-k-image svg { color: #4fd6a0 !important; } .ad-k-film svg, .ad-k-music svg { color: #ff8fb3 !important; }
    .ad-k-file-archive svg { color: #ffcf8f !important; } .ad-k-file-code svg { color: #6fd3ff !important; }
    .ad-name { overflow: hidden; text-overflow: ellipsis; white-space: nowrap; }
    .ad-row.dir .ad-name { font-weight: 600; }
    .ad-size, .ad-date, .ad-kind { color: #8b92b8; font-size: 12px; font-variant-numeric: tabular-nums; }
    .ad-size { text-align: right; }
    .ad-empty { padding: 30px; text-align: center; color: #8b92b8; }
    .ad-foot { margin-top: 14px; color: #4a5078; font-size: 11px; display: flex; justify-content: space-between; }
    .ad-foot button { all: unset; cursor: pointer; color: #8b92b8; } .ad-foot button:hover { color: #e6e9f8; }
    @media (max-width: 700px) { .ad-row { grid-template-columns: 28px 1fr 80px; } .ad-date, .ad-kind { display: none; } }
  `;
  const original = document.documentElement.innerHTML;
  const style = document.createElement('style');
  style.textContent = css;
  document.head.innerHTML = '';
  const meta = document.createElement('meta'); meta.name = 'viewport'; meta.content = 'width=device-width';
  const t = document.createElement('title'); t.textContent = (path === '/' ? location.host || '/' : path) + ' — carpeta';
  document.head.append(meta, t, style);

  const folders = entries.filter((e) => e.dir).length;
  const total = entries.reduce((a, e) => a + (e.size > 0 ? e.size : 0), 0);
  document.body.innerHTML = `
    <div class="ad-wrap">
      <div class="ad-head"><div class="ad-ico">${svg('folder-open')}</div>
        <div><h1></h1><div class="ad-sub"></div></div></div>
      <div class="ad-crumbs"></div>
      <div class="ad-bar"><input type="search" placeholder="Filtrar archivos y carpetas" autofocus><span class="ad-count"></span></div>
      <div class="ad-card"><div class="ad-row ad-th"><span></span>
        <button data-k="name">Nombre</button><button data-k="kind">Tipo</button>
        <button data-k="date">Modificado</button><button data-k="size" style="text-align:right">Tamaño</button></div>
        <div class="ad-list"></div></div>
      <div class="ad-foot"><span>Listado con estilo de Andromeda</span><button class="ad-raw">Ver el listado original</button></div>
    </div>`;
  const $ = (s) => document.querySelector(s);
  $('h1').textContent = path.split('/').filter(Boolean).pop() || (location.protocol === 'file:' ? '/' : location.host);
  $('.ad-sub').textContent = `${folders} carpeta${folders === 1 ? '' : 's'} · ${entries.length - folders} archivo${entries.length - folders === 1 ? '' : 's'}` + (total ? ' · ' + fmtSize(total) : '');
  crumbs.forEach((c, i) => {
    if (i) { const s = document.createElement('span'); s.textContent = '/'; $('.ad-crumbs').appendChild(s); }
    const a = document.createElement('a'); a.href = c.href; a.textContent = c.name; $('.ad-crumbs').appendChild(a);
  });

  let sortKey = 'name', asc = true;
  function render() {
    const q = $('input').value.trim().toLowerCase();
    const list = entries.filter((e) => !q || e.name.toLowerCase().includes(q));
    list.sort((a, b) => {
      if (a.dir !== b.dir) return a.dir ? -1 : 1;
      let r = 0;
      if (sortKey === 'size') r = a.size - b.size;
      else if (sortKey === 'date') r = a.date - b.date;
      else if (sortKey === 'kind') r = kindOf(a)[1].localeCompare(kindOf(b)[1]);
      if (!r) r = a.name.localeCompare(b.name, undefined, { numeric: true, sensitivity: 'base' });
      return asc ? r : -r;
    });
    const box = $('.ad-list'); box.innerHTML = '';
    if (parent && !q) {
      const a = document.createElement('a'); a.className = 'ad-row dir'; a.href = parent;
      a.innerHTML = svg('folder-up') + '<span class="ad-name">..</span><span class="ad-kind">Carpeta superior</span><span></span><span></span>';
      box.appendChild(a);
    }
    for (const e of list) {
      const [icon, label] = kindOf(e);
      const a = document.createElement('a');
      a.className = 'ad-row ad-k-' + icon + (e.dir ? ' dir' : '');
      a.href = e.href;
      a.innerHTML = svg(icon) + '<span class="ad-name"></span><span class="ad-kind"></span><span class="ad-date"></span><span class="ad-size"></span>';
      a.querySelector('.ad-name').textContent = e.name;
      a.querySelector('.ad-name').title = e.name;
      a.querySelector('.ad-kind').textContent = label;
      a.querySelector('.ad-date').textContent = e.date ? new Date(e.date).toLocaleString('es-AR', { day: '2-digit', month: '2-digit', year: 'numeric', hour: '2-digit', minute: '2-digit', hour12: false }) : '';
      a.querySelector('.ad-size').textContent = fmtSize(e.size);
      box.appendChild(a);
    }
    if (!list.length) box.innerHTML = '<div class="ad-empty">' + (q ? 'Nada coincide con el filtro.' : 'La carpeta está vacía.') + '</div>';
    $('.ad-count').textContent = q ? `${list.length} de ${entries.length}` : `${entries.length} elementos`;
    document.querySelectorAll('.ad-th button').forEach((b) => b.classList.toggle('on', b.dataset.k === sortKey));
  }
  document.querySelectorAll('.ad-th button').forEach((b) => {
    b.onclick = () => { if (sortKey === b.dataset.k) asc = !asc; else { sortKey = b.dataset.k; asc = true; } render(); };
  });
  $('input').addEventListener('input', render);
  $('.ad-raw').onclick = () => { document.documentElement.innerHTML = original; };
  render();
})();

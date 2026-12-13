// Utilidades de las páginas internas.
(function () {
  'use strict';
  const COLORS = ['#5b6cff', '#8c7dff', '#b48cff', '#d18cff', '#ff8fb1', '#ffb38f', '#4fd6a0', '#4fb8d6'];
  function host(url) { try { return new URL(url).hostname.replace(/^www\./, ''); } catch (e) { return url; } }
  function rawHost(url) { try { return new URL(url).hostname; } catch (e) { return ''; } }
  // Icono del sitio (favicon guardado por el navegador) o, si no hay, la inicial en color.
  function tile(url) {
    const h = host(url);
    let n = 0; for (const c of h) n = (n * 31 + c.charCodeAt(0)) >>> 0;
    const el = document.createElement('div');
    el.className = 'tile';
    const letter = () => {
      el.classList.remove('fav');
      el.textContent = h[0] || '?';
      el.style.background = COLORS[n % COLORS.length];
    };
    const rh = rawHost(url);
    if (!rh) { letter(); return el; }
    el.classList.add('fav');
    const img = document.createElement('img');
    img.alt = '';
    img.onerror = letter;
    img.src = 'andromeda://favicon/' + rh;
    el.appendChild(img);
    return el;
  }
  function iconButton(icon, title, onclick, extra) {
    const b = document.createElement('button');
    b.className = 'ibtn' + (extra ? ' ' + extra : '');
    b.title = title;
    b.innerHTML = `<i class="icon sm ${icon}"></i>`;
    b.onclick = onclick;
    return b;
  }
  function day(ms) {
    const d = new Date(ms), today = new Date();
    const y = new Date(); y.setDate(today.getDate() - 1);
    if (d.toDateString() === today.toDateString()) return 'Hoy';
    if (d.toDateString() === y.toDateString()) return 'Ayer';
    return d.toLocaleDateString('es', { weekday: 'long', day: 'numeric', month: 'long', year: 'numeric' });
  }
  function time(ms) { return new Date(ms).toLocaleTimeString('es-AR', { hour: '2-digit', minute: '2-digit', hour12: false }); }
  // 13/12/2026 14:05 (24 horas)
  function dateTime(ms) {
    return ms ? new Date(ms).toLocaleDateString('es-AR', { day: '2-digit', month: '2-digit', year: 'numeric' }) + ' ' + time(ms) : '—';
  }
  function stars() {
    const c = document.getElementById('bg-stars');
    if (c && window.AndromedaSky) AndromedaSky.start(c, { galaxy: false, stars: 220, speed: 0.6 });
  }
  window.AndromedaUI = { host, tile, iconButton, day, time, dateTime, stars };
})();

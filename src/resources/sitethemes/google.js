// Andromeda — tema para Google (www.google.*).
//
// Se ejecuta al crear el documento (proceso renderizador) y solo cambia lo que el usuario
// ve en su propio navegador. Google usa variables CSS ofuscadas que cambian seguido, así
// que en vez de depender de nombres fijos, se leen los colores de :root y se convierten a
// la paleta de Andromeda según su luminosidad y su tono.
(function () {
  'use strict';
  if (window.__andromedaGoogleTheme) return;
  window.__andromedaGoogleTheme = true;

  const PAL = {
    bg: '#0d0f1a', surface: '#141728', surface2: '#1c2036', line: '#262b45',
    text: '#e6e9f8', muted: '#8b92b8', accent: '#8c7dff', accent2: '#b9a8ff', warm: '#ffcf8f'
  };

  const BASE_CSS = `
    :root { color-scheme: dark !important; }
    html, body { background: ${PAL.bg} !important; color: ${PAL.text} !important; }
    a { color: ${PAL.accent2}; }
    a:visited { color: #c9a8ff; }
    input, textarea { color: ${PAL.text} !important; caret-color: ${PAL.accent} !important; }
    ::selection { background: ${PAL.accent}; color: #fff; }
    .andromeda-google-logo { display: block; margin: 0 auto; max-width: 100%;
      filter: drop-shadow(0 0 10px rgba(140, 125, 255, .45)); }
    #gb a:not([role=button]):not([href*="ServiceLogin"]) { color: ${PAL.text} !important; }
    a[href*="ServiceLogin"] { background: ${PAL.accent} !important; color: #fff !important; }
  `;

  // --- Conversión de colores ----------------------------------------------------
  const probe = document.createElement('canvas').getContext('2d');
  function parse(value) {
    const v = value.trim();
    if (!v || v.startsWith('var(') || /gradient|url\(/.test(v)) return null;
    probe.fillStyle = '#010203';
    probe.fillStyle = v;
    const out = probe.fillStyle;
    if (out === '#010203' && !/^#010203$/i.test(v)) return null;  // no es un color
    let r, g, b, a = 1;
    if (out[0] === '#') {
      r = parseInt(out.slice(1, 3), 16); g = parseInt(out.slice(3, 5), 16); b = parseInt(out.slice(5, 7), 16);
    } else {
      const m = out.match(/rgba?\(([^)]+)\)/);
      if (!m) return null;
      [r, g, b, a = 1] = m[1].split(',').map(Number);
    }
    return { r, g, b, a };
  }
  function hsl({ r, g, b }) {
    r /= 255; g /= 255; b /= 255;
    const max = Math.max(r, g, b), min = Math.min(r, g, b), l = (max + min) / 2;
    if (max === min) return { h: 0, s: 0, l };
    const d = max - min;
    const s = l > 0.5 ? d / (2 - max - min) : d / (max + min);
    let h = max === r ? (g - b) / d + (g < b ? 6 : 0) : max === g ? (b - r) / d + 2 : (r - g) / d + 4;
    return { h: h * 60, s, l };
  }
  function withAlpha(hex, a) {
    if (a >= 1) return hex;
    const n = parseInt(hex.slice(1), 16);
    return `rgba(${n >> 16}, ${(n >> 8) & 255}, ${n & 255}, ${a})`;
  }
  function mapColor(c) {
    const { h, s, l } = hsl(c);
    let out;
    if (s > 0.45 && h >= 195 && h <= 250) out = l > 0.75 ? PAL.surface2 : (l < 0.3 ? PAL.accent2 : PAL.accent);
    else if (s > 0.45) return null;                // otros colores (rojo, verde, amarillo): se respetan
    else if (l >= 0.97) out = PAL.bg;
    else if (l >= 0.9) out = PAL.surface;
    else if (l >= 0.8) out = PAL.surface2;
    else if (l >= 0.65) out = PAL.line;
    else if (l >= 0.35) out = PAL.muted;
    else out = PAL.text;
    return withAlpha(out, c.a);
  }

  // --- Variables de :root ----------------------------------------------------------
  const done = new Set();
  function recolor() {
    const root = document.documentElement;
    if (!root) return;
    const cs = getComputedStyle(root);
    for (const sheet of Array.from(document.styleSheets)) {
      let rules;
      try { rules = sheet.cssRules; } catch (e) { continue; }  // hojas de otro origen
      if (!rules) continue;
      for (const rule of Array.from(rules)) {
        if (!rule.style || !rule.selectorText || !/(^|,)\s*(:root|html|body)/.test(rule.selectorText)) continue;
        for (let i = 0; i < rule.style.length; i++) {
          const name = rule.style[i];
          if (!name.startsWith('--') || done.has(name)) continue;
          const c = parse(cs.getPropertyValue(name));
          if (!c) continue;
          const mapped = mapColor(c);
          done.add(name);
          if (mapped) root.style.setProperty(name, mapped, 'important');
        }
      }
    }
  }

  // --- Logo: "Google" hecho de estrellas -------------------------------------------
  const NS = 'http://www.w3.org/2000/svg';
  let seed = 224;
  const rnd = () => ((seed = (seed * 16807) % 2147483647) / 2147483647);
  function starLogo(width, height) {
    const w = Math.max(120, Math.round(width || 272)), hgt = Math.max(40, Math.round(height || 92));
    const svg = document.createElementNS(NS, 'svg');
    svg.setAttribute('viewBox', '0 0 272 92');
    svg.setAttribute('width', w);
    svg.setAttribute('height', hgt);
    svg.setAttribute('role', 'img');
    svg.setAttribute('aria-label', 'Google');
    svg.classList.add('andromeda-google-logo');
    const uid = 'ag' + Math.floor(rnd() * 1e6);
    svg.innerHTML = `
      <defs>
        <linearGradient id="${uid}g" x1="0" x2="1">
          <stop offset="0" stop-color="#5b6cff"/><stop offset=".55" stop-color="#b48cff"/>
          <stop offset="1" stop-color="#ffcf8f"/>
        </linearGradient>
        <clipPath id="${uid}c">
          <text x="136" y="70" text-anchor="middle" font-size="76" font-weight="700"
                font-family="'Product Sans','Google Sans',Inter,Cantarell,sans-serif">Google</text>
        </clipPath>
      </defs>
      <text x="136" y="70" text-anchor="middle" font-size="76" font-weight="700" fill="url(#${uid}g)"
            opacity=".4" font-family="'Product Sans','Google Sans',Inter,Cantarell,sans-serif">Google</text>`;
    const stars = document.createElementNS(NS, 'g');
    stars.setAttribute('clip-path', `url(#${uid}c)`);
    for (let i = 0; i < 900; i++) {
      const c = document.createElementNS(NS, 'circle');
      const x = 20 + rnd() * 232, y = 8 + rnd() * 78;
      c.setAttribute('cx', x.toFixed(1));
      c.setAttribute('cy', y.toFixed(1));
      c.setAttribute('r', (0.6 + rnd() * 1.7).toFixed(2));
      const t = (x - 20) / 232;
      c.setAttribute('fill', t < 0.5 ? (rnd() < 0.5 ? '#c3c8ff' : '#8c7dff') : (rnd() < 0.5 ? '#e0c8ff' : '#ffcf8f'));
      c.setAttribute('opacity', (0.75 + rnd() * 0.25).toFixed(2));
      stars.appendChild(c);
    }
    svg.appendChild(stars);
    // Destellos alrededor de las letras.
    for (const [x, y, r] of [[18, 22, 2.2], [254, 16, 1.6], [262, 74, 2.4], [96, 86, 1.2], [190, 8, 1.4]]) {
      const c = document.createElementNS(NS, 'circle');
      c.setAttribute('cx', x); c.setAttribute('cy', y); c.setAttribute('r', r);
      c.setAttribute('fill', '#fffaf0');
      svg.appendChild(c);
    }
    return svg;
  }

  const LOGO_SELECTORS = [
    'img.lnXdpd', 'img[alt="Google"]', 'svg[aria-label="Google"]:not(.andromeda-google-logo)',
    '#logo img', '#logo svg:not(.andromeda-google-logo)', 'a#logo > svg:not(.andromeda-google-logo)'
  ].join(',');
  function replaceLogos() {
    for (const el of document.querySelectorAll(LOGO_SELECTORS)) {
      if (el.dataset && el.dataset.andromeda) continue;
      const rect = el.getBoundingClientRect();
      const w = rect.width || el.getAttribute('width');
      const h = rect.height || el.getAttribute('height');
      if (!w && !h) continue;
      el.replaceWith(starLogo(Number(w) || 272, Number(h) || 92));
    }
  }

  // --- Aplicación ---------------------------------------------------------------
  try {
    const sheet = new CSSStyleSheet();
    sheet.replaceSync(BASE_CSS);
    document.adoptedStyleSheets = [...document.adoptedStyleSheets, sheet];
  } catch (e) { /* sin hojas construibles */ }

  let pending = false;
  function update() {
    if (pending) return;
    pending = true;
    requestAnimationFrame(() => { pending = false; recolor(); replaceLogos(); });
  }
  new MutationObserver(update).observe(document, { childList: true, subtree: true });
  document.addEventListener('DOMContentLoaded', update);
  window.addEventListener('load', update);
})();

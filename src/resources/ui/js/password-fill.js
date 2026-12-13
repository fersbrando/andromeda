// Andromeda — lista de cuentas guardadas en los formularios de inicio de sesión.
//
// El navegador inyecta: (function (USERS) {...})([{id, user}, ...]). Solo recibe los
// nombres de usuario. Al elegir una cuenta, se pide la contraseña al navegador con un
// mensaje de consola; el navegador comprueba que la cuenta pertenezca al sitio abierto y
// llama a window.__andromedaFill({user, pass, submit}).
// La lista vive en un Shadow DOM cerrado para que los estilos del sitio no la alteren.
(function (USERS) {
  'use strict';
  if (window.__andromedaFillReady) { window.__andromedaUsers = USERS; return; }
  window.__andromedaFillReady = true;
  window.__andromedaUsers = USERS;
  // Sin el autocompletado de formularios de Chromium en los campos de login: la lista de
  // Andromeda lo reemplaza y no se superponen.
  const quiet = () => document.querySelectorAll('input[type=password]').forEach((p) => {
    const scope = p.form || document;
    scope.querySelectorAll('input[type=text], input[type=email], input[type=tel], input:not([type])')
      .forEach((i) => i.setAttribute('autocomplete', 'off'));
  });
  quiet();

  const isUserField = (el) => el instanceof HTMLInputElement && !el.disabled &&
    (/^(text|email|tel)$/i.test(el.type) || /username|email/i.test(el.autocomplete || '')) &&
    !!(el.form ? el.form.querySelector('input[type=password]') : document.querySelector('input[type=password]'));
  const isPassField = (el) => el instanceof HTMLInputElement && el.type === 'password' && !el.disabled;

  function setValue(input, value) {
    // Usa el setter nativo para que React, Vue y Angular detecten el cambio.
    const setter = Object.getOwnPropertyDescriptor(HTMLInputElement.prototype, 'value').set;
    setter.call(input, value);
    input.dispatchEvent(new Event('input', { bubbles: true }));
    input.dispatchEvent(new Event('change', { bubbles: true }));
  }

  function findFields() {
    const pass = Array.from(document.querySelectorAll('input[type=password]'))
      .find((i) => !i.disabled && i.offsetParent !== null) ||
      document.querySelector('input[type=password]');
    let user = null;
    const scope = (pass && pass.form) || document;
    const inputs = Array.from(scope.querySelectorAll('input'));
    const idx = pass ? inputs.indexOf(pass) : inputs.length;
    for (let i = idx - 1; i >= 0; i--) {
      const el = inputs[i];
      if (!el.disabled && (/^(text|email|tel)$/i.test(el.type) || /username|email/i.test(el.autocomplete || ''))) {
        user = el; break;
      }
    }
    if (!user) user = scope.querySelector('input[autocomplete~="username"], input[type=email]');
    return { user, pass };
  }

  // Lo llama el navegador con la contraseña de la cuenta elegida. Devuelve true si completó.
  window.__andromedaFill = function (d) {
    const { user, pass } = findFields();
    if (!user && !pass) return false;
    if (user && d.user) setValue(user, d.user);
    if (pass) setValue(pass, d.pass);
    hide();
    if (d.submit && (pass || user)) {
      const form = (pass || user).form;
      setTimeout(() => {
        const btn = form && form.querySelector('button[type=submit], input[type=submit], button:not([type])');
        if (btn) btn.click();
        else if (form && form.requestSubmit) form.requestSubmit();
      }, 250);
    }
    return true;
  };

  // --- Lista desplegable ---------------------------------------------------------
  let host = null, root = null, anchor = null;
  const CSS = `
    :host { all: initial; }
    .box { position: fixed; z-index: 2147483647; min-width: 240px; max-width: 360px;
      background: #141728; border: 1px solid #262b45; border-radius: 10px; overflow: hidden;
      box-shadow: 0 12px 40px rgba(0,0,0,.45); font: 13px/1.4 Inter, Cantarell, "DejaVu Sans", sans-serif;
      color: #e6e9f8; }
    .head { display: flex; align-items: center; gap: 8px; padding: 8px 12px; font-size: 11px;
      letter-spacing: .08em; text-transform: uppercase; color: #8b92b8; border-bottom: 1px solid #262b45; }
    .head svg { width: 14px; height: 14px; }
    .item { display: flex; align-items: center; gap: 10px; padding: 9px 12px; cursor: pointer; }
    .item:hover, .item.sel { background: #1c2036; }
    .av { width: 26px; height: 26px; border-radius: 50%; flex: none; display: flex; align-items: center;
      justify-content: center; font-weight: 600; color: #fff; text-transform: uppercase;
      background: linear-gradient(135deg, #5b6cff, #b48cff); }
    .u { overflow: hidden; text-overflow: ellipsis; white-space: nowrap; }
    .dots { color: #8b92b8; font-size: 11px; letter-spacing: 2px; }`;
  // Icono Lucide "key-round" (ISC), incrustado.
  const KEY = '<svg viewBox="0 0 24 24" fill="none" stroke="#ffcf8f" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"><path d="M2.586 17.414A2 2 0 0 0 2 18.828V21a1 1 0 0 0 1 1h3a1 1 0 0 0 1-1v-1a1 1 0 0 1 1-1h1a1 1 0 0 0 1-1v-1a1 1 0 0 1 1-1h.172a2 2 0 0 0 1.414-.586l.814-.814a6.5 6.5 0 1 0-4-4z"/><circle cx="16.5" cy="7.5" r=".5" fill="#ffcf8f"/></svg>';

  function hide() { if (host) host.style.display = 'none'; anchor = null; }

  function show(input) {
    const users = window.__andromedaUsers || [];
    if (!users.length) return;
    if (!host) {
      host = document.createElement('andromeda-passwords');
      root = host.attachShadow({ mode: 'closed' });
      document.documentElement.appendChild(host);
    }
    anchor = input;
    const r = input.getBoundingClientRect();
    root.innerHTML = `<style>${CSS}</style><div class="box"><div class="head">${KEY}<span>Cuentas guardadas · Andromeda</span></div></div>`;
    const box = root.querySelector('.box');
    box.style.left = Math.max(4, r.left) + 'px';
    box.style.top = (r.bottom + 4) + 'px';
    box.style.minWidth = Math.max(240, r.width) + 'px';
    for (const u of users) {
      const it = document.createElement('div');
      it.className = 'item';
      it.innerHTML = '<div class="av"></div><div class="u"></div><span style="flex:1"></span><span class="dots">••••••</span>';
      it.querySelector('.av').textContent = (u.user || '?')[0];
      it.querySelector('.u').textContent = u.user || '(sin usuario)';
      it.addEventListener('mousedown', (e) => {
        e.preventDefault();  // no quitar el foco del campo
        console.log('andromeda:pwfill:' + u.id);
        hide();
      });
      box.appendChild(it);
    }
    host.style.display = '';
  }

  document.addEventListener('focusin', (e) => {
    const el = e.target;
    quiet();
    if (isUserField(el) || isPassField(el)) show(el); else hide();
  }, true);
  document.addEventListener('mousedown', (e) => {
    if (host && e.target !== host && e.target !== anchor) hide();
  }, true);
  document.addEventListener('keydown', (e) => { if (e.key === 'Escape') hide(); }, true);
  window.addEventListener('scroll', () => { if (anchor) show(anchor); }, true);
  window.addEventListener('resize', hide);
  // Si el campo ya tiene el foco al cargar, mostrar la lista.
  const active = document.activeElement;
  if (active && (isUserField(active) || isPassField(active))) show(active);
})

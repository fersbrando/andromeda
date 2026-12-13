// Puente entre las páginas internas (andromeda://) y el proceso del navegador.
// Usa CefMessageRouter (window.cefQuery). Cada llamada devuelve una Promise.
(function () {
  'use strict';
  function call(cmd, args) {
    return new Promise((resolve, reject) => {
      if (!window.cefQuery) { reject(new Error('cefQuery no disponible')); return; }
      window.cefQuery({
        request: JSON.stringify({ cmd, args: args || {} }),
        onSuccess: (r) => { try { resolve(r ? JSON.parse(r) : null); } catch (e) { resolve(r); } },
        onFailure: (code, msg) => reject(new Error(msg + ' (' + code + ')'))
      });
    });
  }
  window.andromeda = Object.assign(window.andromeda || {}, { call });
})();

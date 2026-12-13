// Andromeda — detección de inicios de sesión para ofrecer guardar la contraseña.
// El navegador lo inyecta en el documento principal de las páginas http(s). Cuando el
// usuario envía un formulario con contraseña, avisa por un mensaje de consola que el
// navegador intercepta (no se muestra en la consola). El navegador toma el origen de la
// URL real de la pestaña y siempre pregunta antes de guardar.
(function () {
  'use strict';
  if (window.__andromedaPw) return;
  window.__andromedaPw = true;
  let last = '';

  function findUser(pw) {
    const scope = pw.form || document;
    const inputs = Array.from(scope.querySelectorAll('input'));
    const idx = inputs.indexOf(pw);
    const isUser = (i) => i.value && !i.disabled &&
      (/^(text|email|tel)$/i.test(i.type) || /username|email/i.test(i.autocomplete || ''));
    for (let i = idx - 1; i >= 0; i--) if (isUser(inputs[i])) return inputs[i].value;
    const hidden = scope.querySelector('input[autocomplete~="username"], input[type=email]');
    return hidden && hidden.value ? hidden.value : '';
  }

  function capture(root) {
    const pw = Array.from((root || document).querySelectorAll('input[type=password]'))
      .find((i) => i.value);
    if (!pw) return;
    const user = findUser(pw);
    const key = user + '\n' + pw.value;
    if (key === last) return;
    last = key;
    console.log('andromeda:pw:' + JSON.stringify({ user, pass: pw.value }));
  }

  document.addEventListener('submit', (e) => capture(e.target), true);
  document.addEventListener('click', (e) => {
    const b = e.target.closest && e.target.closest('button, input[type=submit], [role=button]');
    if (b) capture(b.form || document);
  }, true);
  document.addEventListener('keydown', (e) => {
    if (e.key === 'Enter' && e.target && e.target.type === 'password') capture(e.target.form || document);
  }, true);
})();

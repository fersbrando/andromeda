// Barra lateral común de las páginas internas.
(function () {
  'use strict';
  const LINKS = [
    ['andromeda://history/', 'i-history', 'Historial'],
    ['andromeda://bookmarks/', 'i-bookmark', 'Favoritos'],
    ['andromeda://passwords/', 'i-key-round', 'Contraseñas'],
    ['andromeda://screenshots/', 'i-camera', 'Capturas'],
    null,
    ['andromeda://settings/#privacidad', 'i-shield-check', 'Privacidad y registros'],
    ['andromeda://settings/#busqueda', 'i-search', 'Búsqueda'],
    ['andromeda://settings/#nuevapestana', 'i-sparkles', 'Nueva pestaña'],
    ['andromeda://settings/#interfaz', 'i-sliders-horizontal', 'Interfaz'],
    ['andromeda://settings/#temas', 'i-globe', 'Temas de sitios'],
    ['andromeda://settings/#complementos', 'i-server', 'Complementos'],
    ['andromeda://settings/#atajos', 'i-keyboard', 'Atajos de teclado'],
    ['andromeda://settings/#acerca', 'i-settings', 'Acerca de Andromeda']
  ];
  function render() {
    const nav = document.querySelector('nav.side');
    if (!nav) return;
    nav.innerHTML = '<div class="brand"><img src="andromeda://ui/img/logo.svg" alt="">ANDROMEDA</div>';
    let here = location.href;
    if (here === 'andromeda://settings/' || here === 'andromeda://settings/#') here += '#privacidad';
    here = here.replace('/##', '/#');
    for (const l of LINKS) {
      if (!l) { nav.appendChild(document.createElement('hr')); continue; }
      const a = document.createElement('a');
      a.href = l[0];
      a.innerHTML = `<i class="icon ${l[1]}"></i><span></span>`;
      a.lastChild.textContent = l[2];
      if (here === l[0] || (!l[0].includes('#') && here.split('#')[0] === l[0])) a.classList.add('sel');
      nav.appendChild(a);
    }
  }
  window.addEventListener('hashchange', render);
  document.addEventListener('DOMContentLoaded', render);
  window.AndromedaNav = { render };
})();

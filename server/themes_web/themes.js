// Theme Packs page: lists packs.json (format in docs/BETA7_MODULAR_PLAN.md section 2). Static, no server code.
'use strict';
(function () {
  const grid = document.getElementById('grid');
  const status = document.getElementById('status');
  const count = document.getElementById('count');
  const q = document.getElementById('q');
  let packs = [];

  function el(tag, cls, text) {
    const e = document.createElement(tag);
    if (cls) e.className = cls;
    if (text != null) e.textContent = text;
    return e;
  }
  function mb(bytes) {
    if (!(bytes > 0)) return '';
    return bytes >= 1e9 ? (bytes / 1e9).toFixed(2) + ' GB' : Math.max(0.1, bytes / 1e6).toFixed(bytes < 1e7 ? 1 : 0) + ' MB';
  }
  function credit(c) { return typeof c === 'string' ? c : (c && c.name ? c.name + (c.role ? ' (' + c.role + ')' : '') : ''); }
  // Relative urls resolve against packs.json's own address (same rule as the game).
  function abs(u) { try { return new URL(u, location.origin + '/packs.json').href; } catch (e) { return ''; } }

  function card(p) {
    const c = el('article', 'card pack');
    const wrap = el('div', 'pic-wrap');
    if (p.icon) {
      const img = el('img', 'icon');
      img.src = abs(p.icon); img.alt = ''; img.loading = 'lazy'; img.width = 96; img.height = 96;
      wrap.appendChild(img);
    } else {
      wrap.appendChild(el('span', 'icon none', '?'));
    }
    if (p.kind && p.kind !== 'style') wrap.appendChild(el('span', 'badge', p.kind));
    c.appendChild(wrap);

    const b = el('div', 'body-c');
    b.appendChild(el('h3', null, p.name || p.id));
    const meta = [mb(p.size), p.version ? 'v' + p.version : ''].filter(Boolean).join(' · ');
    if (meta) b.appendChild(el('div', 'tags', meta));
    if (p.description) b.appendChild(el('p', 'desc', p.description));
    const cr = (p.credits || []).map(credit).filter(Boolean);
    if (cr.length) b.appendChild(el('div', 'by', 'By ' + cr.join(', ')));
    if (p.requires && p.requires.length) b.appendChild(el('div', 'needs', 'Also needs: ' + p.requires.join(', ')));

    const actions = el('div', 'actions');
    const url = (p.urls || []).map(abs).find(Boolean);
    if (url) {
      const a = el('a', 'btn accent', 'Download');
      a.href = url; a.rel = 'nofollow';
      actions.appendChild(a);
    }
    b.appendChild(actions);
    c.appendChild(b);
    return c;
  }

  function render() {
    const term = q.value.trim().toLowerCase();
    const shown = packs.filter(p => !term ||
      [p.name, p.id, p.description, (p.credits || []).map(credit).join(' ')].join(' ').toLowerCase().includes(term));
    grid.replaceChildren(...shown.map(card));
    count.textContent = packs.length ? packs.length + (packs.length === 1 ? ' pack' : ' packs') : '';
    status.textContent = packs.length && !shown.length ? 'No packs match that search.' : '';
  }

  function comingSoon() {
    status.textContent = '';
    const s = el('div', 'soon');
    s.appendChild(el('h2', null, 'Theme packs are coming in Beta 7'));
    s.appendChild(el('p', null, 'Every game style becomes its own download, so the base game stays small and you only get the styles you want.'));
    s.appendChild(el('p', null, 'Until then, the full game download already has every style built in.'));
    const a = el('a', 'btn accent', 'Get the game');
    a.href = 'https://antonretro.com/library/mario-multiverse-revival';
    s.appendChild(a);
    grid.replaceWith(s);
    document.querySelector('.controls').style.display = 'none'; // .bar's display:flex beats [hidden]
  }

  q.addEventListener('input', render);
  document.getElementById('search').addEventListener('submit', e => { e.preventDefault(); render(); });

  fetch('/packs.json', { cache: 'no-cache' })
    .then(r => (r.ok ? r.json() : null))
    .then(j => {
      packs = j && Array.isArray(j.packs) ? j.packs : [];
      if (!packs.length) return comingSoon();
      packs.sort((a, b) => (a.kind === 'core' ? -1 : 0) - (b.kind === 'core' ? -1 : 0) || String(a.name || a.id).localeCompare(String(b.name || b.id)));
      render();
    })
    .catch(comingSoon);
})();

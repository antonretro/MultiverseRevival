// Theme Packs page: lists packs.json (format in docs/BETA7_MODULAR_PLAN.md section 2). Static, no server code.
'use strict';
(function () {
  const grid = document.getElementById('grid');
  const status = document.getElementById('status');
  const count = document.getElementById('count');
  const q = document.getElementById('q');
  let packs = [];
  let kinds = [];      // packs.json "kinds": [{kind, label}], in tab order
  let tab = (location.hash || '').slice(1);  // '' = all; #costume etc. is shareable
  let sort = 'featured';
  let updated = '';
  const SEEN_KEY = 'mvr-themes-seen';
  let seen = null;      // ids seen on the last visit (null = first visit: nothing is "new")
  try { const v = localStorage.getItem(SEEN_KEY); seen = v ? new Set(JSON.parse(v)) : null; } catch (e) { seen = null; }
  const reduced = window.matchMedia && matchMedia('(prefers-reduced-motion: reduce)').matches;
  const tabs = document.createElement('nav');
  tabs.className = 'tabs'; tabs.setAttribute('aria-label', 'Pack kinds');
  grid.before(tabs);
  const kindOf = p => (p.kind === 'core' ? 'style' : (p.kind || 'style'));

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

  function card(p, i) {
    const c = el('article', 'card pack');
    c.style.setProperty('--i', Math.min(i || 0, 20));
    c.tabIndex = 0;
    const wrap = el('div', 'pic-wrap');
    if (p.icon) {
      const img = el('img', 'icon');
      img.src = abs(p.icon); img.alt = ''; img.loading = 'lazy'; img.width = 96; img.height = 96;
      wrap.appendChild(img);
    } else {
      wrap.appendChild(el('span', 'icon none', '?'));
    }
    if (p.kind && p.kind !== 'style') wrap.appendChild(el('span', 'badge', p.kind));
    if (seen && !seen.has(p.id)) wrap.appendChild(el('span', 'badge new', 'NEW'));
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
    const shown = packs.filter(p => (!tab || kindOf(p) === tab) && (!term ||
      [p.name, p.id, p.description, (p.credits || []).map(credit).join(' ')].join(' ').toLowerCase().includes(term)));
    const order = {
      featured: (a, b) => (a.kind === 'core' ? -1 : 0) - (b.kind === 'core' ? -1 : 0) || String(a.name || a.id).localeCompare(String(b.name || b.id)),
      name: (a, b) => String(a.name || a.id).localeCompare(String(b.name || b.id)),
      small: (a, b) => (a.size || 0) - (b.size || 0),
      big: (a, b) => (b.size || 0) - (a.size || 0),
    }[sort];
    shown.sort(order);
    grid.replaceChildren(...shown.map(card));
    renderTabs();
    count.textContent = packs.length ? packs.length + (packs.length === 1 ? ' pack' : ' packs') : '';
    renderHero();
    status.textContent = packs.length && !shown.length ? 'No packs match that search.' : '';
  }

  function ago(iso) {
    const t = Date.parse(iso); if (!t) return '';
    const m = Math.max(0, Math.round((Date.now() - t) / 60000));
    if (m < 1) return 'just now';
    if (m < 60) return m + ' min ago';
    const h = Math.round(m / 60); if (h < 48) return h + (h === 1 ? ' hour ago' : ' hours ago');
    return Math.round(h / 24) + ' days ago';
  }
  // Top strip: a slow marquee of every pack picture + live numbers.
  const hero = el('section', 'hero');
  const track = el('div', 'track');
  const stats = el('div', 'stats');
  hero.append(track, stats);
  document.querySelector('.controls').before(hero);
  let heroKey = '';
  function renderHero() {
    const total = packs.reduce((n, p) => n + (p.size || 0), 0);
    const authors = new Set(packs.flatMap(p => (p.credits || []).map(credit)).filter(Boolean));
    const fresh = seen ? packs.filter(p => !seen.has(p.id)).length : 0;
    stats.replaceChildren(
      ...[[packs.length, 'packs'], [mb(total), 'in total'], [authors.size, authors.size === 1 ? 'author' : 'authors'],
          fresh ? [fresh, 'new since your last visit'] : null, updated ? [ago(updated), 'last update'] : null]
        .filter(Boolean).map(([v, l]) => { const d = el('div', 'stat'); d.append(el('b', null, String(v)), el('span', null, l)); return d; }));
    const key = packs.map(p => p.id).join();
    if (key === heroKey) return;
    heroKey = key;
    const pics = packs.filter(p => p.icon);
    const row = pics.concat(pics.length < 8 ? pics : []).concat(pics.length < 4 ? pics : []);
    track.replaceChildren(...row.concat(row).map(p => {
      const a = el('button', 'tile'); a.type = 'button'; a.title = p.name || p.id;
      const img = el('img'); img.src = abs(p.icon); img.alt = ''; img.loading = 'lazy';
      a.appendChild(img);
      a.addEventListener('click', () => { q.value = p.name || p.id; tab = ''; render(); grid.scrollIntoView({ behavior: reduced ? 'auto' : 'smooth' }); });
      return a;
    }));
    track.style.setProperty('--n', row.length);
    hero.hidden = !pics.length;
  }

  function renderTabs() {
    const count = k => k.kind ? packs.filter(p => kindOf(p) === k.kind).length : packs.length;
    // Empty kinds get no tab (an open "#kind" link still keeps its own tab).
    const list = [{ kind: '', label: 'All' }].concat(kinds).filter(k => !k.kind || k.kind === tab || count(k) > 0);
    tabs.replaceChildren(...list.map(k => {
      const n = count(k);
      const b = el('button', 'tab' + (k.kind === tab ? ' on' : ''), k.label + ' (' + n + ')');
      b.type = 'button';
      b.setAttribute('aria-pressed', k.kind === tab ? 'true' : 'false');
      b.addEventListener('click', () => {
        tab = k.kind;
        history.replaceState(null, '', tab ? '#' + tab : location.pathname + location.search);
        render();
      });
      return b;
    }));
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

  const sel = el('select', 'sort'); sel.setAttribute('aria-label', 'Sort packs');
  [['featured', 'Featured'], ['name', 'A to Z'], ['small', 'Smallest first'], ['big', 'Biggest first']]
    .forEach(([v, l]) => { const o = el('option', null, l); o.value = v; sel.appendChild(o); });
  sel.addEventListener('change', () => { sort = sel.value; render(); });
  document.getElementById('search').appendChild(sel);
  window.addEventListener('hashchange', () => { tab = (location.hash || '').slice(1); render(); });
  q.addEventListener('input', render);
  document.getElementById('search').addEventListener('submit', e => { e.preventDefault(); render(); });

  function load(first) {
  return fetch('/packs.json', { cache: 'no-cache' })
    .then(r => (r.ok ? r.json() : null))
    .then(j => {
      if (!first && j && j.updated === updated) { renderHero(); return; }
      updated = j && j.updated || '';
      packs = j && Array.isArray(j.packs) ? j.packs : [];
      kinds = j && Array.isArray(j.kinds) ? j.kinds.filter(k => k && k.kind && k.label) : [];
      if (!packs.length) { if (first) comingSoon(); return; }
      if (kinds.length && tab && !kinds.some(k => k.kind === tab)) tab = '';
      render();
      try { localStorage.setItem(SEEN_KEY, JSON.stringify(packs.map(p => p.id))); } catch (e) { /* private mode */ }
    })
    .catch(() => { if (first) comingSoon(); });
  }
  load(true);
  setInterval(() => { if (!document.hidden) load(false); }, 60000);  // new packs show up without a reload
})();

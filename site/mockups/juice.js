// Multiverse Revival mockups: shared "juice" (docs/ui_design_system.md section 17).
// Springs, press squash, hover lift, gliding selection rim, staggered pop-ins, count-ups, bursts, confetti,
// UI sounds (WebAudio blips standing in for ui_* SFX) and light pad rumble. Mirrors the C++ `anim` helper.
(() => {
  const still = /[?&]still/.test(location.search);  // ?still = final frame, no motion (screenshots)
  if (still) document.documentElement.classList.add('still');
  const reduce = still || matchMedia('(prefers-reduced-motion: reduce)').matches;
  const SPRING = { gentle: [170, 26], snappy: [400, 28], bouncy: [520, 20], wobbly: [180, 12] };

  // ---- spring solver (semi-implicit Euler, fixed 1/240 s sub-steps, like anim::SpringValue) ----
  class Spring {
    constructor(v = 0, kind = 'snappy', onStep) { this.v = v; this.t = v; this.vel = 0; this.kind = kind; this.on = onStep; this.raf = 0; }
    set(t) { this.t = t; if (reduce) { this.v = t; this.vel = 0; this.on(this.v); return; } if (!this.raf) { this.last = performance.now(); this.raf = requestAnimationFrame(n => this.tick(n)); } }
    snap(v) { this.v = this.t = v; this.vel = 0; this.on(v); }
    tick(now) {
      let dt = Math.min((now - this.last) / 1000, 0.05); this.last = now;
      const [k, c] = SPRING[this.kind];
      for (let s = 0; s < dt; s += 1 / 240) { const a = -k * (this.v - this.t) - c * this.vel; this.vel += a / 240; this.v += this.vel / 240; }
      this.on(this.v);
      if (Math.abs(this.v - this.t) < 0.05 && Math.abs(this.vel) < 0.05) { this.v = this.t; this.on(this.v); this.raf = 0; return; }
      this.raf = requestAnimationFrame(n => this.tick(n));
    }
  }

  // ---- sound (WebAudio blips; unlocked on first input) + rumble ----
  let ac = null, muted = false;
  const unlock = () => { if (!ac) try { ac = new AudioContext(); } catch { } };
  addEventListener('pointerdown', unlock, { once: true }); addEventListener('keydown', unlock, { once: true });
  const SFX = {
    move: [[880, .03, 'square', .025]], ok: [[988, .05, 'square', .05], [1319, .09, 'square', .05]],
    back: [[660, .05, 'square', .04], [440, .08, 'square', .04]], deny: [[140, .08, 'sawtooth', .06], [110, .1, 'sawtooth', .06]],
    tick: [[1400, .025, 'triangle', .04]], flip: [[600, .03, 'triangle', .05], [900, .03, 'triangle', .05]],
    count: [[1760, .015, 'square', .02]], fanfare: [[784, .08, 'square', .05], [988, .08, 'square', .05], [1175, .08, 'square', .05], [1568, .22, 'square', .05]],
    place: [[520, .04, 'square', .05], [780, .05, 'square', .04]], del: [[300, .03, 'noise', .07], [200, .06, 'noise', .05]],
    dock: [[180, .06, 'triangle', .09]], like: [[1047, .05, 'square', .05], [1568, .12, 'square', .05]], pop: [[700, .04, 'triangle', .06]],
  };
  const RUMBLE = { ok: [.15, 30], deny: [.35, 80], flip: [.1, 20], fanfare: [.5, 120], place: [.1, 15], del: [.2, 30], dock: [.2, 40], like: [.3, 60] };
  function sfx(name, pitch = 1) {
    const pad = navigator.getGamepads?.()[0], r = RUMBLE[name];
    if (pad && r && pad.vibrationActuator) pad.vibrationActuator.playEffect('dual-rumble', { duration: r[1], weakMagnitude: r[0], strongMagnitude: r[0] / 2 }).catch(() => {});
    if (!ac || muted) return;
    let t = ac.currentTime;
    for (const [f, d, type, vol] of SFX[name] || []) {
      const g = ac.createGain(); g.gain.setValueAtTime(vol, t); g.gain.exponentialRampToValueAtTime(.0001, t + d);
      let src;
      if (type === 'noise') { const b = ac.createBuffer(1, ac.sampleRate * d, ac.sampleRate), ch = b.getChannelData(0); for (let i = 0; i < ch.length; i++) ch[i] = Math.random() * 2 - 1; src = ac.createBufferSource(); src.buffer = b; }
      else { src = ac.createOscillator(); src.type = type; src.frequency.value = f * pitch; }
      src.connect(g).connect(ac.destination); src.start(t); src.stop(t + d + .02); t += d * .9;
    }
  }

  // ---- press squash + spring release, hover lift (any .press element) ----
  function wirePress(el) {
    if (el._press) return; el._press = 1;
    el.addEventListener('pointerdown', () => { if (reduce) return; el.animate([{ transform: getComputedStyle(el).transform === 'none' ? 'none' : getComputedStyle(el).transform }, { transform: 'scale(1.06, .90)' }], { duration: 70, easing: 'cubic-bezier(.2,0,0,1)', fill: 'forwards' }); });
    const up = () => { if (reduce) return; el.getAnimations().forEach(a => a.cancel()); el.animate([{ transform: 'scale(1.06,.90)' }, { transform: 'scale(.96,1.05)', offset: .35 }, { transform: 'scale(1.02,.99)', offset: .7 }, { transform: 'none' }], { duration: 380, easing: 'ease-out' }); };
    el.addEventListener('pointerup', up); el.addEventListener('pointerleave', () => el.getAnimations().forEach(a => a.cancel()));
    el.addEventListener('click', () => sfx(el.dataset.sfx || 'ok'));
  }

  // ---- gliding selection rim: one rim element that springs to whatever is focused ----
  function glider(root = document.querySelector('.stage')) {
    const rim = document.createElement('div'); rim.className = 'glide-rim'; root.appendChild(rim);
    const sx = new Spring(0, 'snappy', v => rim.style.left = v + 'px'), sy = new Spring(0, 'snappy', v => rim.style.top = v + 'px');
    const sw = new Spring(0, 'snappy', v => rim.style.width = v + 'px'), sh = new Spring(0, 'snappy', v => rim.style.height = v + 'px');
    let first = true;
    return function to(el, quiet) {
      if (!el) return; const r = el.getBoundingClientRect(), b = root.getBoundingClientRect(), s = root.offsetWidth / b.width || 1;
      const x = (r.left - b.left) * s - 9, y = (r.top - b.top) * s - 9, w = r.width * s + 18, h = r.height * s + 18;
      if (first) { sx.snap(x); sy.snap(y); sw.snap(w); sh.snap(h); first = false; } else { sx.set(x); sy.set(y); sw.set(w); sh.set(h); if (!quiet) sfx('move'); }
      rim.style.borderRadius = getComputedStyle(el).borderRadius;
    };
  }

  // ---- staggered pop-in ----
  function popIn(els, step = 40, from = .6) {
    [...els].forEach((el, i) => {
      if (reduce) return;
      el.animate([{ transform: `scale(${from})`, opacity: 0 }, { transform: 'scale(1)', opacity: 1 }],
        { duration: 380, delay: Math.min(i, 9) * step, easing: 'cubic-bezier(.34,1.56,.64,1)', fill: 'backwards' });
      setTimeout(() => sfx('tick', 1 + i * .06), Math.min(i, 9) * step);
    });
  }

  // ---- count-up ----
  function countUp(el, to, ms, fmt = n => n.toLocaleString('en-US')) {
    ms = ms || Math.min(1400, 600 + 160 * Math.log10(Math.max(10, to)));
    if (reduce) { el.textContent = fmt(to); return Promise.resolve(); }
    return new Promise(done => { const t0 = performance.now(); let n = 0;
      const step = now => { const p = Math.min(1, (now - t0) / ms), e = 1 - Math.pow(1 - p, 3);
        el.textContent = fmt(Math.round(to * e)); if (++n % 3 === 0 && p < 1) sfx('count');
        if (p < 1) requestAnimationFrame(step); else { sfx('ok'); done(); } };
      requestAnimationFrame(step); });
  }

  // ---- burst (12 rays + scale pop) and confetti ----
  function burst(el, color = '#FFE38A') {
    if (reduce) return; const host = el.parentElement, b = document.createElement('div'); b.className = 'burst';
    b.style.left = el.offsetLeft + el.offsetWidth / 2 + 'px'; b.style.top = el.offsetTop + el.offsetHeight / 2 + 'px';
    for (let i = 0; i < 12; i++) { const r = document.createElement('i'); r.style.setProperty('--a', i * 30 + 'deg'); r.style.background = color; b.appendChild(r); }
    host.appendChild(b); setTimeout(() => b.remove(), 600);
    el.animate([{ transform: 'scale(0)' }, { transform: 'scale(1.25)', offset: .55 }, { transform: 'scale(1)' }], { duration: 420, easing: 'ease-out' });
  }
  function confetti(root = document.querySelector('.stage'), n = 60, x0 = .5, y0 = .3) {
    if (reduce) return; const cv = document.createElement('canvas'); cv.width = root.offsetWidth; cv.height = root.offsetHeight; cv.className = 'confetti'; root.appendChild(cv);
    const g = cv.getContext('2d'), cols = ['#E8242C', '#F2A81D', '#58B848', '#2D9CDB', '#D23CA8', '#fff'];
    const P = Array.from({ length: n }, () => ({ x: cv.width * x0, y: cv.height * y0, vx: (Math.random() - .5) * 1400, vy: -Math.random() * 1100 - 300, r: Math.random() * 6, vr: (Math.random() - .5) * 18, c: cols[Math.random() * 6 | 0], w: 9 + Math.random() * 9 }));
    const t0 = performance.now(); let last = t0;
    const step = now => { const dt = Math.min(.05, (now - last) / 1000); last = now; const age = (now - t0) / 1000; g.clearRect(0, 0, cv.width, cv.height);
      for (const p of P) { p.vy += 2700 * dt; p.vx *= 1 - .6 * dt; p.vy *= 1 - .6 * dt; p.x += p.vx * dt; p.y += p.vy * dt; p.r += p.vr * dt;
        g.save(); g.globalAlpha = Math.max(0, Math.min(1, (1.8 - age) / .4)); g.translate(p.x, p.y); g.rotate(p.r); g.scale(1, Math.cos(p.r * 2)); g.fillStyle = p.c; g.fillRect(-p.w / 2, -4, p.w, 8); g.restore(); }
      if (age < 1.8) requestAnimationFrame(step); else cv.remove(); };
    requestAnimationFrame(step);
  }

  // ---- screen transitions: rise in on load; fade + scale out on internal links ----
  function screenIn() { const s = document.querySelector('.stage'); if (!s || reduce) return;
    s.animate([{ opacity: 0, transform: 'translateY(24px) scale(.99)' }, { opacity: 1, transform: 'none' }], { duration: 360, easing: 'cubic-bezier(.2,0,0,1)' }); }
  document.addEventListener('click', e => { const a = e.target.closest('a[href$=".html"]'); if (!a || reduce || e.ctrlKey) return;
    e.preventDefault(); sfx('ok'); const s = document.querySelector('.stage') || document.body;
    s.animate([{ opacity: 1 }, { opacity: 0, transform: 'scale(.98)' }], { duration: 160, easing: 'cubic-bezier(.3,0,1,1)', fill: 'forwards' }).onfinish = () => location.href = a.href; });

  window.juice = { Spring, sfx, wirePress, glider, popIn, countUp, burst, confetti, reduce, mute: m => muted = m };
  addEventListener('DOMContentLoaded', () => { screenIn(); document.querySelectorAll('.ibtn,.btn,.tile,.press').forEach(wirePress); });
})();

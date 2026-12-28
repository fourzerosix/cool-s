// Runs cool-s.wasm (src/cool-s.c, compiled) and paints its character grid on a canvas.
'use strict';
{
  const $ = (id) => document.getElementById(id);
  const canvas = $('term'), box = canvas.closest('.crt'), note = $('term-note'), ctx = canvas.getContext('2d', { alpha: false });
  const NOBG = 0xff000000, BG = 0xff100b0b;            // canvas pixels are ABGR
  const calm = matchMedia('(prefers-reduced-motion: reduce)').matches;
  let c, mem, cols, rows, k, cw, ch, img, out, prev, masks = new Map(), on = true, visible = true, last = 0, playing = !calm, spec = '';

  const str = (p) => { const m = new Uint8Array(mem.buffer, p); return new TextDecoder().decode(m.subarray(0, m.indexOf(0))); };
  const list = (what) => Array.from({ length: c.cs_get(3 + what) }, (_, i) => str(c.cs_name(what, i)));
  const swap = (v) => 0xff000000 | (v & 255) << 16 | v & 0xff00 | v >> 16 & 255;

  function mask(code) {                                // coverage of one glyph, 0..255 per pixel
    let m = masks.get(code);
    if (m) return m;
    m = new Uint8Array(cw * ch);
    if (code >= 0x2800 && code < 0x2900) {
      [[0, 0], [0, 1], [0, 2], [1, 0], [1, 1], [1, 2], [0, 3], [1, 3]].forEach(([x, y], bit) => {
        if (!((code - 0x2800) >> bit & 1)) return;
        const s = cw / 2, cx = (x + .5) * s, cy = (y + .5) * s, r = s * .45;
        for (let py = y * s; py < (y + 1) * s; py++) for (let px = x * s; px < (x + 1) * s; px++)
          m[py * cw + px] = 255 * Math.max(0, Math.min(1, r - Math.hypot(px + .5 - cx, py + .5 - cy) + .5));
      });
    } else if (code === 0x2580 || code === 0x2584) m.fill(255, code === 0x2580 ? 0 : cw * ch / 2, code === 0x2580 ? cw * ch / 2 : cw * ch);
    else {
      const o = new OffscreenCanvas(cw, ch), g = o.getContext('2d');
      g.font = `${ch * .82}px ui-monospace, Menlo, Consolas, "DejaVu Sans Mono", monospace`;
      g.textBaseline = 'middle'; g.textAlign = 'center'; g.fillStyle = '#fff';
      g.fillText(String.fromCodePoint(code), cw / 2, ch * .53);
      const d = g.getImageData(0, 0, cw, ch).data;
      for (let i = 0; i < m.length; i++) m[i] = d[i * 4 + 3];
    }
    masks.set(code, m);
    return m;
  }

  function size() {
    const w = canvas.clientWidth || 800, nk = devicePixelRatio > 1 ? 2 : 1;
    const nc = Math.max(38, Math.min(118, Math.round(w / 8.4))), nr = Math.round(nc * (nc < 60 ? .46 : .285));
    if (nc === cols && nr === rows && nk === k) return;
    if (nk !== k) masks = new Map();
    cols = nc; rows = nr; k = nk; cw = 8 * k; ch = 16 * k;
    canvas.width = cols * cw; canvas.height = rows * ch;
    img = ctx.createImageData(canvas.width, canvas.height);
    out = new Uint32Array(img.data.buffer); out.fill(BG);
    prev = new Uint32Array(cols * rows * 3).fill(1);
    c.cs_resize(cols, rows);
  }

  function paint() {
    const cells = new Uint32Array(mem.buffer, c.cs_cells(), cols * rows * 3), stride = cols * cw;
    let y0 = rows, y1 = -1;
    for (let i = 0, j = 0; i < cols * rows; i++, j += 3) {
      const code = cells[j], fg = cells[j + 1], bg = cells[j + 2];
      if (prev[j] === code && prev[j + 1] === fg && prev[j + 2] === bg) continue;
      prev[j] = code; prev[j + 1] = fg; prev[j + 2] = bg;
      const y = i / cols | 0, at = y * ch * stride + (i % cols) * cw, back = bg === NOBG ? BG : swap(bg);
      if (y < y0) y0 = y; if (y > y1) y1 = y;
      if (code === 32) { for (let r = 0; r < ch; r++) out.fill(back, at + r * stride, at + r * stride + cw); continue; }
      const m = mask(code), f = swap(fg), fr = f & 255, fgn = f >> 8 & 255, fb = f >> 16 & 255, br = back & 255, bgn = back >> 8 & 255, bb = back >> 16 & 255;
      for (let r = 0, q = 0; r < ch; r++) for (let x = 0, o = at + r * stride; x < cw; x++, q++, o++) {
        const a = m[q];
        out[o] = a === 0 ? back : a === 255 ? f
          : 0xff000000 | (bb + (fb - bb) * a / 255) << 16 | (bgn + (fgn - bgn) * a / 255) << 8 | (br + (fr - br) * a / 255);
      }
    }
    if (y1 >= 0) ctx.putImageData(img, 0, 0, 0, y0 * ch, canvas.width, (y1 - y0 + 1) * ch);
  }

  let names, themes, styles, wanted = 0;
  function sync() {                                    // the page follows the program, not the other way around
    const fx = c.cs_get(0), th = c.cs_get(1), st = c.cs_get(2), now = `${fx} ${th} ${st} ${wanted}`;
    if (now === spec) return;
    spec = now;
    const f = fx < 0 ? wanted : fx;
    for (const [id, i] of [['fx', f], ['themes', th]]) [...$(id).children].forEach((b, n) => b.setAttribute('aria-pressed', n === i));
    $('cmd').textContent = 'cool-s' + (f ? ` --fx ${names[f]}` : '') + (th ? ` --theme ${themes[th]}` : '') + (st ? ` --style ${styles[st]}` : '');
    $('fx-desc').textContent = `${names[f]}: ${str(c.cs_name(3, f))}`;
  }

  function frame(t) {
    requestAnimationFrame(frame);
    if (!on || !visible || !playing || t - last < 28) return;
    c.cs_frame(Math.min(.1, (t - last) / 1000)); last = t;
    paint(); sync();
  }

  function go() { playing = true; note.hidden = true; if (!on) power(true); }
  function power(v) { on = v; box.classList.toggle('off', !v); $('b-power').setAttribute('aria-pressed', v); }
  function play(i, intro) { go(); wanted = i; shuffle(false); c.cs_play(i, intro ? 1 : 0); }
  function shuffle(v) { $('b-show').setAttribute('aria-pressed', v); if (v) { go(); c.cs_show(); } }

  function wire() {
    names = list(0); themes = list(1); styles = list(2);
    names.forEach((n, i) => { const b = document.createElement('button'); b.type = 'button'; b.textContent = n; b.onclick = () => play(i); $('fx').append(b); });
    themes.forEach((n, i) => {
      const b = document.createElement('button'), bar = document.createElement('i');
      const s = Array.from({ length: 7 }, (_, j) => '#' + c.cs_theme_color(i, j).toString(16).padStart(6, '0'));
      bar.style.background = `linear-gradient(90deg, ${s.map((x, j) => `${x} ${j * 100 / 7}% ${(j + 1) * 100 / 7}%`)})`;
      b.type = 'button'; b.append(bar, n); b.onclick = () => { go(); c.cs_theme(i); }; $('themes').append(b);
    });
    $('b-draw').onclick = () => play(wanted, true);
    $('b-next').onclick = () => play((Math.max(0, c.cs_get(0)) + 1) % names.length);
    $('b-style').onclick = () => { go(); c.cs_style((c.cs_get(2) + 1) % styles.length); };
    $('b-show').onclick = (e) => shuffle(e.currentTarget.getAttribute('aria-pressed') !== 'true');
    $('b-boom').onclick = () => play(names.indexOf('oppenheimer'));
    $('b-power').onclick = () => { if (on) power(false); else { power(true); play(wanted, true); } };

    const at = (e, down) => { const r = canvas.getBoundingClientRect(); c.cs_pointer((e.clientX - r.left) / r.width * cols, (e.clientY - r.top) / r.height * rows, down); };
    canvas.addEventListener('pointerdown', (e) => { go(); at(e, 1); });
    canvas.addEventListener('pointermove', (e) => at(e, e.buttons & 1));
    for (const x of ['pointerup', 'pointerleave', 'pointercancel']) canvas.addEventListener(x, (e) => at(e, 0));
    canvas.addEventListener('keydown', (e) => {
      if (e.ctrlKey || e.metaKey || e.altKey) return;
      const code = { ArrowRight: 1001, ArrowLeft: 1000, Enter: 13 }[e.key] || (e.key.length === 1 ? e.key.charCodeAt(0) : 0);
      if (!code) return;
      e.preventDefault(); go(); shuffle(false);
      if (!c.cs_key(code)) power(false);
    });
    new ResizeObserver(size).observe(canvas);
    new IntersectionObserver((e) => { visible = e[0].isIntersecting; }).observe(canvas);
  }

  async function boot() {
    let bytes;
    if (self.COOL_S_WASM) bytes = Uint8Array.from(atob(self.COOL_S_WASM), (x) => x.charCodeAt(0));
    else { const r = await fetch('cool-s.wasm'); if (!r.ok) throw new Error(r.status); bytes = await r.arrayBuffer(); }
    c = (await WebAssembly.instantiate(bytes, {})).instance.exports;
    mem = c.memory; c._initialize();
    c.cs_boot(100, 33, crypto.getRandomValues(new Uint32Array(1))[0]);
    size(); wire();
    if (calm) {                                        // show a finished S and wait to be asked
      c.cs_play(0, 0); for (let i = 0; i < 40; i++) c.cs_frame(.05); paint(); sync();
    }
    requestAnimationFrame((t) => { last = t; frame(t); });
  }
  boot().catch(() => {
    note.hidden = false;
    note.textContent = 'This browser could not start the demo (it needs WebAssembly). Everything below still works.';
  });

  document.addEventListener('click', async (e) => {
    const b = e.target.closest('[data-copy]');
    if (!b) return;
    try { await navigator.clipboard.writeText(document.querySelector(b.dataset.copy).textContent); b.textContent = 'Copied'; }
    catch { getSelection().selectAllChildren(document.querySelector(b.dataset.copy)); b.textContent = 'Selected'; }
    setTimeout(() => { b.textContent = 'Copy'; }, 1500);
  });
  let turns = 0;
  $('turn').onclick = () => {
    $('turn').firstElementChild.style.transform = `rotate(${++turns * 180}deg)`;
    $('turn-say').textContent = ['', "See? Same S.", 'Still the same S.', "You're going to be here a while."][Math.min(3, turns)];
  };
}

// "Now you do it": connect the dots, get a grade.
'use strict';
{
  const $ = (id) => document.getElementById(id), pad = $('pad'), NS = 'http://www.w3.org/2000/svg';
  const SEGS = [[0, 2, 0, 4, 0], [2, 2, 2, 4, 0], [4, 2, 4, 4, 0], [0, 6, 0, 8, 1], [2, 6, 2, 8, 1], [4, 6, 4, 8, 1], [0, 4, 2, 6, 2], [2, 4, 4, 6, 2],
    [0, 2, 2, 0, 3], [4, 2, 2, 0, 3], [0, 8, 2, 10, 4], [4, 8, 2, 10, 4], [0, 6, 1, 5, 5], [4, 4, 3, 5, 6]];
  const STEPS = ['Three short vertical lines, evenly spaced', 'Three more right below, with a gap', 'Top left to bottom middle, top middle to bottom right',
    'Pointy hat', 'Pointy chin', 'Close up the left, stopping at the diagonal', 'Close up the right, same deal'];
  const PTS = [...new Map(SEGS.flatMap(([a, b, c, d]) => [[a, b], [c, d]]).map((p) => [p.join(), p])).values()];
  const REACH = .42;
  let done, path, el, from, start, misses, helped, wobble, raf;

  const make = (tag, attrs, parent) => { const n = document.createElementNS(NS, tag); for (const a in attrs) n.setAttribute(a, attrs[a]); parent.append(n); return n; };
  const near = ([x, y]) => PTS.find(([a, b]) => Math.hypot(a - x, b - y) < REACH);
  const seg = (a, b) => SEGS.findIndex((s) => [a, b].join() === s.slice(0, 4).join() || [b, a].join() === s.slice(0, 4).join());
  const d = (pts) => 'M' + pts.map((p) => p.map((v) => v.toFixed(3)).join(' ')).join('L');
  const say = (t) => { $('d-say').textContent = t; };
  const where = (e) => { const p = new DOMPoint(e.clientX, e.clientY).matrixTransform(pad.getScreenCTM().inverse()); return [p.x, p.y]; };

  function status() {
    const now = STEPS.findIndex((_, i) => SEGS.some((s, j) => s[4] === i && !done.has(j)));
    [...$('steps').children].forEach((li, i) => { li.className = i === now ? 'now' : SEGS.every((s, j) => s[4] !== i || done.has(j)) ? 'done' : ''; });
    [...$('pts').children].forEach((n, i) => n.classList.toggle('next', SEGS.some((s, j) => s[4] === now && !done.has(j) && [s.slice(0, 2).join(), s.slice(2, 4).join()].includes(PTS[i].join()))));
  }
  function reset() {
    cancelAnimationFrame(raf);
    done = new Set(); path = el = from = start = null; misses = helped = wobble = 0;
    for (const id of ['ghost', 'ink', 'grade']) $(id).replaceChildren();
    $('d-save').hidden = true; $('d-help').disabled = false;
    status();
  }
  function accept(i, pts) {
    done.add(i);
    const [ax, ay, bx, by] = SEGS[i], l = Math.hypot(bx - ax, by - ay);
    const off = pts.map(([x, y]) => Math.abs((bx - ax) * (ay - y) - (ax - x) * (by - ay)) / l);
    wobble += Math.sqrt(off.reduce((s, v) => s + v * v, 0) / off.length);
    make('path', { d: d(pts) }, $('ink'));
    status();
    if (done.size === 14) finish();
  }
  function finish() {
    const secs = (performance.now() - start) / 1000, score = Math.max(0, 100 - wobble / 14 * 260 - misses * 4 - helped * 6);
    const [g, line] = helped === 14 ? ['?', 'You watched the whole thing. That counts as learning.']
      : score >= 94 ? ['A+', 'Suspiciously good. Where did you learn this?'] : score >= 86 ? ['A', 'The back of your notebook would be proud.']
      : score >= 76 ? ['B', 'A little wobbly, but it has soul.'] : score >= 62 ? ['C', 'Drawn on the bus, clearly.'] : score >= 45 ? ['D', 'See me after class.'] : ['F', 'F as in finished. Nobody forgets their first.'];
    make('text', { x: 4.75, y: .75 }, $('grade')).textContent = g;
    make('path', { d: 'M5.5.1C5.4-1.1 3.9-1 3.9.2 3.9 1.3 5.6 1.4 5.55.0' }, $('grade'));
    for (const t of ['M2 8V6L0 4V2L2 0L4 2V4L3 5', 'M2 2V4L4 6V8L2 10L0 8V6L1 5']) make('path', { d: t, class: 'lit', pathLength: 1 }, $('ink'));
    let best = null;
    try { best = +localStorage.getItem('cool-s-best') || null; if (!helped && (!best || secs < best)) localStorage.setItem('cool-s-best', secs.toFixed(1)); } catch { /* private mode */ }
    say(`${line} ${secs.toFixed(1)} seconds${misses ? `, ${misses} stray line${misses > 1 ? 's' : ''}` : ''}.${helped ? '' : best && best <= secs ? ` Your best is ${best}.` : best ? ' New personal best.' : ''}`);
    $('d-save').hidden = !!self.COOL_S_NO_SAVE; $('d-help').disabled = true;
  }

  pad.addEventListener('pointerdown', (e) => {
    if (done.size === 14 || path) return;
    const p = where(e);
    e.preventDefault(); pad.setPointerCapture(e.pointerId);
    start ??= performance.now();
    from = near(p); path = [from || p]; el = make('path', { d: d([p, p]) }, $('ink'));
    path.hits = 0;
  });
  pad.addEventListener('pointermove', (e) => {
    if (!path) return;
    for (const ev of e.getCoalescedEvents?.() ?? [e]) {
      const p = where(ev);                             // no ink inside a dot, it only makes kinks
      if (!from || path.length > 1 || Math.hypot(p[0] - from[0], p[1] - from[1]) > REACH) path.push(p);
    }
    const hit = near(path.at(-1));
    if (hit && hit !== from) {
      const i = from ? seg(from, hit) : -1;
      const mid = from && SEGS.some(([a, b, c, f]) => ((a === from[0] && b === from[1]) || (c === from[0] && f === from[1])) && (a + c) / 2 === hit[0] && (b + f) / 2 === hit[1]);
      if (i >= 0 || !from) {
        while (path.length > 1 && Math.hypot(path.at(-1)[0] - hit[0], path.at(-1)[1] - hit[1]) < REACH) path.pop();
        path.push(hit);
        const pts = path; pts.hits++;
        path = [hit]; path.hits = pts.hits; from = hit;
        if (i >= 0 && !done.has(i)) accept(i, pts);
        if (done.size === 14) { path = null; el.remove(); return; }
      } else if (!mid) { /* off the map: keep drawing, judged when the pen lifts */ }
    }
    el.setAttribute('d', d(path.length > 1 ? path : [path[0], path[0]]));
  });
  const up = () => {
    if (!path) return;
    const len = path.reduce((s, p, i) => i ? s + Math.hypot(p[0] - path[i - 1][0], p[1] - path[i - 1][1]) : 0, 0), n = el;
    if (len > (path.hits ? 1.5 : .7)) {
      misses++; n.classList.add('bad'); setTimeout(() => n.remove(), 900);
      say(['Not a line in the S. Erased, nobody saw.', 'Nope. Red dots are a good place to go next.', 'Freestyle is a different class.'][misses % 3]);
    } else n.remove();
    path = null;
  };
  pad.addEventListener('pointerup', up); pad.addEventListener('pointercancel', up);

  $('d-help').onclick = () => {
    const i = SEGS.findIndex((_, j) => !done.has(j));
    if (i < 0) return;
    start ??= performance.now(); helped++;
    const [ax, ay, bx, by] = SEGS[i];
    accept(i, Array.from({ length: 9 }, (_, t) => [ax + (bx - ax) * t / 8, ay + (by - ay) * t / 8]));
  };
  $('d-clear').onclick = () => { reset(); say('Clean sheet. The clock starts when your pen touches the paper.'); };
  $('d-save').onclick = () => {
    const tone = (v) => { const n = document.createElement('i'); n.style.color = `var(${v})`; document.body.append(n); const x = getComputedStyle(n).color; n.remove(); return x; };
    const cv = document.createElement('canvas'), s = 100, g = cv.getContext('2d');
    cv.width = 720; cv.height = 1240;
    g.fillStyle = tone('--paper'); g.fillRect(0, 0, 720, 1240);
    g.fillStyle = tone('--rule'); for (let y = 60; y < 1240; y += 50) g.fillRect(0, y, 720, 2);
    g.setTransform(s, 0, 0, s, 130, 130); g.lineCap = g.lineJoin = 'round'; g.lineWidth = .15; g.strokeStyle = tone('--pen');
    for (const p of $('ink').querySelectorAll('path:not(.lit):not(.bad)')) g.stroke(new Path2D(p.getAttribute('d')));
    g.lineWidth = .09; g.strokeStyle = g.fillStyle = tone('--red'); g.stroke(new Path2D($('grade').querySelector('path').getAttribute('d')));
    g.font = '1.9px "Reenie Beanie", cursive'; g.textAlign = 'center'; g.fillText($('grade').textContent, 4.75, .75);
    const a = document.createElement('a'); a.download = 'my-cool-s.png'; a.href = cv.toDataURL(); a.click();
  };

  STEPS.forEach((t) => { const li = document.createElement('li'); li.textContent = t; $('steps').append(li); });
  PTS.forEach(([x, y]) => make('circle', { cx: x, cy: y, r: .13 }, $('pts')));
  reset();
}

// Measures the site's panel in headless Chromium and writes plugin/src/layout.json: where every
// box, section name, knob, switch, key, label, slider, read-out and step bar sits, in panel
// pixels, exactly as the site's 3D view (view3d.js) takes them from the 2D layout.  The plugin's
// native panel (src/Panel.cpp) is drawn from this file, so it stays the site's panel.
// Run it when the page's layout changes:
//   node plugin/web/build.js && node plugin/tools/layout.js
const { chromium } = require('playwright'), http = require('http'), fs = require('fs'), path = require('path');
const dist = path.join(__dirname, '../web/dist');
const MIME = { '.html': 'text/html', '.js': 'text/javascript', '.json': 'application/json', '.css': 'text/css', '.woff2': 'font/woff2', '.png': 'image/png', '.svg': 'image/svg+xml' };
const srv = http.createServer((q, r) => { const u = decodeURIComponent(q.url.split('?')[0]); const f = path.join(dist, u === '/' ? 'index.html' : u);
  if (!f.startsWith(dist) || !fs.existsSync(f)) { r.writeHead(404); r.end(); return; } r.writeHead(200, { 'content-type': MIME[path.extname(f)] || 'application/octet-stream' }); r.end(fs.readFileSync(f)); });
(async () => {
  await new Promise((r) => srv.listen(0, r)); const port = srv.address().port;
  const b = await chromium.launch({ args: ['--use-gl=swiftshader', '--enable-unsafe-swiftshader'] });
  const pg = await b.newPage({ viewport: { width: 1440, height: 900 } });
  const errs = []; pg.on('pageerror', (e) => errs.push(String(e)));
  await pg.addInitScript(() => {
    window.__JUCE__ = { backend: { addEventListener: () => {}, emitEvent: () => {} } };
  });
  await pg.goto(`http://localhost:${port}/`);
  await pg.waitForFunction(() => window.filth3d && window.filth3d.ready, null, { timeout: 30000 });
  await pg.waitForTimeout(500);
  const L = await pg.evaluate(() => {
    const A = window.filthApp, panel = document.getElementById('panel'), low = document.getElementById('low');
    const rel = (el, root) => { const r = el.getBoundingClientRect(), R = root.getBoundingClientRect(), k = R.width / root.offsetWidth || 1;
      const o = { x: (r.left - R.left) / k, y: (r.top - R.top) / k, w: r.width / k, h: r.height / k }; for (const i in o) o[i] = Math.round(o[i] * 100) / 100; return o; };
    const fs = (el) => parseFloat(getComputedStyle(el).fontSize) || 12;
    const linesOf = (el) => el ? el.innerHTML.split(/<br\s*\/?>/i).map((t) => { const d = document.createElement('div'); d.innerHTML = t; return d.textContent.trim(); }) : [];
    const shown = (el) => !!el.getClientRects().length;
    const boxes = (root) => [...root.querySelectorAll('.box')].map((b) => rel(b, root));
    const names = (root) => [...root.querySelectorAll('.box h2')].map((h) => Object.assign(rel(h, root), { t: h.textContent, fs: fs(h) }));
    const upper = { boxes: boxes(panel), names: names(panel), ctls: [], keys: [] };
    for (const c of A.S) {
      if (!c.el || !panel.contains(c.el)) continue;
      const o = { id: c.id, kind: c.kind, def: c.def, scale: c.scale || null };
      const lab = c.el.querySelector('.lab');
      if (lab && lab.textContent.trim()) o.lab = Object.assign(rel(lab, panel), { fs: fs(lab), lines: linesOf(lab), cell: rel(c.el, panel).w - 4 });
      if (c.kind === 'knob' || c.kind === 'sel') { const s = rel(c.el.querySelector('svg'), panel); o.cx = s.x + s.w / 2; o.cy = s.y + 40; }
      if (c.kind === 'sel') { o.opts = c.opts.map((x) => x.t ? { t: x.t } : { i: x.i }); o.span = c.span || 0; }
      if (c.kind === 'sw') {
        o.inv = !!c.inv;
        o.words = [...c.el.querySelectorAll('.t')].map((t) => Object.assign(rel(t, panel), { t: t.textContent, fs: fs(t) }));
        o.slot = rel(c.el.querySelector('.slot'), panel); o.hitW = c.el.offsetWidth - 10;
      }
      upper.ctls.push(o);
    }
    for (const el of panel.querySelectorAll('.ledc')) {
      const lab = el.querySelector('.lab');
      upper.led = { lab: Object.assign(rel(lab, panel), { t: lab.textContent, fs: fs(lab) }), led: rel(el.querySelector('.led'), panel) };
    }
    const resp = panel.querySelector('.resp'); if (resp) upper.resp = rel(resp, panel);
    upper.ttl = rel(panel.querySelector('.ttl'), panel);
    for (const el of panel.querySelectorAll('button')) {
      if (!shown(el)) continue;
      const k = A.S.find((c) => c.id && el.closest('.box') && false);
      upper.keys.push(Object.assign(rel(el, panel), { t: el.textContent, fs: fs(el), label: el.getAttribute('aria-label') }));
    }
    // the lower panel
    const lane = (el) => { const l = el.closest('.sq-lane'); if (!l) return null; const b = l.querySelector('button'); return b ? [...b.classList].find((x) => x.startsWith('sq-')) : null; };
    const dim = (el) => !!el.closest('#seqpanel .dim');
    const lower = { boxes: boxes(low), names: names(low), texts: [], buttons: [], mknobs: [], ranges: [], selects: [] };
    for (const e of low.querySelectorAll('.f > span, .val, .pre-name')) {
      if (!shown(e)) continue;
      const r = rel(e, low), cls = [...e.classList].find((x) => x.startsWith('sq-')) || e.id || null;
      const kind = e.classList.contains('pre-name') ? 'pre' : e.classList.contains('val') ? 'val' : 'span';
      const o = Object.assign(r, { kind, cls, t: e.textContent.replace(/\u00a0/g, ' ').trim(), fs: fs(e), dim: dim(e), lane: lane(e) });
      if (kind === 'val' && e.style.textAlign === 'left') o.left = true;
      if (kind === 'pre') o.bfs = fs(e.querySelector('b'));
      lower.texts.push(o);
    }
    for (const el of low.querySelectorAll('button')) {
      if (el.closest('[hidden]') || !shown(el)) continue;
      const r = rel(el, low); if (!r.w) continue;
      const d = el.dataset, act = el.id || (d.a ? 'a:' + d.a : d.k ? 'k:' + d.k : d.note ? 'note:' + d.note : [...el.classList].find((x) => x.startsWith('sq-')) || '');
      lower.buttons.push(Object.assign(r, { t: el.textContent, fs: fs(el), act, sym: el.classList.contains('sym'), dim: dim(el), lane: lane(el) }));
    }
    for (const m of low.querySelectorAll('.mknob')) if (shown(m)) lower.mknobs.push(Object.assign(rel(m, low), { m: m.dataset.m, dim: dim(m), lane: lane(m) }));
    for (const e of low.querySelectorAll('input[type=range]')) if (shown(e)) lower.ranges.push(Object.assign(rel(e, low), { cls: [...e.classList].find((x) => x.startsWith('sq-')), vert: e.classList.contains('vert'), min: +e.min, max: +e.max, dim: dim(e), lane: lane(e) }));
    for (const e of low.querySelectorAll('select')) if (shown(e)) lower.selects.push(Object.assign(rel(e, low), { cls: [...e.classList].find((x) => x.startsWith('sq-')), fs: fs(e) }));
    const g = low.querySelector('.sq-grid');
    lower.grid = Object.assign(rel(g, low), { bars: [...g.children].map((b) => rel(b, low)) });
    // the knob list in MODULATE: its groups and names, in order
    lower.knobList = [...low.querySelectorAll('.sq-knob optgroup')].map((og) => ({ label: og.label, ids: [...og.querySelectorAll('option')].map((o) => [o.value, o.dataset.n]) }));
    return { UW: panel.offsetWidth, UH: panel.offsetHeight, LH: low.offsetHeight, version: A.VERSION, upper, lower };
  });
  await b.close(); srv.close();
  if (errs.length) { console.error('page errors:', errs); process.exit(1); }
  const out = path.join(__dirname, '../src/layout.json');
  fs.writeFileSync(out, JSON.stringify(L, null, 1) + '\n');
  console.log(`layout: ${L.UW} x ${L.UH} + ${L.LH}, ${L.upper.ctls.length} controls, ${L.upper.keys.length} keys, ${L.lower.buttons.length} buttons, ${L.lower.texts.length} texts -> ${out}`);
})();

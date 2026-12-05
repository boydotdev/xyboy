<script>
'use strict';
// ---------- page ----------
const clock = new Clock();
const p = P;
const ctl = {};
let inspect = '';
const cbox = document.getElementById('controls');
KEYS.forEach((k, i) => {
  const d = document.createElement('div'); d.className = 'control' + (i == 4 ? ' alt' : ''); d.id = 'k-' + k;
  d.innerHTML = `<div class="control-head"><label for="c-${k}">${LABEL[k]}${ALT.has(k) ? '*' : ''}</label><output></output><button title="Inspect: sweep ${LABEL[k]} and highlight what it moves">◇</button></div><input id="c-${k}" type="range" min="0" max="1" step="0.001">`;
  cbox.append(d);
  const inp = d.querySelector('input'), out = d.querySelector('output');
  ctl[k] = {set(v) { inp.value = v; out.textContent = fmt[k](v); }};
  inp.addEventListener('input', () => { p[k] = +inp.value; out.textContent = fmt[k](p[k]); if (clock.sweep == k) setSweep(''); touched(k); });
  d.querySelector('button').onclick = () => setInspect(inspect == k ? '' : k);
});
function touched(k) { if (ALT.has(k)) clock.altUntil = clock.t + 2; else clock.altUntil = -9; }
const syncControls = () => { for (const k in ctl) ctl[k].set(p[k]); };
syncControls();
const presetSel = document.getElementById('preset');
presetSel.innerHTML = Object.keys(PRESETS).map(n => `<option value="${n}">Preset: ${n}${n == 'Viper Sub' ? ' (default)' : ''}</option>`).join('');
presetSel.onchange = e => { Object.assign(p, PRESETS[e.target.value]); syncControls(); };
const sweepSel = document.getElementById('sweep');
sweepSel.innerHTML += KEYS.map(k => `<option value="${k}">Sweep ${LABEL[k]}</option>`).join('');
sweepSel.onchange = e => setSweep(e.target.value);
function setSweep(k) { clock.sweep = k; clock.sweepT = 0; sweepSel.value = k; if (!k && inspect) setInspect(''); }
function setInspect(k) {
  inspect = k;
  KEYS.forEach(c => { const el = document.getElementById('k-' + c); el.classList.toggle('inspect', c == k); el.querySelector('button').setAttribute('aria-pressed', c == k); });
  document.querySelectorAll('.map li').forEach(li => li.classList.toggle('on', !!k && li.dataset.k == k));
  if (k) { clock.sweep = k; clock.sweepT = 0; sweepSel.value = k; } else if (clock.sweep) { clock.sweep = ''; sweepSel.value = ''; }
}

const grid = document.getElementById('grid');
// The Todoboy viewer is a sandboxed frame: storage throws there, so every access is guarded.
const store = {get() { try { return JSON.parse(window.localStorage.getItem('viper-2731-marks') || '[]'); } catch (e) { return []; } },
  set(v) { try { window.localStorage.setItem('viper-2731-marks', JSON.stringify(v)); } catch (e) {} }};
const dots = n => '●'.repeat(n) + '○'.repeat(5 - n);
const mapHtml = D => D.map.map(([k, t]) => `<li data-k="${k}"><b>${LABEL[k] || k}</b>${t}</li>`).join('') + `<li class="dev"><b>OP-XY</b>${D.device}</li>`;
const instances = [];
DESIGNS.forEach((D, i) => {
  const num = String(i + 1).padStart(2, '0');
  const card = document.createElement('article'); card.className = 'study'; card.id = 's' + num;
  card.innerHTML = `<div class="card-head"><span class="index">${num}</span><h2>${D.name}</h2><button class="focus">Focus</button><button class="markb" aria-pressed="false">Mark</button></div>
<p class="tag">${D.tag}</p>
<p class="axes"><span>SNAKE <b>${dots(D.snake)}</b></span><span>SCALE <b>${dots(D.scale)}</b></span><span>NOISE <b>${D.noise}</b></span></p>
<div class="screen"><canvas width="960" height="440"></canvas></div>
<p class="blurb">${D.blurb}</p>
<ul class="map">${mapHtml(D)}</ul>
<p class="cost"></p>`;
  grid.append(card);
  const cv = card.querySelector('canvas'), g = cv.getContext('2d');
  const inst = {D, num, card, g, X: new Device(g), draw: null, costEl: card.querySelector('.cost')};
  try { inst.draw = D.make(); } catch (err) { console.error(D.name, err); }
  instances.push(inst);
  const open = () => openFocus(inst);
  card.querySelector('.focus').onclick = open;
  card.querySelector('.screen').onclick = open;
  card.querySelector('.markb').onclick = () => toggleMark(num);
});
let marks = store.get(); if (!Array.isArray(marks)) marks = [];
function showMarks() {
  instances.forEach(s => { const on = marks.includes(s.num); s.card.classList.toggle('marked', on); const b = s.card.querySelector('.markb'); b.setAttribute('aria-pressed', on); b.textContent = on ? 'Marked' : 'Mark'; });
  const names = marks.map(n => { const s = instances.find(s => s.num == n); return s ? `<b>${n} ${s.D.name}</b>` : n; });
  document.getElementById('picked').innerHTML = marks.length == 0 ? 'Nothing marked yet. Mark one study (or several to combine), then reply in the task with the numbers and anything you\'d change.'
    : marks.length == 1 ? `Marked: ${names[0]}. Reply in the task with “${marks[0]}” and anything you'd change.`
    : `Marked to combine: ${names.join(' + ')}. Reply in the task with “${marks.join(' + ')}” and which part of each you want.`;
}
function toggleMark(num) { marks = marks.includes(num) ? marks.filter(n => n != num) : [...marks, num].sort(); store.set(marks); showMarks(); }
showMarks();

const dlg = document.getElementById('focus');
let focusInst = null;
function openFocus(inst) {
  const g = document.getElementById('f-canvas').getContext('2d');
  focusInst = {D: inst.D, g, X: new Device(g), draw: inst.D.make(), num: inst.num};
  document.getElementById('f-index').textContent = inst.num;
  document.getElementById('f-name').textContent = inst.D.name;
  document.getElementById('f-blurb').textContent = inst.D.blurb;
  document.getElementById('f-map').innerHTML = mapHtml(inst.D);
  document.querySelectorAll('#f-map li').forEach(li => li.classList.toggle('on', !!inspect && li.dataset.k == inspect));
  try { dlg.showModal(); } catch (e) { dlg.setAttribute('open', ''); }
}
document.getElementById('f-close').onclick = () => { try { dlg.close(); } catch (e) {} dlg.removeAttribute('open'); focusInst = null; };
dlg.addEventListener('close', () => focusInst = null);

let playing = true;
const playBtn = document.getElementById('play');
playBtn.onclick = () => { playing = !playing; playBtn.textContent = playing ? 'Pause' : 'Play'; playBtn.setAttribute('aria-pressed', playing); };
const redBtn = document.getElementById('reduced');
redBtn.onclick = () => { clock.reduced = !clock.reduced; redBtn.setAttribute('aria-pressed', clock.reduced); };
document.getElementById('mode').onchange = e => { clock.mode = e.target.value; clock.t = -0.02; clock.prev = -0.03; clock.manual = []; };
const hit = notes => notes.forEach(note => clock.manual.push({on: clock.t + 1e-4, off: clock.t + 0.6, note}));
document.getElementById('hit').onclick = () => hit([36]);
document.getElementById('chordhit').onclick = () => hit([36, 43, 48]);
addEventListener('keydown', e => {
  if (e.target.tagName == 'INPUT' || e.target.tagName == 'SELECT') return;
  if (e.code == 'Space') { e.preventDefault(); hit([36]); }
  if (e.key == 'c' || e.key == 'C') hit([36, 43, 48]);
  if (e.key == 'p' || e.key == 'P') playBtn.click();
  if (e.key == 'r' || e.key == 'R') redBtn.click();
});

const NOTES = document.getElementById('notes'), LED = document.getElementById('led');
let frameNo = 0;
function render(s, S, alt) {
  const g = s.g;
  g.setTransform(2, 0, 0, 2, 0, 0);
  g.fillStyle = '#000'; g.fillRect(0, 0, W, H);
  g.save(); g.beginPath(); g.rect(0, HEAD, W, H - HEAD); g.clip();
  g.lineCap = 'round'; g.lineJoin = 'miter';
  s.X.reset();
  try { if (s.draw) s.draw(g, S, s.X); } catch (err) { console.error(s.D.name, err); s.draw = null; }
  s.X.end();
  g.restore();
  g.globalAlpha = 1; g.lineWidth = 1; g.setLineDash([]);
  header(g, S.p, alt);
}
function step(dt, all) {
  if (playing) {
    clock.prev = clock.t; clock.t += dt;
    clock.manual = clock.manual.filter(m => clock.t - m.off < 2);
    if (clock.sweep) {
      clock.sweepT += dt; const u = 1 - Math.abs(1 - (clock.sweepT % 8) / 4);
      const k = clock.sweep; p[k] = u;
      if (ALT.has(k)) clock.altUntil = clock.t + 0.5;
      ctl[k].set(p[k]);
    }
  } else clock.prev = clock.t;
  const S = clock.state(p);
  NOTES.textContent = S.held ? (S.held > 1 ? S.held + ' notes' : noteName(S.hi)) : '—';
  LED.classList.toggle('on', S.held > 0);
  const alt = clock.t < clock.altUntil;
  const targets = all ? instances : focusInst ? [focusInst] : instances.filter(s => s.visible !== false);
  for (const s of targets) render(s, S, alt);
  if (++frameNo % 30 == 0) for (const s of instances) {
    const k = s.X.peak, w = [...s.X.warn];
    const e = estimate(k, s.D.math || 0);
    s.costEl.textContent = `drawn here, peak: ${k.nodes} nodes (${k.turned} turned) · ${k.paths} paths · ${k.pts} path points · ${k.pal} greys · ≈${e}k cycles (live Viper 25.0k)` + (w.length ? ' · BREAKS: ' + w.join(', ') : '');
    s.costEl.classList.toggle('bad', w.length > 0);
  }
}
let external = false, lastNow = performance.now();
function frame(now) {
  const dt = Math.min(0.05, (now - lastNow) / 1000); lastNow = now;
  if (!external) step(dt);
  requestAnimationFrame(frame);
}
const io = typeof IntersectionObserver == 'undefined' ? {observe() {}, disconnect() {}} : new IntersectionObserver(es => es.forEach(e => { const s = instances.find(s => s.card === e.target); if (s) s.visible = e.isIntersecting; }));
instances.forEach(s => io.observe(s.card));
requestAnimationFrame(frame);
</script></body></html>

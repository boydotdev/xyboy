// xy/screen: the OP-XY screen in the browser. Wires link (Web MIDI / simulator / replay) →
// decoder → WebGL display, plus audio, scopes, faceplate, keyboard, capture, scenes and sessions.
import * as P from './proto.js';
import { Link, midiSupported } from './link.js';
import { Display } from './display.js';
import { PresentationGate } from './presentation.js';
import { SimAccess, SimAudio } from './sim.js';
import { Audio } from './audio.js';
import { Scope } from './scope.js';
import { Faceplate } from './faceplate.js';
import { controls, keyFor, applyCodeOverrides, FACE } from './controls.js';
import { loadSettings, streamUrl } from './settings.js';
import { Notes } from './notes.js';
import { Backgrounds, FX } from './bg.js';
import { SessionRecorder, readSession, ReplayAccess } from './session.js';
import { screenshot, GifClip, VideoRecorder, download, stamp, videoFormats } from './capture.js';

const $ = s => document.querySelector(s), $$ = s => [...document.querySelectorAll(s)];
const S = loadSettings();
applyCodeOverrides(S.codes);
const body = document.body;

const link = new Link();
const display = new Display($('#gl'));
const audio = new Audio();
const scope = new Scope($('#scope'), audio);
const notes = new Notes();
const face = new Faceplate($('#device'));
const bgs = new Backgrounds($('#bg'), $('#screen'), $('#scan'), audio, S);
const overlay = $('#overlay'), og = overlay.getContext('2d');
let sim = null, simAudio = null, replay = null;
const app = window.xyscreen = { S, link, display, audio, notes, face, get sim() { return sim; }, get replay() { return replay; } };

// ---------------------------------------------------------------- notices
function notice(html, ms = 0) {
  const n = $('#notice'); n.innerHTML = html; n.hidden = !html;
  clearTimeout(notice.t); if (ms) notice.t = setTimeout(() => (n.hidden = true), ms);
}
const isChromium = !!(navigator.userAgentData?.brands?.some(b => /Chrom|Edge/.test(b.brand)) || /Chrome\/|Edg\//.test(navigator.userAgent));
if (!midiSupported() || !isChromium) notice('<b>chrome or edge only.</b> The OP-XY link uses Web MIDI with SysEx, which Safari and Firefox don\'t offer. The simulator and replays work here.');

// ---------------------------------------------------------------- link + frames
link.addEventListener('state', e => {
  const { state, detail } = e.detail;
  $('#status').dataset.state = state;
  const words = { idle: 'idle', permission: 'asking permission', denied: 'no permission', unsupported: 'unsupported', searching: 'searching',
    hello: 'hello', nofirmware: 'no mirror', version: 'version mismatch', noframes: 'input only', streaming: 'live', stopped: 'stopped' };
  $('#status .txt').textContent = `${words[state] || state}${detail ? ' · ' + detail : ''}`;
  body.classList.toggle('live', state === 'streaming');
  $('#off small').textContent = state === 'streaming' ? '' : (detail || words[state] || '');
  if (state === 'nofirmware' || state === 'version') notice(`<b>${words[state]}.</b> ${detail}. Open <a href="diag.html" target="_blank">diagnostics</a> for the raw MIDI view.`);
  if (state === 'denied') notice('<b>MIDI permission refused.</b> Click the site-settings icon in the address bar, allow MIDI devices (with SysEx), then pick op-xy again.');
  refreshPorts();
});
link.addEventListener('hello', e => {
  const h = e.detail;
  $('#build').textContent = `${h.build} · v${h.protocol} · caps ${h.caps} · ${h.max_fps} fps max`;
  display.setVisible(h.visible); layout();
});
// A short incomplete run is a page transition; a sustained one is motion.
const presentation = new PresentationGate();
link.addEventListener('frame', e => {
  const now = performance.now();
  if (!presentation.accept(e.detail.complete, now, S.whole)) return;
  display.upload(link.decoder.front);
  gif?.offer(link.decoder.front, now) === false && stopGif();
});
const ms = c => (c / P.CYCLES_PER_MS).toFixed(2);
link.addEventListener('stats', e => {
  const s = e.detail, per = s.window_ms ? 1000 / s.window_ms : 1;
  $('#cost').textContent = `gui ${(s.presents * per).toFixed(0)} Hz · scan ${ms(s.scan_avg)} (max ${ms(s.scan_max)}) ms · work ${ms(s.work_avg)} (max ${ms(s.work_max)}) ms · ${(s.tiles * per).toFixed(0)} tiles/s · budget ${ms(s.budget)} ms`;
});
link.addEventListener('midi', e => notes.midi(e.detail.data, e.detail.t));
notes.listeners.add((note, on) => face.noteLight(note, on, sim?.device.oct ?? 0));

async function useSource(kind, access) {
  S.source = kind; save();
  body.classList.toggle('src-sim', kind === 'sim'); body.classList.toggle('src-replay', kind === 'replay');
  $$('[data-seg="source"] button').forEach(b => b.classList.toggle('on', b.value === kind));
  notes.clear();
  if (kind !== 'replay') { replay?.pause(); replay = null; }
  if (kind === 'sim') {
    sim ||= new SimAccess({ clipBase: 'sim/clips/', loss: S.simLoss });
    access = sim;
    if (!simAudio) { simAudio = new SimAudio(audio.ensureCtx()); sim.device.audio = simAudio; }
    await audio.stopSource(); audio.connectStream(simAudio.stream, 'simulated op-xy audio');
  } else if (kind === 'device') {
    if (audio.label.startsWith('simulated')) await audio.stop();
  } else if (kind === 'replay' && !access) {
    if (!replay) { $('#sessFile').click(); return; }
    access = replay;
  }
  link.maxFps = S.maxFps; link.budgetMs = S.budget;
  $('#cost').textContent = '–';
  await link.connect(kind, access);
  if (kind === 'device' && audio.state !== 'on') startAudio(false);
  if (kind === 'replay') replay.play();
}

function refreshPorts() {
  const sel = $('#port'), { inputs } = link.ports(), cur = link.in?.id;
  sel.replaceChildren(new Option('auto (op-xy)', ''), ...inputs.map(p => new Option(p.name, p.id, false, p.id === cur)));
}
$('#port').onchange = e => { link.portId = e.target.value || null; useSource(S.source); };

// ---------------------------------------------------------------- audio
audio.addEventListener('state', e => { $('#aState').textContent = e.detail.state === 'on' ? `${e.detail.detail} · ${audio.latencyMs().toFixed(1)} ms out` : (e.detail.detail || e.detail.state); });
async function startAudio(explicit = true) {
  const id = $('#ain').value || S.audioDevice || null;
  const ok = await audio.start(id);
  if (!ok && explicit) notice('<b>no op-xy audio input.</b> Connect the OP-XY over USB-C, allow the microphone for this site, then choose it under 03 audio.', 7000);
  const list = await audio.inputs();
  $('#ain').replaceChildren(new Option('auto (op-xy)', ''), ...list.map(d => new Option(d.label || d.deviceId.slice(0, 8), d.deviceId, false, d.deviceId === audio.deviceId)));
}
$('#audioGo').onclick = () => startAudio(true);
$('#ain').onchange = e => { S.audioDevice = e.target.value || null; save(); startAudio(true); };

// ---------------------------------------------------------------- input: faceplate + keyboard
function sendKey(c, down) {
  if (c.kind === 'enc') link.key(c.code, down);
  else link.key(c.code, down);
  face.lit(c.id, down);
}
face.addEventListener('key', e => sendKey(e.detail.control, e.detail.down));
face.addEventListener('knob', e => link.knob(e.detail.control.enc, e.detail.delta));
// Screen-only view: knobs by wheel over the screen quarters (left→right = knobs 1–4).
$('#screen').addEventListener('wheel', e => {
  e.preventDefault();
  const r = e.currentTarget.getBoundingClientRect(), enc = Math.min(3, Math.floor((e.clientX - r.left) / r.width * 4));
  app._wheel = (app._wheel || 0) - e.deltaY / (e.deltaMode ? 1 : 25);
  const n = Math.trunc(app._wheel); if (n) { app._wheel -= n; face.setFocus(enc); face.turn(controls.find(c => c.enc === enc), n); }
}, { passive: false });

const downKeys = new Map();
function setLayer(l) { S.layer = l; save(); $$('#layer button').forEach(b => b.classList.toggle('on', b.dataset.layer === l)); legend(); }
$$('#layer button').forEach(b => b.onclick = () => setLayer(b.dataset.layer));
addEventListener('keydown', e => {
  if (e.target.closest('input, select, textarea') || e.metaKey || e.ctrlKey) return;
  if (e.code === 'Tab') { e.preventDefault(); setLayer(S.layer === 'play' ? 'ctrl' : 'play'); return; }
  if (e.code === 'Escape' && S.obs && !S.fromUrl.obs) { S.obs = false; apply(); return; }
  if (e.repeat) { if (downKeys.has(e.code)) e.preventDefault(); return; }
  if (e.code === 'KeyO' && S.layer === 'play') { S.obs = !S.obs; apply(); return; }
  if (e.code === 'KeyP' && S.layer === 'play') { doPng(); return; }
  if (e.code === 'ArrowLeft' || e.code === 'ArrowRight') { e.preventDefault(); face.setFocus((face.focus + (e.code === 'ArrowRight' ? 1 : 3)) % 4); return; }
  if (e.code === 'ArrowUp' || e.code === 'ArrowDown') {
    e.preventDefault(); const c = controls.find(k => k.enc === face.focus);
    face.turn(c, (e.code === 'ArrowUp' ? 1 : -1) * (e.altKey ? 4 : 1)); return;
  }
  if (e.code === 'Backquote') { const c = controls.find(k => k.enc === face.focus); downKeys.set(e.code, c); sendKey(c, true); return; }
  const c = keyFor(e.code, S.layer);
  if (!c) return;
  e.preventDefault(); downKeys.set(e.code, c); sendKey(c, true);
});
addEventListener('keyup', e => { const c = downKeys.get(e.code); if (c) { downKeys.delete(e.code); sendKey(c, false); } });
addEventListener('blur', () => { for (const c of downKeys.values()) sendKey(c, false); downKeys.clear(); });
// ArrowUp/Down repeat turns the knob continuously
addEventListener('keydown', e => { if (e.repeat && (e.code === 'ArrowUp' || e.code === 'ArrowDown') && !e.target.closest('input, select')) face.turn(controls.find(k => k.enc === face.focus), e.code === 'ArrowUp' ? 1 : -1); });

const KEYNAME = c => ({ Space: 'space', Backspace: '⌫', Enter: '↵', ShiftLeft: '⇧', Minus: '-', Equal: '=', Comma: ',', Period: '.', Slash: '/', Semicolon: ';', Quote: "'" }[c] || c.replace(/^Key|^Digit/, '').toLowerCase());
function legend() {
  const items = S.layer === 'play'
    ? [['z … m', 'lower octave'], ['q … u', 'upper octave'], ['space', 'play'], ['↵', 'record'], ['⌫', 'stop'], ['- =', 'octave'], ['⇧', 'shift'],
       ['← →', 'pick knob'], ['↑ ↓', 'turn (⌥ ×4)'], ['`', 'press knob'], ['p', 'png'], ['o', 'obs'], ['tab', 'ctrl layer']]
    : [['1 … 8', 'tracks'], ['q … i', 'steps 1–8'], ['a … k', 'steps 9–16'], ['z x c v', 'm1–m4'], ['b n m', 'instr aux mixer'],
       ['l , . /', 'sample project tempo com'], ["; '", 'players bar'], ['← → ↑ ↓', 'knobs'], ['tab', 'play layer']];
  $('#legend').innerHTML = items.map(([k, v]) => `<span><kbd>${k}</kbd>${v}</span>`).join('');
}

// ---------------------------------------------------------------- layout + render loop
function layout() {
  const st = $('#stage').getBoundingClientRect(), scr = $('#screen'), dev = $('#device');
  const pad = S.obs ? 0 : 28;
  let box;
  if (S.view === 'device') {
    const k = Math.min((st.width - pad * 2) / FACE.w, (st.height - pad * 2 - (S.notes ? 30 : 0)) / FACE.h);
    const w = FACE.w * k, h = FACE.h * k;
    Object.assign(dev.style, { left: (st.width - w) / 2 + 'px', top: (st.height - h) / 2 + 'px', width: w + 'px', height: h + 'px' });
    const sb = face.screenBox();
    const d = display.layout(sb.w, sb.h, S.scale);
    box = { x: (st.width - w) / 2 + sb.x + (sb.w - d.w) / 2, y: (st.height - h) / 2 + sb.y + (sb.h - d.h) / 2, w: d.w, h: d.h };
  } else {
    const d = display.layout(st.width - pad * 2, st.height - pad * 2 - (S.notes ? 34 : 0), S.scale);
    box = { x: (st.width - d.w) / 2, y: (st.height - d.h - (S.notes ? 34 : 0)) / 2, w: d.w, h: d.h };
  }
  Object.assign(scr.style, { left: box.x + 'px', top: box.y + 'px' });
  app.box = box;
  const dpr = devicePixelRatio || 1;
  overlay.width = st.width * dpr; overlay.height = st.height * dpr;
  overlay.style.width = st.width + 'px'; overlay.style.height = st.height + 'px';
  display.dirty = true;
}
new ResizeObserver(layout).observe($('#stage'));

let lastReadout = 0;
function frame(now) {
  requestAnimationFrame(frame);
  const fxState = bgs.frame(now);
  app.fxState = fxState;
  display.draw();
  if (S.scopeOn) scope.draw();
  const dpr = devicePixelRatio || 1;
  og.setTransform(dpr, 0, 0, dpr, 0, 0); og.clearRect(0, 0, overlay.width, overlay.height);
  if (S.notes && app.box) notes.draw(og, app.box, now, Math.max(0.8, Math.min(1.6, app.box.h / 330)));
  if (now - lastReadout > 250) {
    lastReadout = now;
    const s = link.tick();
    const r = { fps: s.fps, lat: s.lat.toFixed(1), kbps: s.kbps.toFixed(0), dropped: s.dropped, resyncs: s.resyncs };
    for (const [k, v] of Object.entries(r)) { const el = $(`[data-r="${k}"]`); if (el.textContent !== String(v)) el.textContent = v; }
    if (rec?.on) $('#rec .time').textContent = clock(now - rec.t0);
    if (gif) $('#gif .time').textContent = clock(now - gif.t0);
    if (sess?.on) $('#sess .time').textContent = clock(now - sess.t0);
    if (replay) { $('#rTime').textContent = clock(replay.pos) + ' / ' + clock(replay.duration); $('#rPos').value = replay.duration ? replay.pos / replay.duration * 1000 : 0; }
  }
}
const clock = ms => { const s = Math.floor(ms / 1000); return `${Math.floor(s / 60)}:${String(s % 60).padStart(2, '0')}`; };
requestAnimationFrame(frame);
$('#scope').onclick = () => { S.scope = { wave: 'spectrum', spectrum: 'xy', xy: 'wave' }[S.scope]; apply(); };

// ---------------------------------------------------------------- capture
let rec = null, gif = null, sess = null;
const videoRec = new VideoRecorder({ glCanvas: $('#gl'), audio, getScene: () => ({
  sources: bgs.sources, fx: app.fxState, bgColor: S.page, drawOverlay: S.notes ? (g, box) => notes.draw(g, box, performance.now(), box.h / 220) : null }) });
$('#rec').onclick = async () => {
  const b = $('#rec');
  if (rec?.on) {
    b.classList.add('busy'); const blob = await rec.stop(); b.classList.remove('busy', 'on');
    download(blob, `xyscreen-${stamp()}.${rec.ext}`); rec = null; return;
  }
  try {
    rec = videoRec;
    await rec.start({ format: S.recFormat, faceplate: S.recFace, background: S.recBg, height: S.recHeight, faceSvg: face.svgText() });
    b.classList.add('on');
  } catch (e) { rec = null; notice(`<b>recording failed.</b> ${e.message}`, 6000); }
};
async function doPng() {
  const blob = await screenshot(link.decoder.front, display.visible, S.pngScale, S.pixel);
  download(blob, `xyscreen-${stamp()}.png`);
  flash();
}
function flash() { const s = $('#screen'); s.animate([{ filter: 'brightness(2.2)' }, { filter: 'none' }], { duration: 220 }); }
$('#png').onclick = doPng;
async function stopGif() {
  const g = gif; gif = null; const b = $('#gif');
  b.classList.remove('on'); b.classList.add('busy');
  const blob = await g.stop(); b.classList.remove('busy');
  if (blob) download(blob, `xyscreen-${stamp()}.gif`);
}
$('#gif').onclick = () => {
  if (gif) return stopGif();
  gif = new GifClip(display.visible, { fps: 30, maxSeconds: S.gifSeconds, scale: S.gifScale, order: S.pixel }); gif.t0 = performance.now();
  gif.offer(link.decoder.front, performance.now());
  $('#gif').classList.add('on');
};
$('#sess').onclick = () => {
  const b = $('#sess');
  if (sess?.on) { download(sess.stop(), `xyscreen-${stamp()}.xysession`); b.classList.remove('on'); return; }
  sess = new SessionRecorder(link); sess.start(); b.classList.add('on');
};

// ---------------------------------------------------------------- replay
$('#loadSess').onclick = () => $('#sessFile').click();
$('#sessFile').onchange = async e => { const f = e.target.files[0]; if (f) await openSession(f); e.target.value = ''; };
async function openSession(file) {
  try {
    const s = await readSession(file);
    replay?.pause(); replay = new ReplayAccess(s);
    replay.addEventListener('rewind', () => { link.decoder.reset(); notes.clear(); });
    if (s.meta.visible) display.setVisible(s.meta.visible);
    $('#build').textContent = `replay · ${s.meta.build || 'session'} · ${s.meta.messages} msgs`;
    await useSource('replay', replay);
    layout();
  } catch (err) { notice(`<b>can't open that file.</b> ${err.message}`, 6000); }
}
addEventListener('dragover', e => e.preventDefault());
addEventListener('drop', e => { e.preventDefault(); const f = e.dataTransfer.files[0]; if (f) f.name.endsWith('.xysession') ? openSession(f) : null; });
$('#rPlay').onclick = () => { if (!replay) return; replay.playing ? replay.pause() : replay.play(); $('#rPlay').textContent = replay.playing ? 'pause' : 'play'; };
$('#rPos').oninput = e => { if (replay) { link.decoder.reset(); replay.seek(e.target.value / 1000 * replay.duration); } };
$$('#rSpeed button').forEach(b => b.onclick = () => { if (replay) { replay.pause(); replay.speed = +b.value; replay.play(); } $$('#rSpeed button').forEach(x => x.classList.toggle('on', x === b)); });

// ---------------------------------------------------------------- scene: backgrounds + fx
$$('[data-bg]').forEach(b => b.onclick = async () => {
  const type = b.dataset.bg;
  if (type === 'image' || type === 'video') {
    const inp = $('#bgFile'); inp.accept = type + '/*';
    inp.onchange = async () => { const f = inp.files[0]; inp.value = ''; if (f) { await bgs.add(type, f); sourcesUi(); } };
    inp.click(); return;
  }
  try { await bgs.add(type); sourcesUi(); } catch (e) { notice(`<b>${type} unavailable.</b> ${e.message}`, 5000); }
});
function sourcesUi() {
  body.classList.toggle('has-bg', bgs.sources.length > 0);
  $('#sources').replaceChildren(...bgs.sources.map(s => {
    const li = document.createElement('li');
    li.innerHTML = `<span>${s.type} · ${s.label}</span><input type="range" min="0" max="1" step="0.01" value="${s.opacity}"><button class="mini">inv</button><button class="mini">×</button>`;
    const [range, inv, x] = li.querySelectorAll('input, button');
    range.oninput = () => bgs.set(s.id, 'opacity', +range.value);
    inv.onclick = () => bgs.set(s.id, 'invert', !s.invert);
    x.onclick = () => { bgs.remove(s.id); sourcesUi(); };
    return li;
  }));
}
{
  const host = $('#fx'); let group = '';
  for (const f of FX) {
    if (f.group !== group) { group = f.group; host.insertAdjacentHTML('beforeend', `<h3>${group} · audio-reactive</h3>`); }
    host.insertAdjacentHTML('beforeend', `<div class="row"><label>${f.label}</label><input type="range" min="0" max="100" step="1" data-fx="${f.key}"></div>`);
  }
  $$('[data-fx]').forEach(r => { r.value = S.fx[r.dataset.fx]; paint(r); r.oninput = () => { S.fx[r.dataset.fx] = +r.value; paint(r); save(); }; });
}

// ---------------------------------------------------------------- key codes panel
function codesUi() {
  $('#codes').replaceChildren(...controls.map(c => {
    const d = document.createElement('div');
    const pinned = c.kind === 'enc';
    d.innerHTML = `<span>${c.kind === 'enc' ? 'knob ' + c.label + ' press' : c.id}</span><input value="${c.code}" ${pinned ? 'class="pinned" title="pinned by RE"' : ''}><button>probe</button>`;
    const [inp, probe] = d.querySelectorAll('input, button');
    inp.onchange = () => { const v = Math.max(0, Math.min(71, parseInt(inp.value) || 0)); S.codes[c.id] = v; applyCodeOverrides(S.codes); save(); inp.value = v; };
    probe.onclick = () => { link.key(c.code, true); setTimeout(() => link.key(c.code, false), 120); };
    return d;
  }));
}
$('#codesReset').onclick = () => { S.codes = {}; applyCodeOverrides({}); save(); codesUi(); };

// ---------------------------------------------------------------- settings binding
function paint(r) { r.style.setProperty('--p', ((r.value - r.min) / (r.max - r.min) * 100) + '%'); const o = r.nextElementSibling; if (o?.tagName === 'OUTPUT') o.textContent = (+r.value).toFixed(r.step < 1 ? 2 : 0); }
function save() { S.save(); }
function apply() {
  display.look = S.look; display.amount = S.amount; display.setOrder(S.pixel); display.dirty = true;
  body.classList.toggle('view-device', S.view === 'device');
  body.classList.toggle('obs', !!S.obs);
  body.classList.toggle('panel-open', !!S.panel && !S.obs);
  body.style.setProperty('--obs-bg', S.obsBg);
  document.documentElement.style.background = S.obs ? S.obsBg : S.page;
  body.style.background = S.obs ? S.obsBg : S.page;
  scope.mode = S.scope; audio.setMonitor(S.monitor); audio.setVolume(S.volume);
  if (sim) sim.device.loss = S.simLoss;
  $$('[data-seg]').forEach(seg => seg.querySelectorAll('button').forEach(b => b.classList.toggle('on', String(S[seg.dataset.seg]) === b.value)));
  $$('[data-set]').forEach(el => { const v = S[el.dataset.set]; if (el.type === 'checkbox') el.checked = !!v; else { el.value = v; if (el.type === 'range') paint(el); } });
  $('#obsUrl').value = streamUrl(S);
  const fmts = videoFormats(); $$('[data-seg="recFormat"] button').forEach(b => b.disabled = !fmts[b.value]);
  layout(); save();
}
$$('[data-seg]').forEach(seg => seg.querySelectorAll('button').forEach(b => b.onclick = () => {
  const k = seg.dataset.seg, v = 'num' in seg.dataset ? +b.value : b.value;
  if (k === 'source') return useSource(v);
  S[k] = v; if (k === 'maxFps') link.setMaxFps(v); if (k === 'budget') link.setBudget(v); apply();
}));
$$('[data-set]').forEach(el => el.addEventListener('input', () => { S[el.dataset.set] = el.type === 'checkbox' ? el.checked : el.type === 'range' ? +el.value : el.value; apply(); }));
$('#panelBtn').onclick = () => { S.panel = !S.panel; apply(); };
$('#copyUrl').onclick = () => { navigator.clipboard?.writeText($('#obsUrl').value); notice('<b>copied.</b> Add it to OBS as a browser source (480×220 × your scale).', 3000); };
$('#unplug').onclick = () => sim?.unplug();
$('#plug').onclick = () => sim?.plug();

// ---------------------------------------------------------------- boot
$('#appver').textContent = 'app ' + (document.querySelector('meta[name=xyscreen-build]')?.content || 'dev');
legend(); codesUi(); setLayer(S.layer); apply();
document.fonts?.ready.then(layout);
useSource(S.source === 'replay' ? 'sim' : S.source);

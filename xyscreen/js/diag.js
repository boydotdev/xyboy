// xy/screen diagnostics: the mirror link with nothing hidden. Lists every MIDI port, sends single
// protocol commands by hand, logs every message both ways (hex + decoded), counts them, dumps
// HELLO_REPLY and shows the whole 480×224 framebuffer with the visible rect, so one screenshot
// or the copied report says where a link on a real OP-XY stops.
import * as P from './proto.js';
import { SimAccess } from './sim.js';
import { pixelLut } from './display.js';

const $ = s => document.querySelector(s);
const PORT_NAME = /op-?xy/i;
const LOG_MAX = 20000, LOG_SHOWN = 400;
const IDENTITY = [0xf0, 0x7e, 0x7f, 0x06, 0x01, 0xf7];
const STOP_REASONS = ['host STOP', 'keepalive timeout', 'USB disconnected / mode changed'];
const HOST_NAMES = { 1: 'HELLO', 2: 'START', 3: 'STOP', 4: 'KEEPALIVE', 5: 'KEYFRAME', 6: 'KEY', 7: 'KNOB' };

const d = window.diag = {
  kind: null, access: null, in: null, out: null, t0: performance.now(), log: [], hello: null, helloSent: 0,
  started: false, identityReply: null, error: '', order: 'rgb',
  count: { in: {}, out: {}, bytesIn: 0, bytesOut: 0 },
  frames: { n: 0, gaps: 0, short: 0, incomplete: 0, dropped: 0, lastSeq: -1, tilesTotal: 0, recent: [], offsets: [], firstDev: null, lastDev: null },
  lastIn: 0, stopped: [],
};
const dec = new P.Decoder();
dec.onResync = () => {};
let shown = 0, logDirty = false, fbDirty = false;

const hex = (a, max = 64) => [...a.slice(0, max)].map(b => b.toString(16).padStart(2, '0')).join(' ') + (a.length > max ? ` … (+${a.length - max})` : '');
const ms = t => ((t - d.t0) / 1000).toFixed(3).padStart(8);
const bump = (side, k, n = 1) => { d.count[side][k] = (d.count[side][k] || 0) + n; };

function record(dir, data, summary, cls = dir) {
  const isTiles = summary.startsWith('TILES');
  d.log.push({ t: performance.now(), dir, len: data.length, summary, raw: hex(data, isTiles ? 24 : 96), tiles: isTiles, cls });
  if (d.log.length > LOG_MAX) d.log.splice(0, d.log.length - LOG_MAX);
  logDirty = true;
}
const note = text => record('·', [], text, 'note');

// ---------------------------------------------------------------- describe any MIDI message
function describeIn(data) {
  const s = data[0];
  if (s === 0xf8 || s === 0xfe) return null;                                  // clock / active sensing: count only
  if (s !== 0xf0) {
    const ch = (s & 15) + 1, kind = { 0x80: 'note off', 0x90: 'note on', 0xa0: 'poly at', 0xb0: 'cc', 0xc0: 'program', 0xd0: 'chan at', 0xe0: 'bend' }[s & 0xf0];
    return kind ? `${kind} ch${ch} ${[...data.slice(1)].join(' ')}` : `system ${s.toString(16)}`;
  }
  if (P.isOurs(data)) {
    if (data[3] !== P.PROTOCOL) return `xyscreen v${data[3]} (ignored: app speaks v${P.PROTOCOL})`;
    let m;
    try { m = P.parse(data); } catch (e) { return `xyscreen MALFORMED: ${e.message}`; }
    switch (m.type) {
      case 'tiles': return `TILES seq ${m.seq} ×${m.tiles.length} [${m.tiles.slice(0, 12).map(t => t[0]).join(' ')}${m.tiles.length > 12 ? ' …' : ''}]`;
      case 'frame': return `FRAME seq ${m.seq} tiles ${m.tiles} t ${m.time_ms} ms ${m.complete ? 'complete' : 'INCOMPLETE'} dropped ${m.dropped}`;
      case 'hello_reply': return `HELLO_REPLY v${m.protocol} caps ${m.caps} ${m.width}×${m.height} visible ${m.visible.join(',')} fmt ${m.format} max ${m.max_fps} fps streaming ${+m.streaming} "${m.build}"`;
      case 'stopped': return `STOPPED ${m.reason} (${STOP_REASONS[m.reason] || '?'})`;
      case 'stats': return `STATS ${costText(m).replace(/\n/g, ' · ')}`;
      default: return `xyscreen host-type message from device?! ${m.type}`;
    }
  }
  if (data[1] === 0x7e && data[3] === 0x06 && data[4] === 0x02) return `identity reply: manufacturer ${hex(data.slice(5, 8))} family ${hex(data.slice(8, 10))} model ${hex(data.slice(10, 12))} version ${hex(data.slice(12, 16))}`;
  if (data[1] === 0x00 && data[2] === 0x20 && data[3] === 0x76) return `TE SysEx (${data.length} B)`;
  return `other SysEx (${data.length} B)`;
}
function kindIn(data) {
  const s = data[0];
  if (s === 0xf8) return 'clock F8'; if (s === 0xfe) return 'active sensing FE';
  if (s !== 0xf0) return 'channel / system MIDI';
  if (P.isOurs(data)) {
    if (data[3] !== P.PROTOCOL) return 'xyscreen other version';
    return ({ 0x41: 'HELLO_REPLY', 0x42: 'TILES', 0x43: 'FRAME', 0x44: 'STOPPED', 0x45: 'STATS' })[data[4]] || 'xyscreen unknown type';
  }
  if (data[1] === 0x7e && data[3] === 0x06 && data[4] === 0x02) return 'identity reply';
  if (data[1] === 0x00 && data[2] === 0x20 && data[3] === 0x76) return 'TE SysEx';
  return 'other SysEx';
}

// ---------------------------------------------------------------- receive
function onMessage(e) {
  const data = e.data, now = performance.now();
  d.lastIn = now; d.count.bytesIn += data.length;
  const k = kindIn(data); bump('in', k);
  const text = describeIn(data);
  if (k === 'identity reply') d.identityReply = text;
  if (text !== null) record('←', data, text);
  if (!P.isOurs(data) || data[3] !== P.PROTOCOL) return;
  let m; try { m = P.parse(data); } catch { return; }
  if (m.type === 'hello_reply') { d.hello = m; showHello(); }
  if (m.type === 'stats') { d.cost = m; $('#cost').textContent = costText(m); $('#cost').className = ''; }
  if (m.type === 'stopped') { d.stopped.push(STOP_REASONS[m.reason] || m.reason); d.started = false; }
  if (m.type === 'frame') {
    const f = d.frames;
    if (f.lastSeq >= 0 && m.seq !== ((f.lastSeq + 1) & 0x7f)) f.gaps++;
    if (dec.gotSeq !== m.seq ? m.tiles > 0 : dec.got < m.tiles) f.short++;
    if (!m.complete) f.incomplete++;
    f.lastSeq = m.seq; f.n++; f.dropped += m.dropped; f.tilesTotal += m.tiles;
    f.recent.push([now, m.tiles, data.length]);
    f.offsets.push([now, now - m.time_ms]);
    f.firstDev ??= [now, m.time_ms]; f.lastDev = [now, m.time_ms];
    fbDirty = true;
  }
  dec.push(data);
}

// ---------------------------------------------------------------- send
function send(data, summary) {
  if (!d.out) { note(`not sent (no output port): ${summary}`); return; }
  try { d.out.send(data); d.count.bytesOut += data.length; bump('out', summary.split(' ')[0]); if (!summary.startsWith('KEEPALIVE')) record('→', data, summary); }
  catch (e) { d.error = 'send failed: ' + e.message; note(d.error); }
}
const actions = {
  hello: () => { d.helloSent++; send(P.host.hello(), 'HELLO'); },
  start: () => {
    const fps = Math.max(0, Math.min(60, +$('#fps').value || 0)), budget = Math.max(0, Math.min(8, +$('#budget').value || 0));
    dec.reset(); d.frames.lastSeq = -1; d.started = true; send(P.host.start(fps, budget), `START max_fps ${fps}${budget ? ` budget ${budget} ms` : ''}`);
  },
  stop: () => { d.started = false; send(P.host.stop(), 'STOP'); },
  keyframe: () => send(P.host.keyframe(), 'KEYFRAME'),
  identity: () => send(IDENTITY, 'IDENTITY request (universal)'),
  key: () => { const c = Math.max(0, Math.min(127, +$('#key').value || 0)); send(P.host.key(c, 1), `KEY ${c} down`); setTimeout(() => send(P.host.key(c, 0), `KEY ${c} up`), 120); },
  'knob-': () => { const e = +$('#enc').value & 3; send(P.host.knob(e, -1), `KNOB ${e} -1`); },
  'knob+': () => { const e = +$('#enc').value & 3; send(P.host.knob(e, 1), `KNOB ${e} +1`); },
};
document.querySelectorAll('[data-send]').forEach(b => b.onclick = () => actions[b.dataset.send]());
setInterval(() => { if (d.started && $('#keep').checked && d.out) send(P.host.keepalive(), 'KEEPALIVE'); }, 1000);

// ---------------------------------------------------------------- connect
async function connect(kind) {
  if (d.in) d.in.removeEventListener('midimessage', onMessage);
  d.access?.stop?.();
  Object.assign(d, { kind, access: null, in: null, out: null, hello: null, helloSent: 0, started: false, error: '' });
  $('#goDevice').classList.toggle('on', kind === 'device'); $('#goSim').classList.toggle('on', kind === 'sim');
  showHello();
  try {
    if (kind === 'sim') d.access = new SimAccess({ clipBase: 'sim/clips/' });
    else {
      if (!('requestMIDIAccess' in navigator)) throw new Error('this browser has no Web MIDI: use Chrome or Edge');
      note('requesting MIDI access with SysEx');
      d.access = await navigator.requestMIDIAccess({ sysex: true });
    }
  } catch (e) { d.error = `MIDI access failed: ${e.name || ''} ${e.message}`; note(d.error); return render(); }
  note(`MIDI access granted (sysexEnabled ${d.access.sysexEnabled})`);
  d.access.addEventListener('statechange', e => { note(`port ${e.port.type} "${e.port.name}" → ${e.port.state}/${e.port.connection}`); if (!d.in || !d.out) attach(); else showPorts(); });
  await attach();
}
async function attach(pick = {}) {
  const pickFrom = (map, id) => { const l = [...map.values()].filter(p => p.state !== 'disconnected'); return l.find(p => p.id === id) || l.find(p => PORT_NAME.test(p.name)) || (d.kind === 'sim' ? l[0] : null); };
  const input = pickFrom(d.access.inputs, pick.in ?? d.in?.id), output = pickFrom(d.access.outputs, pick.out ?? d.out?.id);
  if (input !== d.in) { d.in?.removeEventListener('midimessage', onMessage); d.in = input; if (input) { input.addEventListener('midimessage', onMessage); await input.open?.(); note(`listening on "${input.name}"`); } }
  if (output !== d.out) { d.out = output; if (output) { await output.open?.(); note(`sending to "${output.name}"`); } }
  showPorts();
  if (d.in && d.out && !d.hello) actions.hello();
}

// ---------------------------------------------------------------- render
function showHello() {
  $('#hello').textContent = d.hello ? Object.entries(d.hello).filter(([k]) => k !== 'type').map(([k, v]) => `${k.padEnd(12)} ${Array.isArray(v) ? v.join(', ') : JSON.stringify(v)}`).join('\n')
    : (d.helloSent ? `no reply to ${d.helloSent} HELLO` : 'none yet');
  $('#hello').className = d.hello ? '' : 'dim';
  if (d.hello) {
    const [x, y, w, h] = d.hello.visible, el = $('#vis');
    Object.assign(el.style, { left: x / 480 * 100 + '%', top: y / 224 * 100 + '%', width: w / 480 * 100 + '%', height: h / 224 * 100 + '%' });
  }
}
function showPorts() {
  const rows = [];
  if (!d.access) rows.push('<tr><td class="dim">no MIDI access yet</td></tr>');
  else for (const [type, map, cur] of [['in', d.access.inputs, d.in], ['out', d.access.outputs, d.out]]) {
    if (!map.size) rows.push(`<tr><th>${type}</th><td class="bad">no ports</td></tr>`);
    for (const p of map.values()) rows.push(`<tr><th>${type}</th><td><label><input type="radio" name="p${type}" value="${p.id}" ${p === cur ? 'checked' : ''}> ${esc(p.name)}</label></td><td class="dim">${esc(p.manufacturer || '')} ${p.state}/${p.connection}</td></tr>`);
  }
  $('#ports').innerHTML = rows.join('');
  $('#ports').querySelectorAll('input[type=radio]').forEach(r => r.onchange = () => attach({ [r.name === 'pin' ? 'in' : 'out']: r.value }));
}
const cms = c => (c / P.CYCLES_PER_MS).toFixed(2);
function costText(s) {
  const per = s.window_ms ? 1000 / s.window_ms : 1;
  return [`gui presents   ${(s.presents * per).toFixed(1)} Hz (${s.presents} in ${s.window_ms} ms)`, `scans / frames ${s.scans} / ${s.frames}`,
    `scan           ${cms(s.scan_avg)} ms avg, ${cms(s.scan_max)} max`, `work           ${cms(s.work_avg)} ms avg, ${cms(s.work_max)} max (scan + encode + queue)`,
    `sent           ${s.tiles} tiles, ${(s.bytes / 1024).toFixed(1)} KiB`, `ring free min  ${s.ring_min} packets`, `encode budget  ${cms(s.budget)} ms`].join('\n');
}
const esc = s => String(s).replace(/[&<>"]/g, c => `&#${c.charCodeAt(0)};`);

async function showEnv() {
  let perm = '?';
  try { perm = (await navigator.permissions.query({ name: 'midi', sysex: true })).state; } catch (e) { perm = 'n/a'; }
  const brands = navigator.userAgentData?.brands?.map(b => `${b.brand} ${b.version}`).join(', ') || '';
  $('#env').innerHTML = [['browser', brands || navigator.userAgent], ['platform', navigator.userAgentData?.platform || navigator.platform],
    ['secure context', isSecureContext], ['web midi', 'requestMIDIAccess' in navigator], ['midi+sysex permission', perm],
    ['page', location.href], ['opened', new Date().toISOString()]].map(([k, v]) => `<tr><th>${k}</th><td>${esc(v)}</td></tr>`).join('');
}

function stats() {
  const now = performance.now(), f = d.frames;
  while (f.recent.length && f.recent[0][0] < now - 1000) f.recent.shift();
  while (f.offsets.length && f.offsets[0][0] < now - 10000) f.offsets.shift();
  const offs = f.offsets.map(o => o[1]);
  const jitter = offs.length ? Math.max(...offs) - Math.min(...offs) : 0;
  const changed = f.recent.filter(r => r[1] > 0).length;
  let clock = '–';
  if (f.firstDev && f.lastDev && f.lastDev[0] - f.firstDev[0] > 2000) clock = ((f.lastDev[1] - f.firstDev[1]) / (f.lastDev[0] - f.firstDev[0])).toFixed(3);
  return { fps: f.recent.length, changed, tilesPerS: f.recent.reduce((n, r) => n + r[1], 0), jitter, clock,
    kbps: (Object.entries(d.count.in).length ? d.log.filter(l => l.dir === '←' && l.t > now - 1000).reduce((n, l) => n + l.len, 0) / 1024 : 0),
    quiet: d.lastIn ? (now - d.lastIn) / 1000 : null };
}
function verdict(s) {
  if (d.error) return ['bad', d.error];
  if (!d.access) return ['dim', 'not connected. Plug the OP-XY in over USB-C, then press connect op-xy and allow MIDI with SysEx.'];
  if (!d.in || !d.out) return ['bad', `no OP-XY MIDI port found (${d.access.inputs.size} in, ${d.access.outputs.size} out). Is it plugged in and awake? Pick a port in 02 by hand if it has another name.`];
  const ident = d.identityReply ? ' Stock answered the identity request, so SysEx does reach the device.' : d.count.out.IDENTITY ? ' No identity reply either.' : ' Try identity? to see whether SysEx reaches the device at all.';
  if (!d.hello) return ['bad', `no HELLO_REPLY after ${d.helloSent} HELLO: this OS has no mirror, or its SysEx hook isn't running.${ident}`];
  if (d.hello.protocol !== P.PROTOCOL) return ['bad', `device speaks protocol v${d.hello.protocol}, the app v${P.PROTOCOL}`];
  if (!d.started && !d.frames.n) return ['ok', `mirror answered: "${d.hello.build}". Press start.`];
  if (d.started && !d.frames.n) return ['warn', `START sent, no FRAME yet${s.quiet != null ? ` (last message ${s.quiet.toFixed(1)} s ago)` : ''}: the present hook may not be running.`];
  if (s.quiet > 2.5) return ['warn', `stream went quiet ${s.quiet.toFixed(1)} s ago${d.stopped.length ? ` (STOPPED: ${d.stopped.at(-1)})` : ''}.`];
  return ['ok', `streaming: ${s.fps} frames/s (${s.changed} with tiles), ${s.tilesPerS} tiles/s, ${s.kbps.toFixed(0)} kB/s, arrival jitter ${s.jitter.toFixed(0)} ms, ${d.frames.gaps} seq gaps, ${d.frames.short} short frames.`];
}
function counters(s) {
  const f = d.frames, rows = [
    ['frames received', f.n], ['frames/s (with tiles)', `${s.fps} (${s.changed})`], ['tiles/s', s.tilesPerS], ['kB/s in', s.kbps.toFixed(1)],
    ['seq gaps', f.gaps], ['short frames (tiles lost)', f.short], ['incomplete (over budget)', f.incomplete], ['device-dropped (USB busy)', f.dropped],
    ['arrival jitter 10 s (ms)', s.jitter.toFixed(1)], ['device ms per wall ms', s.clock], ['last message (s ago)', s.quiet == null ? '–' : s.quiet.toFixed(1)],
    ['STOPPED', d.stopped.join(', ') || '–'], ['bytes in / out', `${d.count.bytesIn} / ${d.count.bytesOut}`],
    ...Object.entries(d.count.in).map(([k, v]) => ['← ' + k, v]), ...Object.entries(d.count.out).map(([k, v]) => ['→ ' + k, v]),
  ];
  return rows;
}
function render() {
  const s = stats(), [cls, text] = verdict(s);
  $('#verdict').className = cls; $('#verdict').textContent = text;
  $('#counts').innerHTML = counters(s).map(([k, v]) => `<tr><th>${k}</th><td class="n">${esc(v)}</td></tr>`).join('');
  if (logDirty && !$('#pause').checked) drawLog();
}
function drawLog() {
  logDirty = false;
  const hide = $('#hideTiles').checked, box = $('#log');
  const lines = (hide ? d.log.filter(l => !l.tiles) : d.log).slice(-LOG_SHOWN);
  const atEnd = box.scrollTop + box.clientHeight >= box.scrollHeight - 8;
  box.innerHTML = lines.map(l => `<div class="${l.cls}">${ms(l.t)} ${l.dir} ${String(l.len).padStart(4)}  ${esc(l.summary)}${l.raw ? '\n' + ' '.repeat(17) + l.raw : ''}</div>`).join('');
  if (atEnd) box.scrollTop = box.scrollHeight;
}
const fbCanvas = $('#fb'), fbG = fbCanvas.getContext('2d'), img = fbG.createImageData(480, 224);
function drawFb() {
  requestAnimationFrame(drawFb);
  if (!fbDirty) return; fbDirty = false;
  const lut = pixelLut(d.order), fb = dec.front, px = img.data;
  for (let i = 0, o = 0; i < fb.length; i++, o += 4) {
    const c = lut ? lut[fb[i]] : fb[i], r = c >> 11, g = (c >> 5) & 63, b = c & 31;
    px[o] = (r << 3) | (r >> 2); px[o + 1] = (g << 2) | (g >> 4); px[o + 2] = (b << 3) | (b >> 2); px[o + 3] = 255;
  }
  fbG.putImageData(img, 0, 0);
}
requestAnimationFrame(drawFb);
$('#order').onchange = e => { d.order = e.target.value; fbDirty = true; };
$('#hideTiles').onchange = $('#pause').onchange = () => { logDirty = true; };

function report() {
  const s = stats(), [, text] = verdict(s), txt = el => [...$(el).querySelectorAll('tr')].map(r => [...r.children].map(c => c.textContent.trim()).join('  ')).join('\n');
  const lines = d.log.filter(l => !l.tiles).slice(-80).map(l => `${ms(l.t)} ${l.dir} ${l.len} ${l.summary}${l.raw ? ' | ' + l.raw : ''}`);
  return [`xy/screen diagnostics ${new Date().toISOString()}`, `verdict: ${text}`, '', '[environment]', txt('#env'), '', '[ports]', txt('#ports'),
    '', '[hello]', $('#hello').textContent, '', '[device cost]', $('#cost').textContent, '', '[counters]', counters(s).map(r => r.join('  ')).join('\n'), '', '[log, no TILES, last 80]', ...lines].join('\n');
}
$('#copy').onclick = async () => { try { await navigator.clipboard.writeText(report()); note('report copied to the clipboard'); } catch (e) { note('copy failed: ' + e.message); } };
$('#save').onclick = () => {
  const body = report() + '\n\n[full log]\n' + d.log.map(l => `${ms(l.t)} ${l.dir} ${l.len} ${l.summary}${l.raw ? ' | ' + l.raw : ''}`).join('\n');
  const a = document.createElement('a'); a.href = URL.createObjectURL(new Blob([body], { type: 'text/plain' }));
  a.download = `xyscreen-diag-${new Date().toISOString().replace(/[:T]/g, '-').slice(0, 19)}.txt`; a.click();
};
d.report = report;

$('#goDevice').onclick = () => connect('device');
$('#goSim').onclick = () => connect('sim');
showEnv(); showPorts(); render();
setInterval(render, 250);
if (new URLSearchParams(location.search).get('source') === 'sim') connect('sim');

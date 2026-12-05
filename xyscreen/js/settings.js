// Settings: defaults ← localStorage ← URL params (URL wins for this load and is not saved).
const KEY = 'xyscreen.settings.v1';

export const DEFAULTS = {
  source: 'sim', look: 'crisp', pixel: 'rgb', budget: 0, whole: true, amount: 0.6, scale: 'int', view: 'screen', maxFps: 60, notes: true,
  scope: 'wave', scopeOn: true, monitor: true, volume: 1, audioDevice: null, page: '#0a0a0b',
  obs: false, obsBg: 'transparent', recFormat: 'webm', recFace: false, recBg: true, recHeight: 1080,
  pngScale: 2, gifSeconds: 6, gifScale: 1, codes: {}, simLoss: 0, panel: true, layer: 'play',
  fx: { shake: 0, skew: 0, zoom: 0, hue: 0, invert: 0, scan: 0, bgBright: 0, bgBlur: 0, bgZoom: 0, bgSat: 0 },
};

const URL_KEYS = { source: String, pixel: String, look: String, amount: Number, scale: String, view: String, fps: Number, notes: Boolean,
  scope: String, obs: Boolean, bg: String, panel: Boolean, audio: Boolean };

export function loadSettings(search = location.search) {
  let saved = {};
  try { saved = JSON.parse(localStorage.getItem(KEY)) || {}; } catch {}
  const s = { ...structuredClone(DEFAULTS), ...saved, fx: { ...DEFAULTS.fx, ...(saved.fx || {}) } };
  const url = {}, q = new URLSearchParams(search);
  for (const [k, type] of Object.entries(URL_KEYS)) {
    if (!q.has(k)) continue;
    const v = q.get(k);
    url[k] = type === Boolean ? !['0', 'false', 'no', 'off'].includes(v) : type === Number ? +v : v;
  }
  if ('fps' in url) url.maxFps = url.fps, delete url.fps;
  if ('bg' in url) url.obsBg = url.bg === 'chroma' ? '#00ff00' : url.bg, delete url.bg;
  for (const k of Object.keys(DEFAULTS.fx)) if (q.has(k)) (url.fx ||= { ...s.fx })[k] = +q.get(k);
  const live = { ...s, ...url };
  live.save = () => {
    const out = {};
    for (const k of Object.keys(DEFAULTS)) if (!(k in url) || k === 'fx') out[k] = live[k];
    if (url.fx) out.fx = s.fx;   // URL fx were for this load only
    localStorage.setItem(KEY, JSON.stringify(out));
  };
  live.fromUrl = url;
  return live;
}

/** The URL for the current look, for OBS browser sources. */
export function streamUrl(s, base = location.origin + location.pathname) {
  const q = new URLSearchParams({ obs: 1, source: s.source, look: s.look, amount: s.amount, scale: s.scale, view: s.view,
    notes: s.notes ? 1 : 0, bg: s.obsBg === '#00ff00' ? 'chroma' : s.obsBg });
  for (const [k, v] of Object.entries(s.fx)) if (v) q.set(k, v);
  return base + '?' + q;
}

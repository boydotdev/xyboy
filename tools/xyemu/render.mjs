// Display frame -> SVG, mirroring the builder preview's graphics mapping in src/app.js
// (drawing frames: the retained-node class `st`; segment frames: `SegmentArtwork`), without a
// DOM. PNG rasterisation shells out to ImageMagick (`magick`), the only rasteriser on the Mini.
import { execFileSync } from 'node:child_process';

// ---------------------------------------------------------------- tiny SVG/XML tree
export function parseXml(src) {
  const root = { name: '#root', attrs: [], children: [] };
  const stack = [root];
  const re = /<!--[\s\S]*?-->|<\/([\w:-]+)\s*>|<([\w:-]+)((?:\s+[\w:-]+\s*=\s*"[^"]*")*)\s*(\/?)>|([^<]+)/g;
  let m;
  while ((m = re.exec(src))) {
    if (m[0].startsWith('<!--')) continue;
    const top = stack[stack.length - 1];
    if (m[1]) { if (stack.length > 1) stack.pop(); continue; }
    if (m[2]) {
      const attrs = [...m[3].matchAll(/([\w:-]+)\s*=\s*"([^"]*)"/g)].map(([, k, v]) => [k, v]);
      const el = { name: m[2], attrs, children: [] };
      top.children.push(el);
      if (!m[4]) stack.push(el);
      continue;
    }
    if (m[5].trim()) top.children.push({ name: '#text', text: m[5] });
  }
  return root;
}
const attr = (el, k) => el.attrs.find(([n]) => n === k)?.[1] ?? null;
const setAttr = (el, k, v) => { const a = el.attrs.find(([n]) => n === k); if (a) a[1] = String(v); else el.attrs.push([k, String(v)]); };
const esc = (s) => s.replace(/&/g, '&amp;').replace(/</g, '&lt;').replace(/"/g, '&quot;');
export function serialize(el) {
  if (el.name === '#text') return esc(el.text);
  const inner = el.children.map(serialize).join('');
  if (el.name === '#root') return inner;
  const a = el.attrs.map(([k, v]) => ` ${k}="${esc(v)}"`).join('');
  return inner ? `<${el.name}${a}>${inner}</${el.name}>` : `<${el.name}${a}/>`;
}
function index(tree) {
  const ids = new Map();
  const walk = (el) => { for (const c of el.children || []) { const id = c.attrs && attr(c, 'id'); if (id) ids.set(id, c); walk(c); } };
  walk(tree);
  return ids;
}

const K = (v) => String(Math.round((v / 1024) * 1e3) / 1e3);
const KEEP = new Set(['id', 'd', 'cx', 'cy', 'r', 'transform', 'fill', 'stroke', 'stroke-width', 'stroke-linejoin']);
const SEG_ELEMENTS = new Set(['g', 'rect', 'circle', 'ellipse', 'line', 'polyline', 'polygon', 'path', 'text']);
const SEG_ATTRS = new Set('id.d.x.y.width.height.cx.cy.r.rx.ry.x1.y1.x2.y2.points.fill.stroke.stroke-width.stroke-linejoin.stroke-linecap.stroke-miterlimit.transform.font-family.font-size.text-anchor'.split('.'));

// Drawing frames: per path [key, x0, y0, ...] then per node [x, y, scale, palette, paint].
export class DrawingArtwork {
  constructor(artwork, g) {
    const ids = index(parseXml(artwork));
    const leaf = (id) => { const el = ids.get(id); if (!el || !['path', 'circle'].includes(el.name)) throw new Error('missing drawing leaf ' + id); return el; };
    this.points = g.points;
    this.frameWords = g.paths.length * (1 + 2 * g.points) + 5 * g.nodes.length;
    this.palette = g.palette.map((id) => { const el = leaf(id); return { fill: attr(el, 'fill'), stroke: attr(el, 'stroke'), width: Number(attr(el, 'stroke-width')) }; });
    this.fillable = g.nodes.map((id) => (attr(leaf(id), 'fill') || 'none') !== 'none');
    this.nodes = g.nodes.map((id) => { const el = leaf(id); return { name: el.name, attrs: el.attrs.filter(([k]) => KEEP.has(k)).map(([k, v]) => [k, v]), children: [] }; });
    this.order = [...ids.keys()].map((id) => g.nodes.indexOf(id)).filter((i) => i >= 0);
    this.paths = g.paths.map((i) => this.nodes[i]);
    this.keys = g.paths.map(() => 0);
  }
  apply(f) {
    if (f.length !== this.frameWords) throw new Error(`drawing frame has ${f.length} words, expected ${this.frameWords}`);
    const stride = 1 + 2 * this.points;
    this.paths.forEach((p, n) => {
      const base = n * stride;
      if (this.keys[n] === f[base]) return;
      const d = [];
      for (let t = 0; t < this.points; t++) d.push(`${t ? 'L' : 'M'}${K(f[base + 1 + 2 * t])} ${K(f[base + 2 + 2 * t])}`);
      setAttr(p, 'd', d.join(' ') + ' Z');
      this.keys[n] = f[base];
    });
    this.nodes.forEach((el, n) => {
      const o = this.paths.length * stride + n * 5, [x, y, s, pal, paint] = f.subarray(o, o + 5);
      setAttr(el, 'transform', `matrix(${K(s)} 0 0 ${K(s)} ${K(x)} ${K(y)})`);
      if (paint) {
        const p = this.palette[pal];
        if (!p) throw new Error(`palette index ${pal} out of range`);
        setAttr(el, 'stroke', p.stroke); setAttr(el, 'stroke-width', p.width); setAttr(el, 'stroke-linejoin', 'round');
        if (paint === 2 && this.fillable[n]) setAttr(el, 'fill', p.fill);
      }
    });
  }
  svgBody() { return `<g data-opxy-display="cpp">${this.order.map((i) => serialize(this.nodes[i])).join('')}</g>`; }
}

// Segment frames: chars-word bitmasks, label text, key word, dial cos/sin pairs.
export class SegmentArtwork {
  constructor(artwork, g) {
    const tree = parseXml(artwork);
    const ids = new Map();
    const copy = (el) => ({
      name: el.name, attrs: el.attrs.filter(([k]) => SEG_ATTRS.has(k)).map(([k, v]) => [k, v]),
      children: el.name === 'text' ? el.children.filter((c) => c.name === '#text') : el.children.filter((c) => SEG_ELEMENTS.has(c.name)).map(copy),
    });
    this.root = { name: 'g', attrs: [], children: tree.children.filter((c) => SEG_ELEMENTS.has(c.name)).map(copy) };
    const walk = (el) => { for (const c of el.children || []) { if (c.attrs) { const id = attr(c, 'id'); if (id) ids.set(id, c); } walk(c); } };
    walk(this.root);
    this.characters = g.nodes.length / 14;
    const paint = (pair) => pair.map((id) => { const el = ids.get(id); return { fill: attr(el, 'fill'), stroke: attr(el, 'stroke'), width: attr(el, 'stroke-width') }; });
    this.layers = [[g.nodes, g.palette], ...g.glow.map((l, i) => [l, g.glowPalette[i]])].map(([nodes, pal]) => ({ nodes: nodes.map((id) => ids.get(id)), paint: paint(pal) }));
    this.dials = g.dials.map((id) => {
      const el = ids.get(id), m = /^matrix\(1 0 0 1 ([-+\d.]+) ([-+\d.]+)\)$/.exec(attr(el, 'transform') || '');
      if (!m) throw new Error('dial needs a translation-only pose');
      return { el, x: m[1], y: m[2] };
    });
    this.label = g.label ? ids.get(g.label) : null;
  }
  apply(f) {
    const u = Uint32Array.from(f), c = this.characters;
    this.dials.forEach((d, n) => {
      const cs = u[c + 13 + 2 * n] | 0, sn = u[c + 14 + 2 * n] | 0;
      const [a, o] = cs || sn ? [cs / 1024, sn / 1024] : [1, 0];
      setAttr(d.el, 'transform', `matrix(${a} ${o} ${-o} ${a} ${d.x} ${d.y})`);
    });
    for (const layer of this.layers)
      layer.nodes.forEach((el, n) => {
        const p = layer.paint[u[Math.floor(n / 14)] & (32768 >>> n % 14) ? 0 : 1];
        setAttr(el, 'fill', p.fill); setAttr(el, 'stroke', p.stroke); setAttr(el, 'stroke-width', p.width);
      });
    if (this.label) {
      const bytes = Buffer.from(u.buffer, u.byteOffset + 4 * c, 16), z = bytes.indexOf(0);
      this.label.children = [{ name: '#text', text: bytes.subarray(0, z < 0 ? 16 : z).toString('utf8') }];
    }
  }
  svgBody() { return serialize(this.root); }
}

export function makeArtwork(machine) {
  const g = machine.m.preview?.graphics;
  if (!g || !machine.m.artwork) return null;
  return g.kind === 'segments' ? new SegmentArtwork(machine.m.artwork, g) : new DrawingArtwork(machine.m.artwork, g);
}
export const svgDocument = (body) =>
  `<svg xmlns="http://www.w3.org/2000/svg" width="480" height="224" viewBox="0 0 480 224"><rect width="480" height="224" fill="#000000"/>${body}</svg>`;

let magick;
export function svgToPng(svgFile, pngFile) {
  if (magick === undefined) {
    try { execFileSync('magick', ['-version'], { stdio: 'ignore' }); magick = true; } catch { magick = false; }
  }
  if (!magick) return false;
  execFileSync('magick', ['-background', 'black', '-density', '96', svgFile, pngFile], { stdio: ['ignore', 'ignore', 'pipe'] });
  return true;
}

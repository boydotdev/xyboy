// WebGL2 renderer: the RGB565 framebuffer goes up as-is (RGB565 texture), cropped to the visible
// rect from HELLO_REPLY. Looks: crisp (nearest, pixel-exact), glow (two-level bloom) and panel
// (LCD cells, subpixel stripes, halo, glass). Integer or fit scaling in device pixels.
import { WIDTH, HEIGHT } from './proto.js';

// Pixel order as stored on the device. Spec: RGB565, red high (medium confidence until seen on a
// device), so the app can reinterpret it live: 'bgr' swaps red/blue, 'swap' swaps the two bytes.
export const PIXEL_ORDERS = ['rgb', 'bgr', 'swap'];
const luts = {};
export function pixelLut(order) {
  if (!order || order === 'rgb') return null;
  if (luts[order]) return luts[order];
  const t = luts[order] = new Uint16Array(65536);
  for (let c = 0; c < 65536; c++) t[c] = order === 'bgr' ? ((c & 31) << 11) | (c & 0x7e0) | (c >> 11) : ((c & 255) << 8) | (c >> 8);
  return t;
}
/** Device framebuffer → RGB565 as the GPU reads it (a copy when the order isn't plain rgb). */
export function toRGB565(fb, order, out) {
  const lut = pixelLut(order);
  if (!lut) return fb;
  out ||= new Uint16Array(fb.length);
  for (let i = 0; i < fb.length; i++) out[i] = lut[fb[i]];
  return out;
}

const VS = `#version 300 es
in vec2 p; out vec2 uv;
void main() { uv = p * .5 + .5; gl_Position = vec4(p, 0, 1); }`;

const HEAD = `#version 300 es
precision highp float;
in vec2 uv; out vec4 o;
uniform sampler2D src; uniform vec4 vis; uniform vec2 tex;`;
// Source texel lookup in visible-rect space (y down like the device).
const FETCH = `
vec3 px(vec2 q) { // q in visible pixels
  q = clamp(q, vec2(0), vis.zw - 1.);
  return texelFetch(src, ivec2(q + vis.xy), 0).rgb;
}
vec2 visPos(vec2 uv) { return vec2(uv.x, 1. - uv.y) * vis.zw; }`;

const FS_CRISP = HEAD + FETCH + `
void main() { o = vec4(px(floor(visPos(uv))), 1); }`;

// Separable 9-tap gaussian; dir in source pixels, reading a plain texture (bloom levels).
const FS_BLUR = `#version 300 es
precision highp float;
in vec2 uv; out vec4 o; uniform sampler2D img; uniform vec2 dir; uniform float first; uniform sampler2D src; uniform vec4 vis;
vec3 s(vec2 q) {
  if (first > .5) { vec2 v = vec2(q.x, 1. - q.y) * vis.zw; v = clamp(v, vec2(0), vis.zw - 1.); vec3 c = texelFetch(src, ivec2(v + vis.xy), 0).rgb; return c * c; }
  return texture(img, q).rgb;
}
void main() {
  vec3 c = s(uv) * .2270270270;
  c += (s(uv + dir * 1.3846153846) + s(uv - dir * 1.3846153846)) * .3162162162;
  c += (s(uv + dir * 3.2307692308) + s(uv - dir * 3.2307692308)) * .0702702703;
  o = vec4(c, 1);
}`;

const FS_GLOW = HEAD + FETCH + `
uniform sampler2D b1; uniform sampler2D b2; uniform float amount;
void main() {
  vec3 base = px(floor(visPos(uv)));
  vec3 bloom = texture(b1, uv).rgb * .6 + texture(b2, uv).rgb * .9;
  o = vec4(base + sqrt(bloom) * amount * .55 + bloom * amount * .5, 1);
}`;

const FS_PANEL = HEAD + FETCH + `
uniform sampler2D b1; uniform sampler2D b2; uniform float amount; uniform vec2 out_px;
void main() {
  vec2 q = visPos(uv), cell = fract(q), id = floor(q);
  vec3 c = px(id);
  float scale = out_px.x / vis.z;                       // output pixels per source pixel
  float gap = clamp((scale - 2.) / 6., 0., 1.);         // cells only once there's room
  vec2 e = smoothstep(vec2(0.), vec2(.14), cell) * smoothstep(vec2(0.), vec2(.14), 1. - cell);
  float mask = mix(1., e.x * e.y * .9 + .1, gap * .85);
  vec3 stripe = vec3(smoothstep(.0,.33,cell.x)*(1.-smoothstep(.33,.4,cell.x)),
                     smoothstep(.33,.4,cell.x)*(1.-smoothstep(.62,.7,cell.x)),
                     smoothstep(.62,.7,cell.x));
  vec3 sub = mix(vec3(1), stripe * 2.2 + .25, gap * .22);
  vec3 lit = c * mask * sub;
  vec3 bloom = texture(b1, uv).rgb * .5 + texture(b2, uv).rgb * .8;
  vec3 col = vec3(.018, .02, .024) + lit * .96 + sqrt(bloom) * amount * .28;
  vec2 d = uv - .5;
  col *= 1. - dot(d, d) * .55;                          // falloff toward the bezel
  col += vec3(.035, .037, .04) * smoothstep(.15, 1., uv.y + uv.x * .35 - .35) * (1. - uv.y * .3);  // glass sheen
  o = vec4(col, 1);
}`;

export class Display {
  constructor(canvas) {
    this.canvas = canvas;
    const gl = this.gl = canvas.getContext('webgl2', { antialias: false, alpha: true, premultipliedAlpha: false, preserveDrawingBuffer: true });
    if (!gl) throw new Error('WebGL2 unavailable');
    this.look = 'crisp'; this.amount = 0.6; this.visible = [0, 2, 480, 220]; this.dirty = true; this.order = 'rgb';
    this.last = null; this.scratch = new Uint16Array(WIDTH * HEIGHT);
    this.tex = gl.createTexture();
    gl.bindTexture(gl.TEXTURE_2D, this.tex);
    gl.pixelStorei(gl.UNPACK_ALIGNMENT, 2);
    gl.texImage2D(gl.TEXTURE_2D, 0, gl.RGB565, WIDTH, HEIGHT, 0, gl.RGB, gl.UNSIGNED_SHORT_5_6_5, new Uint16Array(WIDTH * HEIGHT));
    for (const [k, v] of [[gl.TEXTURE_MIN_FILTER, gl.NEAREST], [gl.TEXTURE_MAG_FILTER, gl.NEAREST], [gl.TEXTURE_WRAP_S, gl.CLAMP_TO_EDGE], [gl.TEXTURE_WRAP_T, gl.CLAMP_TO_EDGE]]) gl.texParameteri(gl.TEXTURE_2D, k, v);
    const buf = this.buf = gl.createBuffer(); gl.bindBuffer(gl.ARRAY_BUFFER, buf);
    gl.bufferData(gl.ARRAY_BUFFER, new Float32Array([-1, -1, 1, -1, -1, 1, 1, 1]), gl.STATIC_DRAW);
    this.progs = { crisp: this.prog(FS_CRISP), glow: this.prog(FS_GLOW), panel: this.prog(FS_PANEL), blur: this.prog(FS_BLUR) };
    this.levels = [this.fbo(240, 110), this.fbo(240, 110), this.fbo(120, 55), this.fbo(120, 55)];
  }
  prog(fs) {
    const gl = this.gl, p = gl.createProgram();
    for (const [type, src] of [[gl.VERTEX_SHADER, VS], [gl.FRAGMENT_SHADER, fs]]) {
      const s = gl.createShader(type); gl.shaderSource(s, src); gl.compileShader(s);
      if (!gl.getShaderParameter(s, gl.COMPILE_STATUS)) throw new Error(gl.getShaderInfoLog(s));
      gl.attachShader(p, s);
    }
    gl.bindAttribLocation(p, 0, 'p'); gl.linkProgram(p);
    if (!gl.getProgramParameter(p, gl.LINK_STATUS)) throw new Error(gl.getProgramInfoLog(p));
    const u = {}; const n = gl.getProgramParameter(p, gl.ACTIVE_UNIFORMS);
    for (let i = 0; i < n; i++) { const a = gl.getActiveUniform(p, i); u[a.name] = gl.getUniformLocation(p, a.name); }
    return { p, u };
  }
  fbo(w, h) {
    const gl = this.gl, t = gl.createTexture();
    gl.bindTexture(gl.TEXTURE_2D, t);
    gl.texImage2D(gl.TEXTURE_2D, 0, gl.RGBA8, w, h, 0, gl.RGBA, gl.UNSIGNED_BYTE, null);
    for (const [k, v] of [[gl.TEXTURE_MIN_FILTER, gl.LINEAR], [gl.TEXTURE_MAG_FILTER, gl.LINEAR], [gl.TEXTURE_WRAP_S, gl.CLAMP_TO_EDGE], [gl.TEXTURE_WRAP_T, gl.CLAMP_TO_EDGE]]) gl.texParameteri(gl.TEXTURE_2D, k, v);
    const f = gl.createFramebuffer(); gl.bindFramebuffer(gl.FRAMEBUFFER, f);
    gl.framebufferTexture2D(gl.FRAMEBUFFER, gl.COLOR_ATTACHMENT0, gl.TEXTURE_2D, t, 0);
    return { f, t, w, h };
  }
  /** Upload a device framebuffer (Uint16Array 480×224, row-major RGB565). */
  upload(fb) {
    const gl = this.gl;
    this.last = fb;
    gl.bindTexture(gl.TEXTURE_2D, this.tex);
    gl.texSubImage2D(gl.TEXTURE_2D, 0, 0, 0, WIDTH, HEIGHT, gl.RGB, gl.UNSIGNED_SHORT_5_6_5, toRGB565(fb, this.order, this.scratch));
    this.dirty = true;
  }
  setOrder(order) { if (order === this.order) return; this.order = order; if (this.last) this.upload(this.last); }
  setVisible(v) { this.visible = v; this.dirty = true; }
  /** Size the canvas: mode 'int' = largest integer device-pixel scale, 'fit' = fill (keeps aspect). */
  layout(availW, availH, mode = 'int', dpr = devicePixelRatio || 1) {
    const [, , w, h] = this.visible;
    const fit = Math.min(availW * dpr / w, availH * dpr / h);
    // Integer when there's room for at least 1×; a window smaller than the panel falls back to fit.
    const k = mode === 'int' && fit >= 1 ? Math.floor(fit) : Math.max(0.25, fit);
    const pw = Math.round(w * k), ph = Math.round(h * k);
    if (this.canvas.width !== pw || this.canvas.height !== ph) { this.canvas.width = pw; this.canvas.height = ph; this.dirty = true; }
    this.canvas.style.width = pw / dpr + 'px'; this.canvas.style.height = ph / dpr + 'px';
    this.scale = k;
    return { w: pw / dpr, h: ph / dpr, k };
  }
  draw(force = false) {
    if (!this.dirty && !force) return;
    this.dirty = false;
    const gl = this.gl, vis = this.visible;
    gl.bindBuffer(gl.ARRAY_BUFFER, this.buf);
    gl.enableVertexAttribArray(0); gl.vertexAttribPointer(0, 2, gl.FLOAT, false, 0, 0);
    gl.activeTexture(gl.TEXTURE0); gl.bindTexture(gl.TEXTURE_2D, this.tex);
    const fx = this.look !== 'crisp';
    if (fx) {
      const [a, b, c, d] = this.levels, B = this.progs.blur;
      gl.useProgram(B.p);
      gl.uniform1i(B.u.src, 0); gl.uniform1i(B.u.img, 1); gl.uniform4f(B.u.vis, ...vis);
      const pass = (from, to, dx, dy, first) => {
        gl.bindFramebuffer(gl.FRAMEBUFFER, to.f); gl.viewport(0, 0, to.w, to.h);
        gl.activeTexture(gl.TEXTURE1); gl.bindTexture(gl.TEXTURE_2D, from ? from.t : null);
        gl.uniform1f(B.u.first, first ? 1 : 0); gl.uniform2f(B.u.dir, dx / to.w, dy / to.h);
        gl.drawArrays(gl.TRIANGLE_STRIP, 0, 4);
      };
      pass(null, a, 1, 0, true); pass(a, b, 0, 1, false);    // level 1: half res
      pass(b, c, 1.5, 0, false); pass(c, d, 0, 1.5, false);  // level 2: quarter res, wider
      gl.activeTexture(gl.TEXTURE1); gl.bindTexture(gl.TEXTURE_2D, b.t);
      gl.activeTexture(gl.TEXTURE2); gl.bindTexture(gl.TEXTURE_2D, d.t);
      gl.activeTexture(gl.TEXTURE0);
    }
    const P = this.progs[this.look] || this.progs.crisp;
    gl.bindFramebuffer(gl.FRAMEBUFFER, null); gl.viewport(0, 0, this.canvas.width, this.canvas.height);
    gl.useProgram(P.p);
    gl.uniform1i(P.u.src, 0); gl.uniform4f(P.u.vis, ...vis);
    if (P.u.b1) { gl.uniform1i(P.u.b1, 1); gl.uniform1i(P.u.b2, 2); gl.uniform1f(P.u.amount, this.amount); }
    if (P.u.out_px) gl.uniform2f(P.u.out_px, this.canvas.width, this.canvas.height);
    gl.drawArrays(gl.TRIANGLE_STRIP, 0, 4);
  }
}

/** Exact visible pixels as RGBA8 (for PNG/GIF), expanding 565 like the GPU does (bit replication). */
export function visibleRGBA(fb, vis, out = new Uint8ClampedArray(vis[2] * vis[3] * 4), order = 'rgb') {
  const [x0, y0, w, h] = vis, lut = pixelLut(order);
  let o = 0;
  for (let y = 0; y < h; y++) for (let x = 0; x < w; x++) {
    let c = fb[(y0 + y) * WIDTH + x0 + x]; if (lut) c = lut[c];
    const r = c >> 11, g = (c >> 5) & 63, b = c & 31;
    out[o++] = (r << 3) | (r >> 2); out[o++] = (g << 2) | (g >> 4); out[o++] = (b << 3) | (b >> 2); out[o++] = 255;
  }
  return out;
}

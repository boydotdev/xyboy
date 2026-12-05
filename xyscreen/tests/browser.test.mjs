// Browser tests against the simulator (run by `bin/xyscreen test`). Each test drives the real app in
// Chromium; the simulated OP-XY encodes with the same proto.js the firmware vectors pin, so these
// check the app end to end: link, decoder, display, input, loss/resync, reconnect, capture, replay.
import fs from 'node:fs';
import path from 'node:path';

export async function run({ pw, base, shots }) {
  const browser = await pw.chromium.launch({ args: ['--autoplay-policy=no-user-gesture-required', '--use-fake-ui-for-media-stream', '--use-fake-device-for-media-stream', '--enable-unsafe-swiftshader'] });
  const results = [];
  const test = async (name, fn) => {
    const ctx = await browser.newContext({ viewport: { width: 1440, height: 900 }, deviceScaleFactor: 1, acceptDownloads: true });
    const page = await ctx.newPage(), errors = [];
    page.on('pageerror', e => errors.push(String(e)));
    page.on('console', m => m.type() === 'error' && !/favicon|Failed to load resource/.test(m.text()) && errors.push(m.text()));
    const t0 = Date.now();
    try {
      await fn(page);
      if (errors.length) throw new Error('page errors: ' + errors.join(' | '));
      results.push([true, name, Date.now() - t0]); console.log(`ok   ${name} (${Date.now() - t0} ms)`);
    } catch (e) { results.push([false, name]); console.log(`FAIL ${name}\n     ${e.message.split('\n')[0]}`); }
    await ctx.close();
  };
  const shot = async (page, name, opts = {}) => { if (shots) { fs.mkdirSync(shots, { recursive: true }); await page.screenshot({ path: path.join(shots, name + '.png'), ...opts }); } };
  const open = async (page, q = '') => {
    await page.addInitScript(() => localStorage.clear());
    await page.goto(base + (q ? '?' + q : ''));
    await page.waitForFunction(() => window.xyscreen?.link.state === 'streaming', null, { timeout: 8000 });
    await page.waitForFunction(() => Object.keys(window.xyscreen.sim.device.clipFrames).length >= 5, null, { timeout: 8000 });
  };
  // front buffer equals what the device last queued, on the visible rows (after the link settles)
  const exact = page => page.evaluate(async () => {
    const { link, sim } = window.xyscreen;
    for (let i = 0; i < 60; i++) {
      await new Promise(r => setTimeout(r, 50));
      const a = link.decoder.front, b = sim.device.mirror.sent;
      let diff = 0; for (let k = 480 * 2; k < 480 * 222; k++) if (a[k] !== b[k]) diff++;
      if (!diff) return 0;
      if (i === 59) return diff;
    }
  });
  const assert = (c, m) => { if (!c) throw new Error(m); };

  await test('boots on the simulator: hello, START, live stream at the requested rate', async page => {
    await open(page);
    await page.evaluate(() => { window.xyscreen.sim.device.track = 2; });   // Reese moves every frame
    await page.waitForTimeout(1500);
    const s = await page.evaluate(() => ({ ...window.xyscreen.link.stats, hello: window.xyscreen.link.hello, status: document.querySelector('#status .txt').textContent }));
    assert(s.hello?.protocol === 1 && s.hello.visible.join() === '0,2,480,220', 'hello reply parsed');
    assert(s.fps >= 45, 'fps ' + s.fps);   // device presents at 60.06 Hz, max_fps 60
    assert(/live/.test(s.status), 'status ' + s.status);
    await shot(page, 'app-screen');
  });

  await test('decoder is pixel-exact against the device framebuffer, and the GL canvas shows exactly those pixels', async page => {
    await open(page);
    assert(await exact(page) === 0, 'front != device (moving machine clip)');
    const r = await page.evaluate(async () => {
      const { display, link, sim } = window.xyscreen;
      sim.device.page = 'mixer'; sim.device.track = 2;     // a still stock page, so the GL readback is stable
      await new Promise(r => setTimeout(r, 400));
      display.draw(true);
      const gl = display.gl, w = gl.canvas.width, h = gl.canvas.height, k = display.scale, px = new Uint8Array(w * h * 4);
      gl.readPixels(0, 0, w, h, gl.RGBA, gl.UNSIGNED_BYTE, px);
      let bad = 0;
      for (let y = 0; y < 220; y += 3) for (let x = 0; x < 480; x += 3) {
        const c = link.decoder.front[(y + 2) * 480 + x], R = c >> 11, G = (c >> 5) & 63, B = c & 31;
        const exp = [(R << 3) | (R >> 2), (G << 2) | (G >> 4), (B << 3) | (B >> 2)];
        const o = ((h - 1 - (y * k + (k >> 1))) * w + x * k + (k >> 1)) * 4;
        if (Math.abs(px[o] - exp[0]) > 1 || Math.abs(px[o + 1] - exp[1]) > 1 || Math.abs(px[o + 2] - exp[2]) > 1) bad++;
      }
      return { bad, k, w, h };
    });
    assert(Number.isInteger(r.k) && r.w === 480 * r.k, 'integer scale ' + JSON.stringify(r));
    assert(r.bad === 0, `${r.bad} GL pixels differ`);
  });

  await test('busy screen under the 16 KiB frame budget: no tile starves, picture converges', async page => {
    await open(page);
    const r = await page.evaluate(async () => {
      const { sim } = window.xyscreen, d = sim.device;
      d.track = 0; await new Promise(r => setTimeout(r, 300));
      d.track = 2;                                    // full-screen change while Reese churns every frame
      let worst = 0;
      for (let i = 0; i < 40; i++) { await new Promise(r => setTimeout(r, 25)); worst = Math.max(worst, d.mirror.maxPendingAge()); }
      return { worst };
    });
    assert(r.worst < 12, 'a tile waited ' + r.worst + ' frames');
    // freeze the screen: what's shown must become exactly what the device draws
    const diff = await page.evaluate(async () => {
      const { sim, link } = window.xyscreen, d = sim.device;
      d.page = 'tempo'; d.playing = false;
      await new Promise(r => setTimeout(r, 600));
      let n = 0; for (let k = 480 * 2; k < 480 * 222; k++) if (link.decoder.front[k] !== d.fb[k]) n++;
      return n;
    });
    assert(diff === 0, diff + ' pixels differ from the device framebuffer');
  });

  await test('keyboard drives the device: tracks, steps, knobs, transport', async page => {
    await open(page);
    await page.keyboard.press('Tab');                       // ctrl layer
    await page.keyboard.press('Digit3');
    await page.keyboard.press('KeyM');                      // mixer
    await page.keyboard.press('Tab');
    await page.keyboard.press('ArrowRight'); await page.keyboard.press('ArrowUp'); await page.keyboard.press('ArrowUp');
    await page.keyboard.press('Space');
    await page.waitForTimeout(150);
    const d = await page.evaluate(() => { const d = window.xyscreen.sim.device; return { track: d.track, page: d.page, mixer: d.mixer[2], playing: d.playing }; });
    assert(d.track === 2, 'track ' + d.track); assert(d.page === 'mixer', 'page ' + d.page);
    assert(Math.abs(d.mixer[2] - (0.65 + 2 / 64)) < 1e-6 || d.mixer > 0.65, 'knob 2 turned the mixer: ' + d.mixer);
    assert(d.playing, 'space = play');
    // every control is reachable from the laptop keyboard (encoders via arrows + `)
    const missing = await page.evaluate(async () => {
      const { controls } = await import('./js/controls.js');
      return controls.filter(c => c.kind === 'key' && !c.key && !c.play && !c.ctrl).map(c => c.id);
    });
    assert(!missing.length, 'unmapped: ' + missing);
  });

  await test('faceplate: clicks, chords and knob drags reach the device; MIDI notes light the keys', async page => {
    await open(page, 'view=device');
    await page.waitForTimeout(300);
    const box = async id => page.locator(`.fp-ctl[data-id="${id}"]`).boundingBox();
    const before = await page.evaluate(() => window.xyscreen.sim.device.stepsOn[0][4]);
    const s5 = await box('step5'); await page.mouse.click(s5.x + s5.width / 2, s5.y + s5.height / 2);
    const k0 = await box('key0'); await page.mouse.move(k0.x + k0.width / 2, k0.y + k0.height - 10); await page.mouse.down();
    await page.waitForTimeout(80);
    const held = await page.evaluate(() => [...window.xyscreen.sim.device.held]);
    const lit = await page.locator('.fp-ctl[data-id="key0"].note').count();
    await shot(page, 'app-device');
    await page.mouse.up();
    const e1 = await box('enc1'); await page.mouse.move(e1.x + e1.width / 2, e1.y + e1.height / 2); await page.mouse.down();
    await page.mouse.move(e1.x + e1.width / 2, e1.y + e1.height / 2 - 60, { steps: 6 }); await page.mouse.up();
    await page.waitForTimeout(100);
    const d = await page.evaluate(() => { const d = window.xyscreen.sim.device; return { step: d.stepsOn[0][4], p0: d.params[0][0], held: d.held.size }; });
    assert(d.step === !before, 'step 5 toggled');
    assert(held.includes(48), 'key held: ' + held); assert(lit === 1, 'note lit the key');
    assert(d.p0 > 0.5, 'drag turned knob 1: ' + d.p0); assert(d.held === 0, 'released');
  });

  await test('lost SysEx: resync via KEYFRAME, then pixel-exact again', async page => {
    await open(page);
    await page.evaluate(() => { const x = window.xyscreen; x.S.simLoss = 0.15; x.sim.device.loss = 0.15; x.sim.device.page = 'seq'; x.sim.device.playing = true; });
    await page.waitForTimeout(2500);
    const r = await page.evaluate(() => window.xyscreen.link.stats.resyncs);
    await page.evaluate(() => { const x = window.xyscreen; x.sim.device.loss = 0; x.sim.device.playing = false; });
    assert(r > 0, 'no resyncs under loss');
    assert(await exact(page) === 0, 'did not heal');
  });

  await test('unplug → searching → replug → streaming again (auto-reconnect)', async page => {
    await open(page);
    await page.evaluate(() => window.xyscreen.sim.unplug());
    await page.waitForFunction(() => window.xyscreen.link.state === 'searching', null, { timeout: 3000 });
    await page.evaluate(() => window.xyscreen.sim.plug());
    await page.waitForFunction(() => window.xyscreen.link.state === 'streaming', null, { timeout: 5000 });
    assert(await exact(page) === 0, 'not exact after reconnect');
  });

  await test('host silence: device stops after 3 s (STOPPED timeout), app recovers', async page => {
    await open(page);
    const stopped = await page.evaluate(async () => {
      const { link, sim } = window.xyscreen;
      clearInterval(link._keep);                       // stop keepalives
      await new Promise(r => setTimeout(r, 3400));
      return !sim.device.streaming;
    });
    assert(stopped, 'device kept streaming without keepalives');
    await page.waitForFunction(() => window.xyscreen.link.state === 'streaming' && window.xyscreen.sim.device.streaming, null, { timeout: 6000 });
  });

  await test('session record → file → replay reproduces the frames', async page => {
    await open(page);
    const r = await page.evaluate(async () => {
      const x = window.xyscreen, { SessionRecorder, readSession, ReplayAccess } = await import('./js/session.js');
      x.sim.device.page = 'machine'; x.sim.device.track = 1;
      const rec = new SessionRecorder(x.link); rec.start();
      const snaps = [];
      const onf = () => snaps.push(x.link.decoder.front.slice());
      x.link.addEventListener('frame', onf);
      await new Promise(r => setTimeout(r, 1200));
      x.link.removeEventListener('frame', onf);
      const blob = rec.stop();
      const s = await readSession(blob);
      // replay offline through a fresh decoder: every committed frame must match a live one
      const P = await import('./js/proto.js'), d = new P.Decoder(); const got = [];
      d.onFrame = () => got.push(d.front.slice());
      for (const [, m] of s.recs) if (m[0] === 0xf0) d.push(m);
      const last = got.at(-1), live = snaps.at(-1);
      let diff = 0; for (let i = 0; i < last.length; i++) if (last[i] !== live[i]) diff++;
      return { size: blob.size, msgs: s.meta.messages, frames: got.length, live: snaps.length, diff };
    });
    assert(r.frames >= r.live && r.diff === 0, JSON.stringify(r));
    // and through the app's replay source
    await page.evaluate(async () => {
      const x = window.xyscreen, rec = new (await import('./js/session.js')).SessionRecorder(x.link); rec.start();
      await new Promise(r => setTimeout(r, 800));
      const f = new File([rec.stop()], 't.xysession');
      const dt = new DataTransfer(); dt.items.add(f);
      const inp = document.querySelector('#sessFile'); inp.files = dt.files; inp.dispatchEvent(new Event('change'));
    });
    await page.waitForFunction(() => window.xyscreen.link.kind === 'replay' && window.xyscreen.link.stats.frames > 5, null, { timeout: 5000 });
  });

  await test('capture: exact PNG, GIF clip, WebM video with audio', async page => {
    await open(page);
    const r = await page.evaluate(async () => {
      const x = window.xyscreen, C = await import('./js/capture.js');
      const front = x.link.decoder.front.slice();
      const png = await C.screenshot(front, x.display.visible, 1);
      const bmp = await createImageBitmap(png), cv = new OffscreenCanvas(480, 220), g = cv.getContext('2d'); g.drawImage(bmp, 0, 0);
      const data = g.getImageData(0, 0, 480, 220).data; let bad = 0;
      for (let i = 0; i < 480 * 220; i++) { const c = front[480 * 2 + i], R = c >> 11, G = (c >> 5) & 63, B = c & 31; if (data[i * 4] !== ((R << 3) | (R >> 2)) || data[i * 4 + 1] !== ((G << 2) | (G >> 4)) || data[i * 4 + 2] !== ((B << 3) | (B >> 2))) bad++; }
      const clip = new C.GifClip(x.display.visible, { fps: 30, maxSeconds: 1 }); const t0 = performance.now();
      while (performance.now() - t0 < 700) { clip.offer(x.link.decoder.front, performance.now()); await new Promise(r => setTimeout(r, 16)); }
      const gif = await clip.stop();
      const v = new C.VideoRecorder({ glCanvas: document.querySelector('#gl'), audio: x.audio, getScene: () => ({ sources: [], fx: {} }) });
      await v.start({ format: 'webm', faceplate: true, faceSvg: x.face.svgText(), height: 720 });
      await new Promise(r => setTimeout(r, 1200));
      const vid = await v.stop();
      return { w: bmp.width, h: bmp.height, bad, gif: gif.size, gifHead: new TextDecoder().decode((await gif.arrayBuffer()).slice(0, 6)), vid: vid.size, vtype: vid.type, audio: !!x.audio.source };
    });
    assert(r.w === 480 && r.h === 220 && r.bad === 0, 'png ' + JSON.stringify(r));
    assert(r.gifHead === 'GIF89a' && r.gif > 1000, 'gif');
    assert(r.vid > 10000 && /webm/.test(r.vtype) && r.audio, 'video ' + JSON.stringify(r));
  });

  await test('audio: getUserMedia input with processing off feeds monitor, scopes and recorder', async page => {
    await page.goto(base + '?source=device');   // no MIDI device here: the link searches, audio still works
    await page.waitForFunction(() => window.xyscreen && window.xyscreen.link.state !== 'idle' && window.xyscreen.link.state !== 'permission', null, { timeout: 8000 });
    const r = await page.evaluate(async () => {
      const { audio } = window.xyscreen;
      const list = await audio.inputs();
      const ok = await audio.start(list[0].deviceId);
      const s = audio.stream.getAudioTracks()[0].getSettings();
      let rms = 0;   // Chrome's fake input beeps once a second
      for (let i = 0; i < 60 && !rms; i++) { await new Promise(r => setTimeout(r, 40)); rms = audio.rms(); }
      return { ok, n: list.length, ec: s.echoCancellation, ns: s.noiseSuppression, agc: s.autoGainControl, rms, ctx: audio.ctx.state, rec: audio.recordDest.stream.getAudioTracks().length, state: window.xyscreen.link.state };
    });
    assert(r.ok && r.n > 0 && r.ec === false && r.ns === false && r.agc === false, JSON.stringify(r));
    assert(r.rms > 0 && r.rec === 1, 'no signal ' + JSON.stringify(r));
    assert(r.state === 'searching' || r.state === 'denied', 'device link state ' + r.state);
  });

  await test('scene: image background + audio-reactive effects move with the sound', async page => {
    await open(page);
    const r = await page.evaluate(async () => {
      const x = window.xyscreen, cv = new OffscreenCanvas(64, 36), g = cv.getContext('2d');
      g.fillStyle = '#245'; g.fillRect(0, 0, 64, 36);
      const file = new File([await cv.convertToBlob({ type: 'image/png' })], 'bg.png', { type: 'image/png' });
      const inp = document.querySelector('#bgFile');
      document.querySelector('[data-bg="image"]').click();      // arms the picker
      const dt = new DataTransfer(); dt.items.add(file); inp.files = dt.files; inp.dispatchEvent(new Event('change'));
      Object.assign(x.S.fx, { zoom: 100, bgBright: 100, hue: 50 });
      x.sim.device.playing = true; x.sim.device.t0 = performance.now();   // kick drum → RMS
      const seen = new Set();
      for (let i = 0; i < 40; i++) { await new Promise(r => setTimeout(r, 25)); seen.add(document.querySelector('#screen').style.transform); }
      return { bg: document.querySelectorAll('#bg .bg-src img').length, has: document.body.classList.contains('has-bg'), transforms: seen.size,
        filter: document.querySelector('#bg .bg-src').style.filter };
    });
    assert(r.bg === 1 && r.has, 'background not added ' + JSON.stringify(r));
    assert(r.transforms > 3 && /brightness/.test(r.filter), 'effects static ' + JSON.stringify(r));
    await shot(page, 'scene');
  });

  await test('looks: glow and panel render; fit scaling fills the stage', async page => {
    await open(page, 'look=glow&amount=1');
    await page.waitForTimeout(400); await shot(page, 'look-glow', { clip: await page.locator('#screen').boundingBox() });
    await page.evaluate(() => { const x = window.xyscreen; x.S.look = 'panel'; x.S.scale = 'fit'; document.querySelector('[data-seg="look"] button[value="panel"]').click(); });
    await page.waitForTimeout(400); await shot(page, 'look-panel', { clip: await page.locator('#screen').boundingBox() });
    const k = await page.evaluate(() => window.xyscreen.display.scale);
    assert(k > 0, 'scale');
  });

  await test('OBS mode from URL: chrome hidden, chroma backdrop, settings not persisted', async page => {
    await open(page, 'obs=1&bg=chroma&look=glow');
    const r = await page.evaluate(() => ({ bar: getComputedStyle(document.querySelector('#bar')).display, bg: getComputedStyle(document.body).backgroundColor,
      saved: JSON.parse(localStorage.getItem('xyscreen.settings.v1') || '{}') }));
    assert(r.bar === 'none', 'header visible'); assert(r.bg === 'rgb(0, 255, 0)', 'bg ' + r.bg);
    assert(!r.saved.obs && r.saved.look !== 'glow', 'url params were saved');
    await shot(page, 'obs-chroma');
  });

  await test('settings persist across reloads', async page => {
    await page.goto(base);
    await page.evaluate(() => localStorage.clear());
    await page.reload();
    await page.waitForFunction(() => window.xyscreen?.link.state === 'streaming');
    await page.click('[data-seg="look"] button[value="panel"]');
    await page.click('[data-seg="view"] button[value="device"]');
    await page.reload();
    await page.waitForFunction(() => window.xyscreen?.link.state === 'streaming');
    const r = await page.evaluate(() => ({ look: window.xyscreen.S.look, view: window.xyscreen.S.view, cls: document.body.classList.contains('view-device') }));
    assert(r.look === 'panel' && r.view === 'device' && r.cls, JSON.stringify(r));
  });

  await test('colours: bgr and swap reinterpret device pixels in the GL output and the PNG; saved', async page => {
    await open(page);
    for (const order of ['bgr', 'swap']) {
      await page.click(`[data-seg="pixel"] button[value="${order}"]`);
      const r = await page.evaluate(async order => {
        const { display, link, sim, S } = window.xyscreen;
        sim.device.page = 'mixer'; sim.device.track = 2;
        await new Promise(r => setTimeout(r, 400));
        display.draw(true);
        const gl = display.gl, w = gl.canvas.width, h = gl.canvas.height, k = display.scale, px = new Uint8Array(w * h * 4);
        gl.readPixels(0, 0, w, h, gl.RGBA, gl.UNSIGNED_BYTE, px);
        const fix = c => order === 'bgr' ? ((c & 31) << 11) | (c & 0x7e0) | (c >> 11) : ((c & 255) << 8) | (c >> 8);
        let bad = 0, coloured = 0;
        for (let y = 0; y < 220; y += 3) for (let x = 0; x < 480; x += 3) {
          const raw = link.decoder.front[(y + 2) * 480 + x], c = fix(raw), R = c >> 11, G = (c >> 5) & 63, B = c & 31;
          if (c !== raw) coloured++;
          const exp = [(R << 3) | (R >> 2), (G << 2) | (G >> 4), (B << 3) | (B >> 2)];
          const o = ((h - 1 - (y * k + (k >> 1))) * w + x * k + (k >> 1)) * 4;
          if (Math.abs(px[o] - exp[0]) > 1 || Math.abs(px[o + 1] - exp[1]) > 1 || Math.abs(px[o + 2] - exp[2]) > 1) bad++;
        }
        const { screenshot } = await import('./js/capture.js');
        const bmp = await createImageBitmap(await screenshot(link.decoder.front, display.visible, 1, S.pixel));
        const cv = new OffscreenCanvas(480, 220), g = cv.getContext('2d'); g.drawImage(bmp, 0, 0);
        const img = g.getImageData(0, 0, 480, 220).data;
        let pngBad = 0;
        for (let y = 0; y < 220; y += 5) for (let x = 0; x < 480; x += 5) {
          const c = fix(link.decoder.front[(y + 2) * 480 + x]), R = c >> 11, o = (y * 480 + x) * 4;
          if (img[o] !== ((R << 3) | (R >> 2))) pngBad++;
        }
        return { bad, coloured, pngBad, saved: JSON.parse(localStorage.getItem('xyscreen.settings.v1')).pixel };
      }, order);
      assert(r.coloured > 50 && r.bad === 0 && r.pngBad === 0 && r.saved === order, order + ' ' + JSON.stringify(r));
    }
  });

  await test('device cost: STATS shown, device work budget sent with START, short transitions held, sustained animation presented', async page => {
    await open(page);
    await page.waitForFunction(() => document.querySelector('#cost').textContent.includes('gui'), null, { timeout: 4000 });
    await page.click('[data-seg="budget"] button[value="4"]');
    await page.waitForFunction(() => window.xyscreen.sim.device.workBudget === 1600000, null, { timeout: 2000 });
    await page.waitForFunction(() => /budget 4\.00 ms/.test(document.querySelector('#cost').textContent), null, { timeout: 4000 });
    const r = await page.evaluate(async () => {
      const { link, display } = window.xyscreen;
      const uploads = []; const up = display.upload.bind(display);
      display.upload = fb => { uploads.push(performance.now()); up(fb); };
      const t0 = performance.now();
      const fake = complete => link.dispatchEvent(new CustomEvent('frame', { detail: { complete, tiles: 1, seq: 0 } }));
      link.stop();                                       // quiet link: only our fake frames
      await new Promise(r => setTimeout(r, 350)); uploads.length = 0;
      fake(true); uploads.length = 0; // reset presentation after the simulator's last frame
      fake(false); fake(false); const held = uploads.length;
      await new Promise(r => setTimeout(r, 320)); fake(false); const late = uploads.length;
      fake(false); fake(false); const moving = uploads.length;
      fake(true); const done = uploads.length;
      fake(false); const continuing = uploads.length;
      fake(true);
      await new Promise(r => setTimeout(r, 320)); fake(false); const nextHeld = uploads.length;
      return { held, late, moving, done, continuing, nextHeld, cost: document.querySelector('#cost').textContent };
    });
    assert(r.held === 0 && r.late === 1 && r.moving === 3 && r.done === 4 && r.continuing === 5 && r.nextHeld === 6, 'whole frames ' + JSON.stringify(r));
    assert(/gui \d+ Hz/.test(r.cost), r.cost);
  });

  await test('diagnostics page: ports, hello dump, manual START/KEY/STOP, counters, framebuffer and report', async page => {
    await page.goto(base + 'diag.html?source=sim');
    await page.waitForFunction(() => window.diag?.hello, null, { timeout: 8000 });
    await page.click('[data-send="start"]');
    await page.waitForFunction(() => window.diag.frames.n > 30, null, { timeout: 8000 });
    await page.fill('#key', '20');
    await page.click('[data-send="key"]');
    await page.click('[data-send="knob+"]');
    await page.waitForTimeout(400);
    await shot(page, 'diag');
    const r = await page.evaluate(() => {
      const g = document.querySelector('#fb').getContext('2d').getImageData(0, 0, 480, 224).data;
      let lit = 0; for (let i = 0; i < g.length; i += 4) if (g[i] + g[i + 1] + g[i + 2] > 30) lit++;
      return { lit, verdict: document.querySelector('#verdict').textContent, report: window.diag.report(), ports: document.querySelectorAll('#ports input:checked').length,
        gaps: window.diag.frames.gaps, hello: document.querySelector('#hello').textContent };
    });
    assert(r.ports === 2 && /build\s+"xyscreen-sim/.test(r.hello), 'ports/hello ' + r.ports + ' ' + r.hello.slice(0, 80));
    assert(/^streaming: \d+ frames\/s/.test(r.verdict) && r.gaps === 0, 'verdict ' + r.verdict);
    assert(r.lit > 2000, 'framebuffer canvas blank: ' + r.lit);
    await page.waitForFunction(() => window.diag.cost, null, { timeout: 3000 });
    for (const want of ['HELLO_REPLY v1', 'START max_fps 30', 'STATS gui presents', 'encode budget  2.00 ms', 'KEY 20 down', 'KEY 20 up', 'KNOB 0 +1', '← FRAME', 'secure context'])
      assert(r.report.includes(want), 'report lacks ' + want);
    await page.click('[data-send="stop"]');
    await page.waitForFunction(() => window.diag.stopped.length === 1, null, { timeout: 3000 });
    const stopped = await page.evaluate(() => window.diag.report());
    assert(/STOPPED 0 \(host STOP\)/.test(stopped), 'no STOPPED(0) in the log');
  });

  await browser.close();
  // Outside Chromium: the Chrome/Edge-only notice (WebKit has no Web MIDI).
  try {
    const wk = await pw.webkit.launch();
    const page = await wk.newPage();
    await page.goto(base);
    await page.waitForTimeout(800);
    const shown = await page.evaluate(() => !document.querySelector('#notice').hidden && /chrome or edge/i.test(document.querySelector('#notice').textContent));
    console.log(`${shown ? 'ok  ' : 'FAIL'} webkit shows the Chrome/Edge-only notice`);
    results.push([shown, 'webkit notice']);
    await wk.close();
  } catch (e) { console.log('skip webkit notice:', e.message.split('\n')[0]); }

  const failed = results.filter(r => !r[0]).length;
  console.log(`${results.length - failed}/${results.length} browser tests passed`);
  return !failed;
}

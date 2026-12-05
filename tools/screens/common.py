"""Shared plumbing for tools/screens: machines, host/native display runs, images."""
import io, json, subprocess, tempfile
from pathlib import Path
from PIL import Image, ImageDraw

import build, raster, timeline

HERE = Path(__file__).resolve().parent


class Machine:
    def __init__(self, folder):
        self.folder = Path(folder).resolve()
        if not (self.folder / 'definition.json').exists():
            raise SystemExit(f'{folder}: not a machine folder (no definition.json)')
        self.id = self.folder.name
        self.definition = json.loads((self.folder / 'definition.json').read_text())
        self.display = self.definition['resources']['display']
        self.params = self.definition['parameters']
        self.positions = timeline.positions(self.definition)

    def artwork(self):
        return raster.Artwork(self.folder, self.definition)

    def host_frames(self, records):
        binary = build.host(self.folder)
        with tempfile.TemporaryDirectory() as tmp:
            s, f = Path(tmp) / 'stream', Path(tmp) / 'frames'
            s.write_bytes(timeline.stream(records))
            subprocess.run([str(binary), 'display', str(s), str(f)], check=True)
            return raster.read_frames(f, self.display)

    def native_frames(self, records):
        """(frames, cycles per display() call) from the Blackfin ISS."""
        mod = build.native(self.folder)
        sizes = subprocess.run([str(build.host(self.folder)), 'sizes'], capture_output=True, text=True,
                               check=True).stdout.split()
        with tempfile.TemporaryDirectory() as tmp:
            s, f, c = Path(tmp) / 'stream', Path(tmp) / 'frames', Path(tmp) / 'cycles.json'
            s.write_bytes(timeline.stream(records))
            subprocess.run(['node', str(HERE / 'native.mjs'), str(mod), str(s), str(f), str(c),
                            sizes[0], sizes[2]], check=True)
            return raster.read_frames(f, self.display), json.loads(c.read_text())


def render_all(machine, records, frames, scale=2, ss=3, only=None):
    """Apply frames in order to persistent artwork, as the device does (a reset op re-enters the
    page: fresh artwork). Returns (images, artwork): a (2x) image per display call, or a dict
    for the call indices in `only`."""
    art = machine.artwork()
    warnings, skipped = set(), 0
    images = {} if only is not None else []
    k = 0
    it = iter(frames)
    for rec in records:
        if rec['op'] == 0:
            warnings |= art.warnings; skipped += art.skipped
            art = machine.artwork()
            continue
        fr, _ = next(it)
        art.apply(fr)
        if only is None:
            images.append(art.render(scale=scale, shown=rec['shown'], values=rec['words'], ss=ss))
        elif k in only:
            images[k] = art.render(scale=scale, shown=rec['shown'], values=rec['words'], ss=ss)
        k += 1
    art.warnings |= warnings; art.skipped += skipped
    return images, art


def label_strip(img, text, height=18):
    out = Image.new('RGB', (img.width, img.height + height), (24, 24, 24))
    out.paste(img, (0, 0))
    ImageDraw.Draw(out).text((6, img.height + height - 5), text, fill=(200, 200, 200), font=raster.font(12),
                             anchor='ls')
    return out


def contact_sheet(images, labels, cols=4, gap=4, background=(40, 40, 40)):
    tiles = [label_strip(im, lb) for im, lb in zip(images, labels)]
    w, h = tiles[0].size
    rows = (len(tiles) + cols - 1) // cols
    sheet = Image.new('RGB', (cols * w + (cols + 1) * gap, rows * h + (rows + 1) * gap), background)
    for i, t in enumerate(tiles):
        sheet.paste(t, (gap + (i % cols) * (w + gap), gap + (i // cols) * (h + gap)))
    return sheet


def gif_bytes(images, times, fps, size=None, colors=32):
    """GIF frames sampled at `fps` from device frames at `times`, with centisecond delays that
    keep real time (GIF delays are whole centiseconds; < 2 cs is clamped by browsers)."""
    if not images:
        return b''
    end = times[-1] + (times[-1] - times[-2] if len(times) > 1 else 0.0167)
    picks, stamps, j, t = [], [], 0, 0.0
    while t < end - 1e-9:
        while j + 1 < len(times) and times[j + 1] <= t + 1e-9:
            j += 1
        picks.append(j); stamps.append(t); t += 1.0 / fps
    cs = [round(s * 100) for s in stamps] + [round(end * 100)]
    delays = [max(2, cs[i + 1] - cs[i]) * 10 for i in range(len(picks))]
    frames = []
    for p in picks:
        im = images[p] if size is None else images[p].resize(size, Image.LANCZOS)
        frames.append(im.convert('P', palette=Image.ADAPTIVE, colors=colors))
    buf = io.BytesIO()
    frames[0].save(buf, format='GIF', save_all=True, append_images=frames[1:], duration=delays, loop=0,
                   optimize=True, disposal=1)
    return buf.getvalue()


def preview(images, times, limit=64 * 1024):
    """A <= 64 KiB GIF for say-image: shrinks size, rate and colours until it fits."""
    for scale, fps, colors in ((0.5, 15, 16), (0.5, 10, 16), (0.4, 10, 8), (0.33, 8, 8), (0.25, 6, 8)):
        size = (int(480 * scale), int(220 * scale))
        data = gif_bytes(images, times, fps, size=size, colors=colors)
        if len(data) <= limit:
            return data, 'gif'
    im = images[len(images) // 2].resize((240, 110), Image.LANCZOS)
    buf = io.BytesIO(); im.save(buf, format='PNG', optimize=True)
    return buf.getvalue(), 'png'


def fit_png(img, limit=64 * 1024):
    """PNG bytes of img, downscaled (then palette-reduced) until it fits under `limit`."""
    w = img.width
    while True:
        im = img if w == img.width else img.resize((w, int(img.height * w / img.width)), Image.LANCZOS)
        for colors in (None, 64, 16):
            buf = io.BytesIO()
            (im if colors is None else im.convert('P', palette=Image.ADAPTIVE, colors=colors)).save(
                buf, format='PNG', optimize=True)
            if buf.tell() <= limit:
                return buf.getvalue()
        w = int(w * 0.8)

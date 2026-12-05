#!/usr/bin/env python3
"""Make listening comparisons and a clearly labelled native-text capture sheet.

Arguments: OTT verification directory, Compactor verification directory,
native headers.json, external output directory. No loudness normalization.
"""
import argparse
import json
from pathlib import Path
import wave
import numpy as np
from PIL import Image, ImageDraw, ImageFont


def read(path):
    with wave.open(str(path), 'rb') as wav:
        assert wav.getparams()[:3] == (2, 2, 44100)
        return np.frombuffer(wav.readframes(wav.getnframes()), '<i2').reshape(-1, 2) / 32768


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ('ott', 'compactor', 'headers', 'output'):
        parser.add_argument(name, type=Path)
    args = parser.parse_args()
    args.output.mkdir(parents=True, exist_ok=True)
    key = read(args.compactor / 'music-key.wav')
    comparisons = {
        'ott-comparison': [(args.ott / ('music-' + name + '.wav'), False)
                           for name in ('input', 'Gentle Lift', 'Dubstep')],
        'compactor-comparison': [(args.compactor / ('music-' + name + '.wav'), True)
                                 for name in ('input', 'Peak Clip', 'Kick Duck')],
    }
    metrics = {}
    for name, segments in comparisons.items():
        parts = [read(path) + (key if add_key else 0) for path, add_key in segments]
        metrics[name] = [dict(name=path.stem, seconds=len(x)/44100,
                             peak=float(np.max(np.abs(x))), rms=float(np.sqrt(np.mean(x*x))))
                         for (path, _), x in zip(segments, parts)]
        pcm = np.concatenate(parts)
        assert np.max(np.abs(pcm)) <= 1, 'Comparison summation would clip'
        with wave.open(str(args.output / (name + '.wav')), 'wb') as wav:
            wav.setparams((2, 2, 44100, 0, 'NONE', 'not compressed'))
            wav.writeframes(np.rint(pcm * 32767).astype('<i2').tobytes())
    (args.output / 'comparison-levels.json').write_text(json.dumps(metrics, indent=2))

    # These are native text-widget outputs, not a captured LCD framebuffer.
    # Keep that distinction on the artifact itself as well as in the docs.
    frames = json.loads(args.headers.read_text())
    image = Image.new('RGB', (960, 540), '#111111')
    draw = ImageDraw.Draw(image)
    font_path = '/System/Library/Fonts/Menlo.ttc'
    small = ImageFont.truetype(font_path, 16)
    large = ImageFont.truetype(font_path, 25)
    draw.text((24, 18), 'OP-XY / NATIVE HEADER TEXT CAPTURE', font=large, fill='#f0f0f0')
    draw.text((24, 56), 'Firmware text output; arranged for review, not an LCD screenshot.', font=small, fill='#aaaaaa')
    for row, frame in enumerate(frames):
        y = 105 + row * 98
        label = frame['id'].upper() + (' / SHIFT' if frame['shift'] else ' / MAIN')
        draw.text((24, y), label, font=small, fill='#ffb75c')
        for column, (title, value) in enumerate(zip(frame['titles'], frame['values'])):
            x = 230 + column * 178
            draw.text((x, y), title, font=small, fill='#aaaaaa')
            draw.text((x, y + 25), value, font=large, fill='#f0f0f0')
        draw.line((24, y + 79, 936, y + 79), fill='#353535')
    image.save(args.output / 'native-header-captures.png', optimize=True)
    (args.output / 'README.txt').write_text('''Task 2667 — listening comparisons and native header text

Each WAV has three consecutive 3.9996-second sections. No normalization.
OTT: dry, Gentle Lift, Dubstep. Source includes bass, kick and hats.
Compactor: dry, Peak Clip, Kick Duck. The independent kick key is added to
the audible comparison in every section; only the bass/hats program is processed.
The final 0.1 second of each source section is silent; release may leave a tail.
All additional preset stems and raw Q31 comparisons remain in verification dirs.

Native captions come from the real Blackfin stock FX header loop and SDK
callbacks. The PNG arranges captured text for review. It is not a framebuffer
capture and does not claim to show stock meters or a hardware screen.

See docs/machines/ott.md, docs/machines/compactor.md and
docs/effects-verification.md in xyboy task/2667 for routing and limits.
''')
    print(json.dumps(metrics, indent=2))


if __name__ == '__main__':
    main()

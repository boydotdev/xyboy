#!/usr/bin/env python3
"""Task 2704: device-size (480x220, 20 px header) mockups of the FX III/IV role contract.

Design illustrations, not firmware frames: stock pages are approximated, the font is a
stand-in for the device font. Usage (venv python with Pillow):
    tools/fxroles/mockups.py OUTDIR
Writes NN-name.png per state plus sheet.png (2x, all states) to OUTDIR.
"""
import sys, os
from PIL import Image, ImageDraw, ImageFont

W, H, HEAD = 480, 220, 20
BG, FG, DIM, ACC, WARN = (0, 0, 0), (235, 235, 235), (110, 110, 110), (255, 120, 40), (255, 70, 70)
ENC = [(80, 80, 80), (140, 140, 140), (195, 195, 195), (255, 255, 255)]  # dark, mid, light gray, white
FONT = '/System/Library/Fonts/Supplemental/Arial Narrow.ttf'
f = lambda s: ImageFont.truetype(FONT, s)


def frame(title, values):
    im = Image.new('RGB', (W, H), BG)
    d = ImageDraw.Draw(im)
    # Stock-style header: four title/value slots, one per encoder.
    for i in range(4):
        x = 4 + i * 120
        d.rectangle([x, 4, x + 6, 14], fill=ENC[i])
        t, v = values[i] if i < len(values) else ('', '')
        d.text((x + 10, 2), t, font=f(13), fill=DIM)
        d.text((x + 62, 2), v, font=f(13), fill=FG)
    d.line([0, HEAD, W, HEAD], fill=(40, 40, 40))
    d.text((6, HEAD + 4), title, font=f(15), fill=ACC)
    return im, d


def dial(d, cx, cy, r, v, col, label=None, val=None, on=True):
    d.arc([cx - r, cy - r, cx + r, cy + r], 135, 405, fill=(50, 50, 50), width=3)
    if on and v > 0:
        d.arc([cx - r, cy - r, cx + r, cy + r], 135, 135 + 270 * v, fill=col, width=3)
    if label:
        d.text((cx, cy + r + 9), label, font=f(13), fill=FG if on else DIM, anchor='mm')
    if val:
        d.text((cx, cy), val, font=f(13), fill=FG if on else DIM, anchor='mm')


def aux_strip(d, y, roles, sel):
    names = ['brain', 'punch', 'midi', 'cv', 'audio', 'tape', 'fx I', 'fx II']
    for i, n in enumerate(names):
        x = 8 + i * 58
        r = roles.get(i, n)
        hot = i == sel
        d.rounded_rectangle([x, y, x + 52, y + 34], 5, outline=ACC if hot else (70, 70, 70), width=2 if hot else 1)
        d.text((x + 26, y + 11), str(i + 1), font=f(12), fill=DIM, anchor='mm')
        d.text((x + 26, y + 25), r, font=f(13), fill=ACC if r.startswith('FX I') and i in (3, 4) else FG, anchor='mm')


def s01():
    im, d = frame('auxiliary · roles (stock)', [('', '')])
    aux_strip(d, 40, {}, 4)
    d.text((240, 112), 'track 4 = CV out · track 5 = audio (out sends + input)', font=f(15), fill=FG, anchor='mm')
    d.text((240, 140), 'hold shift + track 5 to open its role browser', font=f(14), fill=DIM, anchor='mm')
    d.text((240, 160), '(same gesture that picks the FX I / FX II effect)', font=f(14), fill=DIM, anchor='mm')
    return im


def browser(title, rows, cur, note):
    im, d = frame(title, [])
    top = max(0, min(cur - 4, len(rows) - 9))
    for i, (r, kind) in enumerate(rows[top:top + 9]):
        y = HEAD + 26 + i * 19
        hot = i + top == cur
        if hot:
            d.rectangle([4, y - 2, 300, y + 15], fill=(45, 25, 10))
        col = ACC if hot else (FG if kind != 'stock' else (170, 200, 255))
        d.text((12, y), r, font=f(15), fill=col)
        if kind == 'mem':
            d.text((250, y + 1), '512K', font=f(12), fill=DIM)
    d.line([310, HEAD + 10, 310, H - 10], fill=(50, 50, 50))
    for i, line in enumerate(note):
        d.text((320, HEAD + 26 + i * 18), line, font=f(13), fill=FG if i == 0 else DIM)
    return im


FXROWS = [('chorus', ''), ('compactor', ''), ('delay', 'mem'), ('dist', ''), ('lofi', ''), ('ott', ''),
          ('phaser', ''), ('pingpong', 'mem'), ('reverb', 'mem')]


def s02():
    rows = [('audio (stock)', 'stock')] + FXROWS
    return browser('track 5 · role', rows, 9, ['FX III · reverb', 'instruments\' audio-out', 'sends feed FX III;', 'return joins the main', 'mix. Jack out B is', 'silent for these sends.', '', 'turn: choose', 'click / M1: confirm', 'shift: cancel'])


def s03():
    im, d = frame('track 5 → FX III ?', [])
    d.rounded_rectangle([40, 50, 440, 190], 8, outline=ACC, width=2)
    lines = ['audio → FX III (reverb)', '', '3 tracks send to audio out: 1, 4, 7',
             'their sends will feed FX III instead of jack B', 'audio input monitoring is off in FX III', '',
             'click / M1: switch      shift: keep audio']
    for i, l in enumerate(lines):
        d.text((240, 66 + i * 17), l, font=f(15 if i == 0 else 14), fill=ACC if i == 0 else (FG if i < 6 else DIM), anchor='mm')
    return im


def s04():
    im, d = frame('FX III · reverb', [('size', '62'), ('damp', '40'), ('mod', '18'), ('dry', '100')])
    for i, (lab, v) in enumerate([('size', .62), ('damp', .4), ('mod', .18), ('dry', 1.0)]):
        dial(d, 70 + i * 113, 112, 34, v, ENC[i], lab, f'{int(v*100)}')
    d.text((240, 196), 'M1 effect · M2 sends · M3 filter · M4 lfo (stock aux pages)', font=f(13), fill=DIM, anchor='mm')
    return im


def sends_page(title, vals, note, header):
    im, d = frame(title, header)
    for i, v in enumerate(vals):
        cx = 34 + i * 59
        dial(d, cx, 92, 22, v, ENC[i % 4], str(i + 1), f'{int(v*100)}' if v else '-', on=v > 0)
    for i, l in enumerate(note):
        d.text((240, 150 + i * 18), l, font=f(14), fill=FG if i == 0 else DIM, anchor='mm')
    return im


def s05():
    return sends_page('FX III · sends (M2)', [.5, 0, 0, .3, 0, 0, .8, 0],
                      ['per-instrument send into FX III = stock word 20 (was audio out)',
                       'encoders 1-4 = tracks 1-4, shift = tracks 5-8',
                       'same value as the instrument\'s own audio-out send'],
                      [('t1', '50'), ('t2', '0'), ('t3', '0'), ('t4', '30')])


def s06():
    im, d = frame('track 1 · shift + M3 · sends', [('fx III', '50'), ('tape', '0'), ('fx I', '25'), ('fx II', '0')])
    for i, (lab, v) in enumerate([('fx III', .5), ('tape', 0), ('fx I', .25), ('fx II', 0)]):
        dial(d, 70 + i * 113, 105, 34, v, ENC[i], lab, f'{int(v*100)}', on=True)
    d.text((240, 180), 'the audio-out send is renamed fx III while track 5 is FX III', font=f(14), fill=FG, anchor='mm')
    d.text((240, 198), 'FX IV has no instrument-side knob: set it on FX IV · sends', font=f(13), fill=DIM, anchor='mm')
    return im


def s07():
    return sends_page('FX IV · sends (M2)', [0, .6, 0, 0, .4, 0, 0, 0],
                      ['per-instrument send into FX IV (SDK words on track 4)',
                       'saved with the project, p-lockable like any aux control',
                       'CV output is idle while track 4 is FX IV'],
                      [('t1', '0'), ('t2', '60'), ('t3', '0'), ('t4', '0')])


def s08():
    im, d = frame('auxiliary · roles', [])
    aux_strip(d, 40, {3: 'FX IV', 4: 'FX III'}, 3)
    d.text((240, 106), 'four send buses: FX I · FX II · FX III · FX IV', font=f(15), fill=FG, anchor='mm')
    d.text((240, 130), 'audio block: + bus mix and each effect (ISS 1.9-7.8% per bus)', font=f(13), fill=DIM, anchor='mm')
    d.text((240, 150), 'delay / pingpong / reverb use the spare half of a send scratch region', font=f(13), fill=DIM, anchor='mm')
    return im


def s09():
    rows = [('cv (stock)', 'stock')] + FXROWS
    return browser('track 4 · role', rows, 0, ['restore CV', 'FX IV stops after its', 'fade; sends are kept', 'in the project but', 'feed nothing.', 'CV settings come back', 'unchanged (separate', 'words).', 'click / M1: confirm'])


def s10():
    im, d = frame('FX III · project loaded', [])
    d.rounded_rectangle([40, 50, 440, 190], 8, outline=WARN, width=2)
    lines = ['effect "ott" is not in this firmware', '', 'FX III stays FX III, bypassed (silent return)',
             'its sends and parameters are kept unchanged', 'choose another effect, or restore audio', '',
             'on stock firmware the project plays with audio-out sends']
    for i, l in enumerate(lines):
        d.text((240, 66 + i * 17), l, font=f(15 if i == 0 else 14), fill=WARN if i == 0 else (FG if i < 6 else DIM), anchor='mm')
    return im


STATES = [('01-aux-stock', s01), ('02-role-browser-audio', s02), ('03-confirm-fx3', s03), ('04-fx3-page', s04),
          ('05-fx3-sends', s05), ('06-instrument-sends', s06), ('07-fx4-sends', s07), ('08-aux-four-buses', s08),
          ('09-restore-cv', s09), ('10-missing-effect', s10)]

if __name__ == '__main__':
    out = sys.argv[1]
    os.makedirs(out, exist_ok=True)
    ims = []
    for name, fn in STATES:
        im = fn()
        im.quantize(16).save(os.path.join(out, name + '.png'), optimize=True)
        ims.append((name, im))
    cols, pad = 2, 24
    sheet = Image.new('RGB', (cols * (W + 10) + 10, ((len(ims) + 1) // cols) * (H + pad + 10) + 10), (25, 25, 25))
    sd = ImageDraw.Draw(sheet)
    for k, (name, im) in enumerate(ims):
        x, y = 10 + (k % cols) * (W + 10), 10 + (k // cols) * (H + pad + 10)
        sd.text((x, y), name, font=f(15), fill=(200, 200, 200))
        sheet.paste(im, (x, y + pad))
    sheet.save(os.path.join(out, 'sheet.png'), optimize=True)
    print('\n'.join(n for n, _ in ims))

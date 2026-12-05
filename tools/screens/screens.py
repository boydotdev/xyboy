#!/usr/bin/env python3
"""xyboy round-3 screen review tools. Usage: docs/screens/tools.md.

    screens.py frames  machines/<id> [--timeline FILE | -e 'LINES'] [--native] [--out DIR]
    screens.py sweep   machines/<id> [--preset NAME] [--out DIR]
    screens.py audit   machines/<id> [--against REF] [--out DIR]
    screens.py cycles  machines/<id> [--timeline FILE | -e 'LINES']
    screens.py all     [--out DIR] [--reports DIR] [machine ...]
    screens.py render  machines/<id> FRAME.raw OUT.png [--scale N]
"""
import argparse, json, os, sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import build, common, timeline  # noqa: E402


def out_dir(args, machine, what):
    d = Path(args.out) if args.out else build.work_root() / machine.id / what
    d.mkdir(parents=True, exist_ok=True)
    return d


def load_timeline(args, machine):
    text = timeline.DEFAULT
    if getattr(args, 'timeline', None):
        text = Path(args.timeline).read_text()
    if getattr(args, 'e', None):
        text = args.e if not args.timeline else text + '\n' + args.e
    return timeline.Timeline(machine.definition, text)


def cmd_frames(args):
    m = common.Machine(args.machine)
    tl = load_timeline(args, m)
    records = tl.frames()
    d = out_dir(args, m, args.name or 'frames')
    report = frames(m, records, d, native=args.native, sheet_count=args.sheet)
    print(json.dumps(report, indent=1))


def frames(m, records, d, native=False, sheet_count=16, write_pngs=True, gif_fps=30):
    d.mkdir(parents=True, exist_ok=True)
    host = m.host_frames(records)
    calls = [r for r in records if r['op'] == 1]
    times = [r['t'] for r in calls]
    report = dict(machine=m.id, frames=len(calls), fps=round(timeline.DEVICE_FPS, 3),
                  out=str(d))
    images, art = common.render_all(m, records, host)
    report['invalid_frames'] = sum(1 for fr, _ in host if not fr.valid)
    report['warnings'] = sorted(art.warnings)
    if native:
        nat, cycles = m.native_frames(records)
        diff = [i for i, ((a, ra), (b, rb)) in enumerate(zip(host, nat)) if ra != rb]
        report['native'] = dict(identical=not diff, differing_frames=len(diff), first_difference=diff[:1],
                                cycles_max=max(cycles), cycles_mean=round(sum(cycles) / len(cycles)),
                                cycles_first=cycles[0], worst_frame=cycles.index(max(cycles)))
        (d / 'cycles.json').write_text(json.dumps(cycles))
        if diff:
            nimages, _ = common.render_all(m, records, nat)
            i = diff[0]
            common.contact_sheet([images[i], nimages[i]], [f'host t={times[i]:.2f}s', f'native t={times[i]:.2f}s'],
                                 cols=2).save(d / 'native-vs-host.png')
    if write_pngs:
        fd = d / 'png'
        fd.mkdir(exist_ok=True)
        for old in fd.glob('*.png'):
            old.unlink()
        for i, im in enumerate(images):
            im.save(fd / f'f{i:04d}@2x.png', optimize=False, compress_level=1)
            im.resize((480, 220), common.Image.LANCZOS).save(fd / f'f{i:04d}.png', compress_level=1)
    (d / 'motion.gif').write_bytes(common.gif_bytes(images, times, gif_fps, size=(480, 220), colors=64))
    n = min(sheet_count, len(images))
    picks = [round(i * (len(images) - 1) / max(1, n - 1)) for i in range(n)]
    labels = []
    for j, i in enumerate(picks):
        since = [calls[x]['label'] for x in range(picks[j - 1] + 1 if j else 0, i + 1) if calls[x]['label']]
        held = calls[i]['held']
        labels.append(f't={times[i]:.2f}s' + (f' held {held}' if held else '') + (' | ' + '; '.join(since) if since else ''))
    common.contact_sheet([images[i].resize((480, 220), common.Image.LANCZOS) for i in picks], labels).save(
        d / 'sheet.png')
    data, kind = common.preview(images, times)
    (d / f'preview.{kind}').write_bytes(data)
    report['outputs'] = dict(gif=str(d / 'motion.gif'), sheet=str(d / 'sheet.png'), preview=str(d / f'preview.{kind}'),
                             preview_bytes=len(data), pngs=str(d / 'png') if write_pngs else None)
    return report


def cmd_sweep(args):
    import sweep
    m = common.Machine(args.machine)
    start = None
    if args.preset:
        start = [m.definition['presets'][args.preset].get(p['id'], p['default']) for p in m.params]
    d = out_dir(args, m, 'sweep')
    result = sweep.run(m, start)
    for pose in sweep.POSES:
        im = sweep.sheet(m, result, pose)
        im.save(d / f'sweep-{pose}.png', optimize=True)
        (d / f'sweep-{pose}-preview.png').write_bytes(sweep.preview(m, result, pose))
    summ = sweep.summary(result)
    (d / 'sweep.json').write_text(json.dumps(summ, indent=1))
    for e in summ['params']:
        print(f"{e['id']:>10} " + '  '.join(f"{p} {e[p + '_span']:4.1f}% [{' '.join(f'{x:3.1f}' for x in e[p + '_diffs'])}]"
                                             for p in sweep.POSES) + '  ' + '; '.join(e['verdict']))
    print(d)


def cmd_audit(args):
    import report
    m = common.Machine(args.machine)
    d = out_dir(args, m, 'audit')
    data, md = report.run(m, d, ref=None if args.against == 'none' else args.against, preset=args.preset)
    for line in report.findings(m, data):
        print('-', line)
    print(f"display: worst {data['display']['worst']} cycles; report {d / 'audit.md'}")


def cmd_cycles(args):
    m = common.Machine(args.machine)
    recs = load_timeline(args, m).frames()
    _, cycles = m.native_frames(recs)
    print(json.dumps(dict(machine=m.id, frames=len(cycles), max=max(cycles), mean=round(sum(cycles) / len(cycles)),
                          first=cycles[0], worst_frame=cycles.index(max(cycles)))))


def cmd_all(args):
    import report
    root = Path(args.out) if args.out else build.work_root() / 'all'
    folders = [build.ROOT / 'machines' / x for x in args.machines] if args.machines else \
        sorted(f for f in (build.ROOT / 'machines').iterdir() if (f / 'definition.json').exists())
    summary = {}
    for folder in folders:
        m = common.Machine(folder)
        d = root / m.id
        data, md = report.run(m, d, ref=None if args.against == 'none' else args.against)
        fr = frames(m, timeline.Timeline(m.definition, timeline.DEFAULT).frames(), d / 'frames', native=False,
                    write_pngs=False)
        summary[m.id] = dict(findings=report.findings(m, data), display=data['display'], frames=fr['outputs'])
        if args.reports:
            Path(args.reports).mkdir(parents=True, exist_ok=True)
            (Path(args.reports) / f'{m.id}.md').write_text(md)
        print(f"{m.id}: {len(summary[m.id]['findings'])} findings, display worst {data['display']['worst']} cycles",
              flush=True)
    (root / 'summary.json').write_text(json.dumps(summary, indent=1))
    print(root)


def cmd_render(args):
    """One raw Frame (e.g. bin/xyemu play's frame.raw) as a PNG, header values from the defaults."""
    import raster
    m = common.Machine(args.machine)
    data = Path(args.raw).read_bytes()[:raster.layout(m.display)['frame_bytes']]
    art = m.artwork()
    art.apply(raster.Decoded(m.display, data))
    words = [timeline.q31(p['default']) for p in m.params] + [0] * (8 - len(m.params))
    art.render(scale=args.scale, values=words).save(args.png)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = ap.add_subparsers(dest='cmd', required=True)
    f = sub.add_parser('frames')
    f.add_argument('machine'); f.add_argument('--timeline'); f.add_argument('-e')
    f.add_argument('--native', action='store_true'); f.add_argument('--out'); f.add_argument('--name')
    f.add_argument('--sheet', type=int, default=16)
    f.set_defaults(fn=cmd_frames)
    w = sub.add_parser('sweep')
    w.add_argument('machine'); w.add_argument('--preset'); w.add_argument('--out')
    w.set_defaults(fn=cmd_sweep)
    a = sub.add_parser('audit')
    a.add_argument('machine'); a.add_argument('--against', default='task/2651'); a.add_argument('--preset')
    a.add_argument('--out')
    a.set_defaults(fn=cmd_audit)
    c = sub.add_parser('cycles')
    c.add_argument('machine'); c.add_argument('--timeline'); c.add_argument('-e')
    c.set_defaults(fn=cmd_cycles)
    al = sub.add_parser('all')
    al.add_argument('machines', nargs='*'); al.add_argument('--out'); al.add_argument('--against', default='task/2651')
    al.add_argument('--reports', help='also write each audit.md here (e.g. docs/screens/audit)')
    al.set_defaults(fn=cmd_all)
    r = sub.add_parser('render')
    r.add_argument('machine'); r.add_argument('raw'); r.add_argument('png'); r.add_argument('--scale', type=int, default=1)
    r.set_defaults(fn=cmd_render)
    args = ap.parse_args()
    args.fn(args)


if __name__ == '__main__':
    main()

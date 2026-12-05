#!/usr/bin/env python3
"""Feed a prepared storage table to the R3 audit/sheet tools without changing them.
The private proxy only supplies SampleBlock/SampleInput to Wavefile's original callbacks.
Its bytes are produced by the real machine's preparation, never a synthetic screen model.

OPEN_XY_SDK=... python review.py --wav TABLE.wav --out PRIVATE_DIR [--audit] [--state none|pending|ready|failed]
"""
import argparse, json, shutil, sys
from pathlib import Path
import verify
ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'tools/screens'))
import common, timeline, screens, report


def proxy(wav, out, state):
    result, bank = verify.convert(wav, out / 'converted', verify.compile_probe(out / 'converted'))
    folder = out / 'proxy/wavefile'
    shutil.copytree(ROOT / 'machines/wavefile', folder, dirs_exist_ok=True, ignore=shutil.ignore_patterns('tests'))
    words = memoryview(bank.read_bytes()).cast('I')
    (folder / 'review_bank.h').write_text('static const opxy::u32 review_bank[] = {\n' +
        ',\n'.join(','.join(str(w) + 'u' for w in words[i:i+16]) for i in range(0,len(words),16)) + '\n};\n')
    (folder / 'engine.cpp').write_text('''#include "sample.cpp"
#include "review_bank.h"
namespace wavefile {
struct Shared {};
const opxy::SampleAnalysis review_analysis{{nullptr, %du, %du, %du}, review_bank, %du, 0};
void initialize(Voice& v, Shared&, u32) { seeds = 0; initialize(v, review_analysis.sample); }
void start(Voice& v, Shared&, u32) { start(v); }
void destroy(Voice&, Shared&, u32) {}
void render(Voice& v, Shared&, u32, opxy::Output out, opxy::Parameters p, opxy::Pitch pitch) {
    const opxy::SampleBlock block{out, p, pitch, opxy::Transport{}, opxy::SampleRegion{}, &review_analysis, 0, 1, 0, 0};
    render_sample(v, block);
}
}
''' % (result['frames'], result['rate'], result['channels'], len(words)))
    name = wav.stem.encode('ascii', 'replace').decode().replace('"', '').replace('\\', '')[:31]
    with (folder / 'display.cpp').open('a') as f:
        f.write('''
namespace wavefile {
void display(DisplayState& s, const opxy::draw::Input& input, Frame& frame) {
    opxy::draw::SampleInput sample{};
    sample.status = %d; sample.serial = 1; sample.analysis = review_analysis;
    opxy::draw::copy(sample.name, sizeof sample.name, "%s");
    display(s, input, sample, frame);
}
}
''' % (['none','pending','ready','failed'].index(state), name))
    return common.Machine(folder), result


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--wav', required=True, type=Path); ap.add_argument('--out', required=True, type=Path)
    ap.add_argument('--audit', action='store_true'); ap.add_argument('--native', action='store_true')
    ap.add_argument('--state', choices=['none','pending','ready','failed'], default='ready')
    args = ap.parse_args()
    m, conversion = proxy(args.wav, args.out, args.state)
    text = '''length 2
0.2 on C3
0.2-1.5 ramp position 0 1
0.7 set unison 0.65
1.0 set warp 0.3
1.6 off all
'''
    records = timeline.Timeline(m.definition, text).frames()
    evidence = screens.frames(m, records, args.out / args.state, native=args.native, write_pngs=False, sheet_count=8)
    if args.audit:
        data, md = report.run(m, args.out / 'audit', ref=None)
        evidence['audit_findings'] = report.findings(m, data)
    evidence['conversion'] = conversion
    (args.out / 'review.json').write_text(json.dumps(evidence, indent=2))
    print(json.dumps(evidence, indent=2))

if __name__ == '__main__': main()

#!/usr/bin/env python3
"""Compare device-side integer conversion with the SDK importer on real WAVs.
OPEN_XY_SDK=... python verify.py --out PRIVATE_DIR tables/*.wav
No firmware or third-party table is written into this repository.
"""
import argparse, hashlib, json, os, subprocess, sys
from pathlib import Path
import numpy as np
ROOT = Path(__file__).resolve().parents[2]
SDK = Path(os.environ.get('OPEN_XY_SDK', Path.home() / 'code/open-xy'))
sys.path.insert(0, str(SDK))
from tooling import wavetable as wt


def compile_probe(out):
    out.mkdir(parents=True, exist_ok=True)
    probe = out / 'probe'
    subprocess.run(['clang++', '-std=c++11', '-O2', '-Wall', '-I' + str(SDK / 'sdk/include'),
                    '-I' + str(ROOT / 'machines/wavefile'), str(Path(__file__).with_name('probe.cpp')),
                    '-o', str(probe)], check=True)
    return probe


def convert(path, out, probe):
    out.mkdir(parents=True, exist_ok=True)
    # Use the preview's dr_wav-compatible decoder, including float-to-int16 rounding.
    script = '''import fs from 'node:fs'; import {pathToFileURL} from 'node:url';
const {decodeWav} = await import(pathToFileURL(process.argv[1]));
const s = decodeWav(new Uint8Array(fs.readFileSync(process.argv[2])));
fs.writeFileSync(process.argv[3], Buffer.from(s.pcm.buffer));
console.log(JSON.stringify({frames:s.frames,channels:s.channels,rate:s.rate}));'''
    raw, bank = out / 'pcm.raw', out / 'bank.raw'
    meta = json.loads(subprocess.check_output(['node', '--input-type=module', '-e', script,
        str(SDK / 'sdk/browser/wav.mjs'), str(path), str(raw)], text=True))
    report = subprocess.run([str(probe), str(raw), str(meta['frames']), str(meta['channels']), str(bank), '1024'],
                            check=True, capture_output=True, text=True).stdout
    print(report, end='')
    pcm = np.frombuffer(raw.read_bytes(), dtype='<i2').reshape(-1, meta['channels']).astype(float).mean(axis=1)
    # Stock drops clm/srge: the machine infers the cycle from the length (and, for
    # 16384 samples, the content: convert.h serum_eight). Compare at its choice.
    size = int(report.split(' source cycles of ')[1].split()[0])
    table = wt.make_table(wt.split_frames(pcm, size), 'Table', warp='sync')
    ref = np.concatenate([level.ravel() for level in table['levels']]).astype(float)
    got = np.frombuffer(bank.read_bytes()[40:], dtype='<i2').astype(float)
    error = got - ref
    snr = float(10 * np.log10((np.sum(ref ** 2) + 1e-20) / (np.sum(error ** 2) + 1e-20)))
    result = dict(file=path.name, sha256=hashlib.sha256(path.read_bytes()).hexdigest(), **meta,
        cycle=size, kept=table['frames'], bytes=bank.stat().st_size, max_error=float(np.max(abs(error))),
        rms_error=float(np.sqrt(np.mean(error ** 2))), snr_db=snr)
    if np.any(ref):
        assert snr > 70, result
        assert abs(np.max(abs(got)) - 32000) < 8, result
    else:
        assert not np.any(got), result
    (out / 'comparison.json').write_text(json.dumps(result, indent=2))
    return result, bank


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--out', type=Path, required=True)
    ap.add_argument('wav', nargs='+', type=Path)
    args = ap.parse_args()
    probe = compile_probe(args.out)
    results = [convert(p, args.out / p.stem, probe)[0] for p in args.wav]
    (args.out / 'verification.json').write_text(json.dumps(results, indent=2))
    for r in results: print(f"{r['file']}: {r['kept']} frames, {r['bytes']} bytes, SNR {r['snr_db']:.1f} dB, max error {r['max_error']:.0f}/32768")

if __name__ == '__main__': main()

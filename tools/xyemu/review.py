"""Repeatable full-capacity machine audit; outputs never enter the checkout."""
import json, os, re, subprocess, sys
from pathlib import Path
root = Path(__file__).resolve().parents[2]
out = Path(sys.argv[1]).resolve(); out.mkdir(parents=True, exist_ok=True)
results = json.loads((out/'results.json').read_text()) if (out/'results.json').exists() else {}
for folder in sorted((root/'machines').iterdir()):
    if not folder.is_dir() or (len(sys.argv)>2 and folder.name not in sys.argv[2:]): continue
    d = json.loads((folder/'definition.json').read_text())
    defaults = [p['default'] for p in d['parameters']]
    cases = [('default', defaults, 700)]
    for i,p in enumerate(d['parameters']):
        for value in (0, .5, 1):
            values = defaults.copy(); values[i] = value
            cases.append((f'control-{i}-{value}', values, 8))
    cases.append(('all-max', [1]*len(defaults), 32))
    records = []
    for name, values, blocks in cases:
        cmd = [str(root/'bin/xyemu'), 'play', str(folder), '--poly', str(d['resources']['voiceCapacity']), '--blocks', str(blocks), '--set', ','.join(map(str,values))]
        if name == 'default': cmd += ['--out', str(out/folder.name)]
        p = subprocess.run(cmd, text=True, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
        records.append(dict(case=name, code=p.returncode, log=p.stdout))
        print(folder.name, name, p.returncode, flush=True)
        (out/'results.json').write_text(json.dumps({**results, folder.name:records},indent=2))
    results[folder.name] = records
sys.exit(any(r['code'] for records in results.values() for r in records))

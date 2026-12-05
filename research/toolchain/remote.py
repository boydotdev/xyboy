#!/usr/bin/env python3
"""Run a Blackfin tool in an isolated Lenovo directory; return explicit outputs."""
import os
from pathlib import Path
import shlex
import subprocess
import sys
import uuid

root = Path(__file__).resolve().parent.parent
cwd = Path.cwd().resolve()
relative = cwd.relative_to(root)  # Work only inside this checkout.
tool = Path(sys.argv[0]).name
host = os.environ.get('BFIN_HOST', '').strip()
if not host:
    raise SystemExit('Set BFIN_HOST (e.g. user@build-host)')
image = os.environ.get('BFIN_IMAGE', 'xyboy-bfin:e4408a1')
remote = '/tmp/xyboy-' + uuid.uuid4().hex
args = sys.argv[1:]
outputs = []
for i, arg in enumerate(args):
    if arg in ('-o', '-MF') and i + 1 < len(args):
        output = Path(args[i + 1])
        output = (cwd / output).resolve()
        output.relative_to(root)
        outputs.append(output)
    if arg.startswith(str(root) + '/'):
        args[i] = '/work/' + str(Path(arg).relative_to(root))

def ssh(command, **kw):
    return subprocess.run(['ssh', '-o', 'BatchMode=yes', host, command], **kw)

try:
    ssh('mkdir -p ' + shlex.quote(remote), check=True)
    subprocess.run(['rsync', '-az', '--exclude=.git', '--exclude=node_modules',
                    '--exclude=dist', '--exclude=*.ldr', '--exclude=*.tfw',
                    str(root) + '/', host + ':' + remote + '/'], check=True)
    command = ['docker', 'run', '--rm', '--network=none', '--pull=never', '-v', remote + ':/work',
               '-w', '/work/' + str(relative), image, tool, *args]
    # Run as the SSH user so cleanup also works for compiler-created directories.
    command[3:3] = ['--user', '__XYBOY_UID_GID__']
    quoted = shlex.join(command).replace('__XYBOY_UID_GID__', '"$(id -u):$(id -g)"')
    result = ssh(quoted)
    if result.returncode == 0:
        for output in outputs:
            output.parent.mkdir(parents=True, exist_ok=True)
            subprocess.run(['rsync', '-az', host + ':' + remote + '/' +
                            str(output.relative_to(root)), str(output)], check=True)
    sys.exit(result.returncode)
finally:
    ssh('rm -rf -- ' + shlex.quote(remote), stdout=subprocess.DEVNULL)

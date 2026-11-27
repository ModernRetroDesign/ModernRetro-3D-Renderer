# SPDX-License-Identifier: MIT
"""Original PS1 card writes and restart loading in separate pinned-core processes."""
import argparse
import json
from pathlib import Path
import subprocess
import tempfile
import time
from contextlib import nullcontext

p = argparse.ArgumentParser()
p.add_argument('--child', required=True)
p.add_argument('--rom', required=True)
p.add_argument('--report', required=True)
p.add_argument('--layer', choices=('native', 'adapter'), default='native')
p.add_argument('--card-port', type=int, choices=(1, 2), default=1)
args = p.parse_args()
destination = Path(args.report)
destination.parent.mkdir(parents=True, exist_ok=True)
cases = []
for capture in ('on', 'off'):
    # Keep owned cards and diagnostics even when a strict native assertion fails.
    with nullcontext(tempfile.mkdtemp(prefix='ps1-progress-evidence-', dir=destination.parent)) as td:
        pair = []
        for mode in ('write', 'read'):
            result = subprocess.run([args.child, mode, td, args.rom, capture], capture_output=True, text=True, timeout=90)
            (Path(td) / (mode + '.native.log')).write_text(result.stdout + '\nSTDERR\n' + result.stderr, encoding='utf-8')
            (Path(td) / (mode + '.exit.private.json')).write_text(json.dumps(dict(returnCode=result.returncode, capture=capture, mode=mode)), encoding='utf-8')
            if result.returncode:
                raise RuntimeError(f'{capture}/{mode}: {result.stdout} {result.stderr}')
            pair.append(json.loads(result.stdout))
            assert pair[-1]['testedCardPort'] == args.card_port
        assert pair[0]['nativeVideoSha256'] == pair[1]['nativeVideoSha256']
        assert pair[0]['completedGameSaves'] == 3 and pair[1]['loadedAtBoot'] == 3
        cases.append(dict(capture=capture, distinctProcesses=True, cases=pair))
assert cases[0]['cases'][1]['nativeVideoSha256'] == cases[1]['cases'][1]['nativeVideoSha256']
report = dict(format='mrr-m26-original-ps1-progress', version=1, layer=args.layer, configurations=cases,
              limits='Original EXE and two raw upstream-formatted cards; native digital port input only. Desktop, SDL devices, physical pads, retail save/load and disc continuation remain separate acceptance.')
destination = Path(args.report)
destination.parent.mkdir(parents=True, exist_ok=True)
if destination.exists():
    destination=destination.with_name(destination.stem+'-'+str(time.time_ns())+destination.suffix)
with destination.open('x',encoding='utf-8') as out:
    json.dump(report,out,indent=2)
print(json.dumps(report))

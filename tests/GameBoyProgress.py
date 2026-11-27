# SPDX-License-Identifier: MIT
"""Original game writes battery progress; a distinct process boots and loads it."""
import argparse
import json
from pathlib import Path
import subprocess
import tempfile

p = argparse.ArgumentParser()
p.add_argument('--child', required=True)
p.add_argument('--rom', required=True)
p.add_argument('--report', required=True)
args = p.parse_args()
reports = []
for system in ('gameboy', 'gameboy-color'):
  for capture in ('on', 'off'):
    with tempfile.TemporaryDirectory(prefix='mrr-owned-gb-progress-') as td:
        cases = []
        for mode in ('write', 'read'):
            result = subprocess.run([args.child, mode, td, args.rom, system, capture], capture_output=True, text=True, timeout=45)
            if result.returncode:
                raise RuntimeError(f'{system}/{mode}: {result.stdout} {result.stderr}')
            cases.append(json.loads(result.stdout))
        assert cases[0]['nativeVideoSha256'] == cases[1]['nativeVideoSha256'], 'Loaded counter did not reproduce its native displayed bits'
        assert cases[0]['sha256'] == cases[1]['sha256']
        reports.append(dict(system=system, graphicsCapture=capture, distinctProcesses=True, cases=cases))
for system in ('gameboy', 'gameboy-color'):
    pair = [r for r in reports if r['system'] == system]
    assert pair[0]['cases'][1]['nativeVideoSha256'] == pair[1]['cases'][1]['nativeVideoSha256']
report = dict(format='mrr-m26-original-gb-progress', version=1, configurations=reports,
              limits='One original MBC1+8KiB battery cartridge in DMG/CGB compatibility mode. No RTC, retail mapper, physical controller or hidden-state equivalence claim.')
destination = Path(args.report)
destination.parent.mkdir(parents=True, exist_ok=True)
destination.write_text(json.dumps(report, indent=2), encoding='utf-8')
print(json.dumps(report))

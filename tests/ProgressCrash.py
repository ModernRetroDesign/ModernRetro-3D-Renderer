# SPDX-License-Identifier: MIT
"""Terminate owned host-file writers at five observed publication boundaries."""
import argparse
import json
from pathlib import Path
import subprocess
import tempfile
import time

p = argparse.ArgumentParser()
p.add_argument('--child', required=True)
p.add_argument('--report', required=True)
args = p.parse_args()
cases = []
for phase in ('before-save-stage', 'save-staged', 'backup-published', 'before-save-publish', 'save-published'):
    with tempfile.TemporaryDirectory(prefix='mrr-owned-progress-crash-') as td:
        root = Path(td).resolve()
        subprocess.run([args.child, str(root), 'seed'], check=True, capture_output=True, timeout=15)
        ready = root / 'boundary.ready'
        process = subprocess.Popen([args.child, str(root), phase, str(ready)], stdout=subprocess.PIPE, stderr=subprocess.PIPE)
        deadline = time.monotonic() + 15
        while not ready.exists() and process.poll() is None and time.monotonic() < deadline:
            time.sleep(.005)
        if not ready.exists():
            process.kill()
            out, err = process.communicate(timeout=10)
            raise RuntimeError(f'Boundary not observed: {phase}: {out!r} {err!r}')
        process.kill()
        process.communicate(timeout=10)
        assert process.returncode != 0
        new = phase == 'save-published'
        subprocess.run([args.child, str(root), 'verify-new' if new else 'verify-old'], check=True, capture_output=True, timeout=15)
        directory = root / 'sameboy/gameboy' / ('a' * 64)
        assert (directory / 'battery.sav').read_bytes() == bytes([0x32 if new else 0x31]) * 8192
        previous = any(path.read_bytes() == bytes([0x31]) * 8192 for path in directory.glob('battery.sav.save-backup-*'))
        assert not new or previous
        cases.append(dict(boundary=phase, current='new' if new else 'previous', freshProcessRead=True, previousBackup=previous))
report = dict(format='mrr-progress-crash', version=1, cases=cases,
              scope='Host file transactions with owned bytes only. Actual process termination, not emulator save-state or game-generated progress evidence.')
destination = Path(args.report)
destination.parent.mkdir(parents=True, exist_ok=True)
destination.write_text(json.dumps(report, indent=2), encoding='utf-8')
print(json.dumps(report))

# SPDX-License-Identifier: MIT
"""Owned, disposable publication probes. No emulator/media or security changes."""
import argparse
import pathlib
import subprocess
import tempfile
import time
import unittest

p = argparse.ArgumentParser()
p.add_argument('--child', required=True)
p.add_argument('--workspace', required=True)
args, remaining = p.parse_known_args()
PAYLOAD = b'p' * (1024 * 1024)


def wait_ready(proc, ready):
    deadline = time.monotonic() + 20
    while not ready.exists() and proc.poll() is None and time.monotonic() < deadline:
        time.sleep(.005)
    if not ready.exists():
        if proc.poll() is None:
            proc.kill()
        out, err = proc.communicate(timeout=10)
        raise AssertionError(f'Boundary not reached: {out!r} {err!r}')


class Publication(unittest.TestCase):
    def test_interruption(self):
        for mode in ['before', 'after']:
            for iteration in range(4):
                with self.subTest(mode=mode, iteration=iteration), tempfile.TemporaryDirectory(prefix='mrr-publish-kill-') as td:
                    base = pathlib.Path(td)
                    root = base / 'writer'
                    root.mkdir()
                    ready = base / 'ready'
                    proc = subprocess.Popen([args.child, str(root), mode, str(ready), str(base / 'unused')], stdout=subprocess.PIPE, stderr=subprocess.PIPE)
                    try:
                        wait_ready(proc, ready)
                    finally:
                        if proc.poll() is None:
                            proc.kill()
                        out, err = proc.communicate(timeout=10)
                    self.assertNotEqual(proc.returncode, 0)
                    self.assertEqual(err, b'')
                    if mode == 'before':
                        self.assertFalse((base / 'final').exists())
                        self.assertEqual((root / 'stage').read_bytes(), PAYLOAD)
                    else:
                        self.assertEqual((base / 'final').read_bytes(), PAYLOAD)
                        self.assertFalse((root / 'stage').exists())
        print('Eight process kills: before/after commit, complete final or absent; no power-loss claim')

    def test_concurrent_processes(self):
        for iteration in range(8):
            with self.subTest(iteration=iteration), tempfile.TemporaryDirectory(prefix='mrr-publish-race-') as td:
                base = pathlib.Path(td)
                procs = []
                try:
                    for n in range(2):
                        root = base / str(n)
                        root.mkdir()
                        procs.append(subprocess.Popen([args.child, str(root), 'race', str(base / f'{n}.ready'), str(base / 'release')], stdout=subprocess.PIPE, stderr=subprocess.PIPE))
                    for n, proc in enumerate(procs):
                        wait_ready(proc, base / f'{n}.ready')
                    (base / 'release').write_text('go')
                    results = [proc.communicate(timeout=20) for proc in procs]
                    self.assertEqual(sorted(proc.returncode for proc in procs), [0, 1], results)
                    self.assertEqual((base / 'final').read_bytes(), PAYLOAD)
                    self.assertEqual(sum((base / str(n) / 'stage').exists() for n in range(2)), 1)
                finally:
                    for proc in procs:
                        if proc.poll() is None:
                            proc.kill()
                            proc.communicate(timeout=10)
        print('Eight independent two-process races: exactly one winner each')

    def test_cross_volume_rejected(self):
        # These roots are created by this test only; no user data is moved.
        with tempfile.TemporaryDirectory(prefix='mrr-publish-volume-') as a, tempfile.TemporaryDirectory(prefix='mrr-publish-volume-', dir=args.workspace) as b:
            source = pathlib.Path(a) / 'stage'
            destination = pathlib.Path(b) / 'final'
            if pathlib.Path(a).stat().st_dev == pathlib.Path(b).stat().st_dev:
                self.skipTest('No second filesystem available')
            source.write_bytes(PAYLOAD)
            result = subprocess.run([args.child, 'publish', str(source), str(destination)], capture_output=True, timeout=20)
            self.assertEqual(result.returncode, 1, result.stderr)
            self.assertIn(b'committed=0', result.stderr)
            self.assertEqual(source.read_bytes(), PAYLOAD)
            self.assertFalse(destination.exists())
            print('Cross-volume rejection:', result.stderr.decode().strip())


if __name__ == '__main__':
    unittest.main(argv=['FilePublicationProcesses.py', *remaining])

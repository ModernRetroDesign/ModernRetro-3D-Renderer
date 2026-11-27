# SPDX-License-Identifier: MIT
"""Strict notice verification with real pinned sources outside a build tree."""
import argparse
import importlib.util
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

sys.dont_write_bytecode = True
p = argparse.ArgumentParser()
p.add_argument('--source', type=Path, required=True)
names = ('json', 'sdl3', 'vulkanheaders', 'volk', 'imgui')
for name in names:
    p.add_argument('--' + name + '-source', type=Path, required=True)
args, remaining = p.parse_known_args()
spec = importlib.util.spec_from_file_location('release_package', args.source / 'tools/release_package.py')
release = importlib.util.module_from_spec(spec)
spec.loader.exec_module(release)
sources = {name: getattr(args, name + '_source') for name in names}


class NoticeSources(unittest.TestCase):
    def test_explicit_sources_match_complete_existing_notices(self):
        expected = (args.source / 'THIRD_PARTY_NOTICES.txt').read_bytes()
        self.assertEqual(release.notice_text(args.source, dependency_sources=sources).encode('utf-8'), expected)

    def test_missing_or_ambiguous_sources_remain_errors(self):
        with tempfile.TemporaryDirectory(prefix='mrr-notice-sources-') as td:
            missing = Path(td)
            with self.assertRaises(FileNotFoundError):
                release.notice_text(args.source, missing)
            with self.assertRaises(ValueError):
                release.notice_text(args.source, dependency_sources={k: v for k, v in sources.items() if k != 'json'})
            with self.assertRaises(ValueError):
                release.notice_text(args.source, missing, dependency_sources=sources)
            # An explicitly selected missing license must not fall back to any
            # available valid source, skip a dependency, or fabricate a notice.
            wrong = dict(sources, json=missing)
            with self.assertRaises(FileNotFoundError):
                release.notice_text(args.source, dependency_sources=wrong)

    def test_cli_checks_real_sources_and_never_rewrites_notice_file(self):
        output = args.source / 'THIRD_PARTY_NOTICES.txt'
        before = output.read_bytes()
        command = [sys.executable, str(args.source / 'tools/release_package.py'), 'notices',
                   '--source', str(args.source), '--output', str(output), '--check']
        for name, path in sources.items():
            command.extend(['--' + name + '-source', str(path)])
        result = subprocess.run(command, capture_output=True, text=True)
        self.assertEqual(result.returncode, 0, result.stderr)
        with tempfile.TemporaryDirectory(prefix='mrr-notice-missing-') as td:
            invalid = command.copy()
            invalid[invalid.index('--json-source') + 1] = td
            result = subprocess.run(invalid, capture_output=True, text=True)
            self.assertNotEqual(result.returncode, 0)
            self.assertIn('LICENSE.MIT', result.stderr)
        self.assertEqual(output.read_bytes(), before)


if __name__ == '__main__':
    unittest.main(argv=['ReleaseNoticeSources.py', *remaining])

#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Hosted-only CI policy contracts; historical filename kept for CI compatibility."""
from pathlib import Path
import re
import unittest

ROOT = Path(__file__).resolve().parents[1]


class HostedOnlyPolicy(unittest.TestCase):
    def test_every_workflow_uses_github_hosted_windows(self):
        workflows = list((ROOT / '.github/workflows').glob('*.y*ml'))
        self.assertTrue(workflows)
        for path in workflows:
            text = path.read_text(encoding='utf-8')
            with self.subTest(workflow=path.name):
                hosts = re.findall(r'^\s+runs-on:\s*(.+)$', text, re.MULTILINE)
                self.assertTrue(hosts)
                self.assertTrue(all(host.strip() == 'windows-2022' for host in hosts), hosts)
                self.assertNotIn('self-hosted', text)
                self.assertNotIn('mrr-native', text)
                self.assertNotIn('qualify_native_gpu', text)
                self.assertNotIn('prepared_native', text)
                self.assertIn('contents: read', text)
                self.assertIn('persist-credentials: false', text)

    def test_no_runner_provisioning_entrypoints_remain(self):
        for name in ('prepare_native_runner.py', 'ci_native_qualification.py'):
            self.assertFalse((ROOT / 'tools' / name).exists())

    def test_ordinary_debug_probe_is_preserved(self):
        script = (ROOT / 'tools/ci_windows_debug.ps1').read_text(encoding='utf-8')
        for flag in ('/MDd', '/Zi', '/FS'):
            self.assertIn(flag, script)
        self.assertIn('compiler.pdb', script)
        self.assertIn('probe.pdb', script)
        self.assertNotIn('RUNNER_REGISTRATION_TOKEN', script)

    def test_complete_public_core_release_and_debug_gates_are_preserved(self):
        text = (ROOT / '.github/workflows/compatibility.yml').read_text(encoding='utf-8')
        self.assertIn('configuration: [Release, Debug]', text)
        self.assertIn('tools/regression.py', text)
        self.assertIn('--level full --jobs 1', text)
        self.assertIn('exit $mrrTestExit', text)

    def test_private_historical_runner_formats_remain_rejected(self):
        import sys
        sys.path.insert(0, str(ROOT / 'tools'))
        import release_package
        for fmt in ('mrr-private-native-ci-settings', 'mrr-private-native-qualification'):
            self.assertIn(fmt, release_package.PRIVATE_FORMATS)
            self.assertIn(fmt, (ROOT / 'cmake/CopyPublicRuntime.cmake').read_text(encoding='utf-8'))


if __name__ == '__main__':
    unittest.main(verbosity=2)

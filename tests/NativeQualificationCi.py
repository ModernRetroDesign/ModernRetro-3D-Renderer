#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Control-plane contracts; no compiler, emulator, renderer or credential execution."""
import copy
import importlib.util
import hashlib
import io
import json
import os
from pathlib import Path
import sys
import tempfile
import unittest
import zipfile
from contextlib import redirect_stdout
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'tools'))
import ci_native_qualification as n
import prepare_native_runner as setup

SHA = 'a' * 40

class Authorization(unittest.TestCase):
    def setUp(self):
        self.env = {'GITHUB_ACTIONS': 'true', 'GITHUB_REPOSITORY': n.REPOSITORY,
            'GITHUB_ACTOR': n.ACTOR, 'GITHUB_EVENT_NAME': 'workflow_dispatch',
            'GITHUB_REF': 'refs/heads/codex/m29-qualification-followup',
            'GITHUB_SHA': SHA, 'MRR_EXPECTED_SOURCE_SHA': SHA, 'SESSIONNAME': 'Console'}

    def test_only_owner_manual_exact_sha_is_authorized(self):
        n.authorize(self.env, SHA)
        for key, values in {
            'GITHUB_ACTIONS': ['false'], 'GITHUB_REPOSITORY': ['other/repo'],
            'GITHUB_ACTOR': ['untrusted-author'], 'GITHUB_EVENT_NAME': ['push','pull_request','pull_request_target'],
            'GITHUB_REF': ['refs/pull/1/merge','refs/heads/arbitrary'],
            'MRR_EXPECTED_SOURCE_SHA': ['', 'b'*40, SHA+';command'], 'GITHUB_SHA': ['b'*40],
            'SESSIONNAME': ['Services']}.items():
            for value in values:
                with self.subTest(key=key, value=value):
                    env = dict(self.env, **{key: value})
                    with self.assertRaises(ValueError):
                        n.authorize(env, SHA)
        with self.assertRaises(ValueError):
            n.authorize(self.env, 'b'*40)

    def test_child_environment_has_no_credentials_or_game_paths(self):
        source = {'Path':'owned-tool-path','SystemRoot':'owned-system', 'GITHUB_TOKEN':'FAKE_TOKEN',
            'ACTIONS_RUNTIME_TOKEN':'FAKE_RUNTIME', 'RUNNER_REGISTRATION_TOKEN':'FAKE_REGISTRATION',
            'GH_TOKEN':'FAKE_GH','MRR_PS1_BIOS':'private-firmware','MRR_GAMES':'private-games',
            'CUSTOM_SECRET':'FAKE_SECRET'}
        result = n.clean_environment(source)
        self.assertEqual(result, {'PATH':'owned-tool-path','SYSTEMROOT':'owned-system'})
        self.assertFalse(any('FAKE_' in value or 'private-' in value for value in result.values()))

class Gate(unittest.TestCase):
    def catalog(self, extra=()):
        return {'tests':[{'name':x} for x in sorted(n.REQUIRED_TESTS | set(extra))]}

    def result(self, names):
        return {'passed':True,'inputsStable':True,'scope':'FULL_CONFIGURED_SUITE','selected':names}

    def test_all_registered_cases_are_retained_not_a_passing_subset(self):
        names, allowed, blocked = n.catalog_scope(self.catalog({'additional-future-native-test'}))
        self.assertIn('additional-future-native-test', allowed)
        self.assertEqual(set(names), set(allowed))
        self.assertFalse(blocked)
        self.assertTrue(n.gate_result(self.result(names), names, blocked))
        for change in ({'passed':False},{'inputsStable':False},{'scope':'TARGETED_ONLY'},
                       {'selected':names[:-1]}):
            with self.subTest(change=change):
                self.assertFalse(n.gate_result(dict(self.result(names), **change), names, blocked))

    def test_prohibited_diagnostic_never_runs_or_counts_as_a_pass(self):
        names, allowed, blocked = n.catalog_scope(self.catalog(set(n.PROHIBITED)))
        self.assertEqual(set(blocked), set(n.PROHIBITED))
        self.assertFalse(set(allowed) & set(n.PROHIBITED))
        self.assertEqual(set(names), set(allowed) | set(blocked))
        self.assertFalse(n.gate_result(self.result(allowed), names, blocked))
        n.verify_plan({'selected':allowed}, names, allowed)
        # Unreviewed-definition/dependency expansion must not reintroduce the diagnostic.
        with self.assertRaisesRegex(ValueError, 'prohibited'):
            n.verify_plan({'selected':names}, names, allowed)

    def test_incomplete_native_gpu_registration_is_a_failure(self):
        with self.assertRaises(ValueError):
            n.catalog_scope({'tests':[{'name':'foundation'}]})
        catalog = self.catalog()
        catalog['tests'].append(dict(catalog['tests'][0]))
        with self.assertRaises(ValueError):
            n.catalog_scope(catalog)
        names, allowed, _ = n.catalog_scope(self.catalog())
        with self.assertRaises(ValueError):
            n.verify_plan({'selected':allowed[:-1]}, names, allowed)

class LocalInputs(unittest.TestCase):
    def test_unknown_settings_and_remote_inputs_fail_before_execution(self):
        for path in ('https://example.invalid/sdk','//server/sdk',r'\\server\sdk','relative-sdk','bad\npath'):
            with self.subTest(path=path), self.assertRaises(ValueError):
                n.checked_local_path(path)
        with tempfile.TemporaryDirectory(prefix='mrr-owned-native-settings-') as temp:
            path = Path(temp) / 'settings.private.json'
            path.write_text(json.dumps({'format':'mrr-private-native-ci-settings','version':1,
                                       'compilerFlags':['/Z7'],'skipTests':['file_publication']}))
            with self.assertRaisesRegex(ValueError, 'Unknown or missing'):
                n.load_settings(path)

    def test_write_never_overwrites_old_evidence(self):
        with tempfile.TemporaryDirectory(prefix='mrr-owned-native-evidence-') as temp:
            path = Path(temp) / 'result.json'
            n.write(path, {'historicalFailure':True})
            original = path.read_bytes()
            with self.assertRaises(FileExistsError):
                n.write(path, {'passed':True})
            self.assertEqual(path.read_bytes(), original)

    def test_fixture_and_gate_files_are_unchanged_by_planning(self):
        paths = [ROOT/'tools/regression.py', ROOT/'CMakeLists.txt', ROOT/'AGENTS.md']
        before = {p:n.digest(p) for p in paths}
        names, allowed, _ = n.catalog_scope({'tests':[{'name':x} for x in n.REQUIRED_TESTS]})
        n.verify_plan({'selected':allowed}, names, allowed)
        self.assertEqual(before, {p:n.digest(p) for p in paths})

class HostPreparation(unittest.TestCase):
    def inputs(self, root):
        sdk = {}
        for key in n.SDK_KEYS:
            path = root / key
            if key == 'MRR_N64_ZIG':
                path.write_text('owned dummy tool, never executed')
            else:
                path.mkdir()
            sdk[key] = str(path)
        for name in ('mrr_ares_native.dll','mrr-state-interface.txt','mrr-progress-interface.txt'):
            (Path(sdk['MRR_ARES_SDK'])/name).write_text('owned dummy input, not a native SDK')
        native = Path(sdk['MRR_SAMEBOY_ROOT'])/'build/lib'
        native.mkdir(parents=True)
        (native/'libsameboy.dll').write_text('owned dummy input, never executed')
        for i in range(5):
            (Path(sdk['MRR_FFMPEG_ROOT'])/(str(i)+'.dll')).write_text('owned dummy decoder input')
        tools = {}
        for key in ('CMAKE_COMMAND','CMAKE_MAKE_PROGRAM','MRR_GLSLANG'):
            path = root / (key+'.exe')
            path.write_text('owned dummy tool, never executed')
            tools[key] = str(path)
        baseline = root/'baseline.json'
        baseline.write_text('{}')
        build = root/'reference'
        build.mkdir()
        (build/'CMakeCache.txt').write_text(''.join(k+':PATH='+v+'\n' for k,v in sdk.items())+
            ''.join(k+':FILEPATH='+v+'\n' for k,v in tools.items())+
            'MRR_M29_UPGRADE_BASELINE:FILEPATH='+str(baseline)+'\n')
        validation = root/'validation.private.json'
        validation.write_text(json.dumps({'VK_INSTANCE_LAYERS':'VK_LAYER_KHRONOS_validation',
            'VK_LAYER_VALIDATE_SYNC':'1','GITHUB_TOKEN':'FAKE_SECRET_NOT_COPIED',
            'MRR_TEST_PS1_FIRMWARE_CONFIG':'FAKE_PRIVATE_FIRMWARE_NOT_COPIED'}))
        return build, validation

    def prepared(self, root):
        build, validation = self.inputs(root)
        host = root/'host'
        # No process, credential or network call is needed for preparation.
        with patch.object(setup.shutil,'which',return_value=str(root/'ordinary-git.exe')), \
             redirect_stdout(io.StringIO()):
            setup.prepare(build, validation, host)
        return host

    def test_prepare_captures_only_pinned_inputs_not_auth_or_firmware(self):
        with tempfile.TemporaryDirectory(prefix='mrr-owned-runner-') as temp:
            host = self.prepared(Path(temp))
            text = (host/'native-qualification.private.json').read_text()
            self.assertNotIn('FAKE_SECRET',text)
            self.assertNotIn('FAKE_PRIVATE_FIRMWARE',text)
            settings = n.load_settings(host/'native-qualification.private.json')
            self.assertEqual(len(settings['sdkIdentities']),9)
            self.assertFalse((host/'r').exists())
            self.assertFalse((host/'.credentials').exists())
            self.assertNotIn('--replace',(host/'RegisterRunner.cmd').read_text())
            self.assertNotIn('--runasservice',(host/'RegisterRunner.cmd').read_text())
            with self.assertRaises(ValueError):
                setup.checked_host(host)
            changed = Path(settings['sdkIdentities'][0]['path'])
            changed.write_text('changed owned fixture')
            with self.assertRaisesRegex(ValueError,'identity changed'):
                n.load_settings(host/'native-qualification.private.json')

    def test_relative_reference_build_resolves_before_local_validation(self):
        with tempfile.TemporaryDirectory(prefix='mrr-owned-runner-relative-') as temp:
            root=Path(temp)
            build,validation=self.inputs(root)
            previous=Path.cwd()
            try:
                os.chdir(root)
                with patch.object(setup.shutil,'which',return_value=str(root/'ordinary-git.exe')), redirect_stdout(io.StringIO()):
                    setup.prepare(Path('reference'),validation,root/'host')
                self.assertTrue((root/'host/native-qualification.private.json').is_file())
            finally:
                os.chdir(previous)

    def test_unverified_download_is_preserved_without_execution_or_extraction(self):
        with tempfile.TemporaryDirectory(prefix='mrr-owned-runner-download-') as temp:
            host = self.prepared(Path(temp))
            original = (host/'native-qualification.private.json').read_bytes()
            data = b'not an official runner'
            with patch.object(setup.urllib.request,'urlopen',return_value=io.BytesIO(data)), \
                 patch.object(setup,'RUNNER_BYTES',len(data)), self.assertRaisesRegex(ValueError,'identity mismatch'):
                setup.download(host)
            self.assertEqual((host/setup.RUNNER_NAME).read_bytes(),data)
            self.assertFalse((host/'r').exists())
            self.assertEqual((host/'native-qualification.private.json').read_bytes(),original)

    def test_unsafe_archive_entry_rejected_before_extraction(self):
        with tempfile.TemporaryDirectory(prefix='mrr-owned-runner-archive-') as temp:
            root=Path(temp)
            host=self.prepared(root)
            data=io.BytesIO()
            with zipfile.ZipFile(data,'w') as z:
                z.writestr('../escape.txt','owned malicious-path fixture')
            raw=data.getvalue()
            with patch.object(setup.urllib.request,'urlopen',return_value=io.BytesIO(raw)), \
                 patch.object(setup,'RUNNER_BYTES',len(raw)), \
                 patch.object(setup,'RUNNER_SHA256',hashlib.sha256(raw).hexdigest()), \
                 self.assertRaisesRegex(ValueError,'Unsafe runner archive'):
                setup.download(host)
            self.assertFalse((root/'escape.txt').exists())
            self.assertFalse((host/'r').exists())

if __name__ == '__main__':
    unittest.main(verbosity=2)

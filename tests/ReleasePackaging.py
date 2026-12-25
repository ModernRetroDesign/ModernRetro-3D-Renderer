# SPDX-License-Identifier: MIT
"""Release-boundary regressions; isolated synthetic files, no commercial data."""
import argparse
import importlib.util
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest
import zipfile

sys.dont_write_bytecode = True
parser = argparse.ArgumentParser()
parser.add_argument('--source', type=Path, required=True)
parser.add_argument('--cmake', required=True)
args, remaining = parser.parse_known_args()
spec = importlib.util.spec_from_file_location('release_package', args.source / 'tools/release_package.py')
release = importlib.util.module_from_spec(spec)
spec.loader.exec_module(release)


class ReleaseBoundary(unittest.TestCase):
    def test_m29_guides_readme_and_acceptance_are_explicit_public_entries(self):
        wanted={'README.md','docs/UserGuide.md','docs/ApplicationExperience.md','docs/Accessibility.md','docs/Localization.md',
                'docs/LocalDiagnostics.md','docs/Upgrading.md','docs/Milestone29ReleaseNotes.md',
                'docs/Milestone29Development.md','docs/Milestone29Verification.md',
                'docs/Milestone29ScopeReview.md','docs/Milestone29Plan.md','docs/DirectGameOpening.md','compatibility/experience-m29-acceptance.json'}
        actual=set(release.public_files(args.source/'cmake/ReleaseFiles.txt'))
        self.assertTrue(wanted<=actual)
        self.assertIn('AI agent under human supervision and direction',
                      (args.source/'README.md').read_text(encoding='utf-8'))
        self.write(self.source,wanted)
        self.manifest.write_text('\n'.join([*self.public,*sorted(wanted)])+'\n',encoding='utf-8')
        stage,archive=self.pack()
        self.assertTrue(wanted<=release.verify_archive(archive)['files'].keys())
        development=self.root/'m29-doc-staging'
        result=subprocess.run([args.cmake,'-DMRR_SOURCE='+str(self.source),'-DMRR_DEST='+str(development),
            '-DMRR_MANIFEST='+str(self.manifest),'-P',str(args.source/'cmake/CopyPublicRuntime.cmake')],capture_output=True)
        self.assertEqual(result.returncode,0,result.stderr.decode(errors='replace'))
        for name in wanted:
            self.assertEqual((development/name).read_bytes(),(self.source/name).read_bytes())
    def test_private_interface_and_diagnostic_formats_are_rejected_under_every_suffix(self):
        import json
        for fmt in ['mrr-ui-preferences','mrr-recent-files','mrr-session-marker','mrr-local-diagnostic-bundle',
                    'mrr-diagnostic-summary','mrr-diagnostic-process-evidence',
                    'mrr-private-native-ci-settings','mrr-private-native-qualification']:
            for suffix in ['json','bin','png']:
                name=f'profiles/assets/renamed-interface.{suffix}'
                payload=json.dumps({'format':fmt,'syntheticSecret':'C:/Fake User/fake.person@example.invalid'}).encode()
                with self.subTest(format=fmt,suffix=suffix),self.assertRaisesRegex(ValueError,'Private progress/input document'):
                    release.public_content(name,payload)
                marker=self.source/name;marker.parent.mkdir(parents=True,exist_ok=True);marker.write_bytes(payload)
                self.manifest.write_text('\n'.join([*self.public,name])+'\n',encoding='utf-8')
                with self.assertRaisesRegex(ValueError,'Private progress/input document'):self.pack()
                self.assertFalse((self.root/'packages').exists(),'Private UI/diagnostic output must be rejected before publication')
                development=self.root/'development'
                command=[args.cmake,'-DMRR_SOURCE='+str(self.source),'-DMRR_DEST='+str(development),
                         '-DMRR_MANIFEST='+str(self.manifest),'-P',str(args.source/'cmake/CopyPublicRuntime.cmake')]
                staged=subprocess.run(command,capture_output=True)
                self.assertNotEqual(staged.returncode,0)
                self.assertIn(b'Private progress/input',staged.stderr)
                self.assertFalse((development/name).exists(),'CMake runtime copy must also exclude private UI/diagnostic JSON')
        for name in ['profiles/assets/session.lock','profiles/assets/ui.lock','profiles/assets/recent-files.lock','profiles/assets/recent-files.json','profiles/assets/.mrr-diagnostic-123/report.tmp']:
            with self.subTest(name=name),self.assertRaisesRegex(ValueError,'Private application'):release.relative(name)
    def test_private_recording_marker_is_rejected_only_in_avi_container(self):
        for name in ['profiles/assets/local.bin','assets/demo/movie.webm']:
            with self.subTest(name=name),self.assertRaisesRegex(ValueError,'Private recording'):
                release.public_content(name,b'RIFF\0\0\0\0AVI MRR_PRIVATE_RECORDING')
        release.public_content('ModernRetro3dRenderer.exe',b'MZoriginal implementation string MRR_PRIVATE_RECORDING')
    def test_private_renderer_cache_is_rejected_under_any_extension(self):
        for name in ['profiles/assets/cache.bin','assets/demo/cache.png']:
            with self.subTest(name=name),self.assertRaisesRegex(ValueError,'Private renderer cache'):
                release.public_content(name,b'MRRVKC1\noriginal synthetic bytes')
    def test_private_scene_capture_is_rejected_under_any_extension(self):
        self.assertIn('mrr_scene_viewer.exe',release.TOOLS)
        for path in ['captures/one.mrrscene','assets/screenshots/image.png','profiles/private/scene.json']:
            with self.subTest(path=path),self.assertRaises(ValueError):release.relative(path)
        for name in ['profiles/assets/renamed.bin','profiles/assets/renamed.png','profiles/assets/renamed.json']:
            with self.subTest(name=name),self.assertRaisesRegex(ValueError,'Private presentation capture'):
                release.public_content(name,b'MRRSCN1\n'+b'original owned test bytes')
    def test_renamed_capture_is_rejected_before_any_release_output_exists(self):
        for name in ['profiles/assets/renamed.bin','profiles/assets/renamed.png']:
            with self.subTest(name=name):
                marker=self.source/name
                marker.parent.mkdir(parents=True,exist_ok=True)
                marker.write_bytes(b'MRRSCN1\noriginal synthetic capture marker')
                self.manifest.write_text('\n'.join([*self.public,name])+'\n',encoding='utf-8')
                with self.assertRaisesRegex(ValueError,'Private presentation capture'):
                    self.pack()
                self.assertFalse((self.root/'packages').exists(),
                                 'A rejected capture must not be copied into a release stage or archive')
    def test_renamed_renderer_outputs_are_rejected_before_release_staging(self):
        for payload,message in [(b'MRRVKC1\noriginal synthetic cache','Private renderer cache'),
                                (b'RIFF\0\0\0\0AVI '+b'original synthetic AVI header '*8+b'MRR_PRIVATE_RECORDING','Private recording')]:
            for name in ['profiles/assets/renamed-render.bin','profiles/assets/renamed-render.png']:
                with self.subTest(name=name,message=message):
                    marker=self.source/name;marker.parent.mkdir(parents=True,exist_ok=True);marker.write_bytes(payload)
                    self.manifest.write_text('\n'.join([*self.public,name])+'\n',encoding='utf-8')
                    with self.assertRaisesRegex(ValueError,message):self.pack()
                    self.assertFalse((self.root/'packages').exists(),'Private renderer output must be rejected before any release stage/archive')
    def test_original_art_cli_is_an_explicitly_supported_release_tool(self):
        self.assertIn('mrr_art_batch.exe',release.TOOLS)
        self.write(self.runtime,['mrr_art_batch.exe'])
        stage,archive=release.package(self.source,self.runtime,self.root/'art-packages',self.manifest,'0.14.0',tools=['mrr_art_batch.exe'])
        self.assertIn('mrr_art_batch.exe',release.verify_archive(archive)['files'])
        self.assertTrue((stage/'mrr_art_batch.exe').is_file())
    def test_private_save_payloads_are_rejected_even_if_allowlisted(self):
        for name in ['profiles/saves/slot.bin','compatibility/private-saves/slot.bin',
                     'profiles/games/save.ram','profiles/games/save.eeprom','profiles/games/save.flash',
                     'assets/demo/save.ram.save-backup-1','profiles/assets/save.eeprom.save-tmp-2',
                     'profiles/states/slot.bin','assets/slot-1.mrrstate','assets/slot-1.previous.mrrstate',
                     'profiles/games/.mrr-state-stage-123','assets/quick.mrrstate.tmp']:
            with self.subTest(name=name), self.assertRaises(ValueError):
                release.relative(name)

    def test_private_progress_and_controller_metadata_cannot_be_renamed_into_public_json(self):
        import json
        for format in release.PRIVATE_FORMATS:
            with self.subTest(format=format):
                (self.source/'profiles/games/original.json').write_text(json.dumps(dict(format=format,version=1)),encoding='utf-8')
                with self.assertRaisesRegex(ValueError,'Private progress/input'):
                    self.pack()
        for name in ['profiles/games/card-1.mcd','profiles/games/card-2.mcd','profiles/games/battery.sav',
                     'profiles/games/controllers.json','profiles/games/save.ram.progress-device.json',
                     'profiles/controllers/preferences.json','profiles/memory-cards/profile.bin']:
            with self.subTest(name=name),self.assertRaises(ValueError):
                release.relative(name)

    def setUp(self):
        self.owned = tempfile.TemporaryDirectory(prefix='mrr-release-test-')
        self.root = Path(self.owned.name)
        self.source, self.runtime = self.root / 'source', self.root / 'runtime'
        self.public = [*sorted(release.ROOT_FILES), 'profiles/games/original.json']
        self.write(self.source, self.public)
        self.write(self.runtime, release.runtime_files(False, False, [], []))
        self.manifest = self.root / 'allowlist.txt'
        self.manifest.write_text('\n'.join(self.public) + '\n', encoding='utf-8')

    def tearDown(self):
        # Only the unique fixture directory created by setUp is recursively removed.
        self.assertEqual(self.root.resolve().parent, Path(tempfile.gettempdir()).resolve())
        self.assertTrue(self.root.name.startswith('mrr-release-test-'))
        self.owned.cleanup()

    @staticmethod
    def write(root, names):
        for name in names:
            p = root / name
            p.parent.mkdir(parents=True, exist_ok=True)
            p.write_text('Original synthetic fixture: ' + name, encoding='utf-8')

    def pack(self):
        return release.package(self.source, self.runtime, self.root / 'packages', self.manifest, '0.14.0')

    def test_private_and_unknown_files_are_never_collected(self):
        private = ['profiles/generated/private/draft.json', 'profiles/analysis/recording.json',
                   'profiles/community-quarantine/unreviewed.json', 'profiles/games/not-reviewed.json']
        self.write(self.source, private)
        self.write(self.runtime, [*private, 'mrr_tests.exe', 'private-game.bin', 'compiler.exe'])
        stage, archive = self.pack()
        self.assertEqual(release.verify_archive(archive)['files'].keys(), {*self.public, *release.runtime_files(False, False, [], [])})
        for name in private:
            self.assertTrue((self.source / name).exists())
            self.assertFalse((stage / name).exists())
        self.assertEqual((stage / 'LICENSE').read_bytes(), (self.source / 'LICENSE').read_bytes())

    def test_repeated_packages_are_fresh_and_preserve_previous_work(self):
        first, first_zip = self.pack()
        self.write(first, ['profiles/generated/preserved-user-work.json'])
        second, second_zip = self.pack()
        self.assertNotEqual(first, second)
        self.assertNotEqual(first_zip, second_zip)
        self.assertTrue((first / 'profiles/generated/preserved-user-work.json').exists())
        self.assertFalse((second / 'profiles/generated').exists())
        release.verify_archive(first_zip)
        release.verify_archive(second_zip)

    def test_invalid_allowlists_are_rejected(self):
        for bad in ['../escape.json', '/absolute.json', 'C:/outside.json', 'profiles\\outside.json',
                    'profiles/generated/private.json', 'profiles/analysis/private.json', 'profiles/CON.json',
                    'profiles/games/./original.json', 'profiles/games/original.json ', 'profiles/games/ORIGINAL.json']:
            with self.subTest(path=bad):
                self.manifest.write_text('\n'.join([*self.public, bad]) + '\n', encoding='utf-8')
                with self.assertRaises((ValueError, OSError)):
                    self.pack()

    def test_missing_notice_and_unsupported_binary_fail_before_publication(self):
        (self.source / 'THIRD_PARTY_NOTICES.txt').unlink()
        with self.assertRaises(OSError):
            self.pack()
        self.assertFalse((self.root / 'packages').exists())
        with self.assertRaises(ValueError):
            release.runtime_files(True, True, ['private-rom.nes'], [])
        with self.assertRaises(ValueError):
            release.runtime_files(False, False, [], ['compiler.exe'])

    def test_decoder_linked_application_requires_corresponding_source_package(self):
        (self.runtime / 'ModernRetro3dRenderer.exe').write_bytes(b'PE synthetic import avformat-62.dll')
        with self.assertRaisesRegex(ValueError, 'corresponding source'):
            self.pack()
        self.assertFalse((self.root / 'packages').exists())

    def test_archive_payload_and_digest_are_checked(self):
        _, archive = self.pack()
        with zipfile.ZipFile(archive, 'a') as z:
            z.writestr('ModernRetro3dRenderer/profiles/generated/private.json', 'private synthetic marker')
        with self.assertRaises(ValueError):
            release.verify_archive(archive)

    def test_native_package_names_are_explicit(self):
        names = release.runtime_files(True, True, ['skydock.gb', 'ModernRetro3dRendererPS1Demo.exe'], ['mrr_profile_workbench.exe'])
        self.assertTrue({'LICENSE.Ares', 'LICENSE.N64', 'LICENSE.ymfm', 'LICENSE.SameBoy', 'mrr_ares_native.dll', 'libsameboy.dll'} <= set(names))
        self.assertFalse(any('wla-' in name or 'tests' in name for name in names))

    def test_cmake_staging_uses_the_same_public_allowlist(self):
        self.write(self.source, ['profiles/generated/private.json', 'profiles/games/unknown.json'])
        output = self.root / 'development'
        output.mkdir()
        command = [args.cmake, '-DMRR_SOURCE=' + str(self.source), '-DMRR_DEST=' + str(output),
                   '-DMRR_MANIFEST=' + str(self.manifest), '-P', str(args.source / 'cmake/CopyPublicRuntime.cmake')]
        subprocess.run(command, check=True, capture_output=True)
        self.assertFalse((output / 'profiles/generated').exists())
        self.assertFalse((output / 'profiles/games/unknown.json').exists())
        with self.manifest.open('a', encoding='utf-8') as f:
            f.write('profiles/generated/private.json\n')
        self.assertNotEqual(subprocess.run(command, capture_output=True).returncode, 0)
        original = self.manifest.read_text(encoding='utf-8').replace('profiles/generated/private.json\n', '')
        for private in ['profiles/states/private.json', 'profiles/StateS/private.json', 'profiles/games/quick.mrrstate', 'profiles/games/quick.mrrstate.previous', 'profiles/games/.mrr-state-lock']:
            self.manifest.write_text(original + private + '\n', encoding='utf-8')
            self.assertNotEqual(subprocess.run(command, capture_output=True).returncode, 0)
        import json
        self.manifest.write_text(original,encoding='utf-8')
        for format in release.PRIVATE_FORMATS:
            (self.source/'profiles/games/original.json').write_text(json.dumps(dict(format=format,version=1)),encoding='utf-8')
            result=subprocess.run(command,capture_output=True)
            self.assertNotEqual(result.returncode,0)
            self.assertIn(b'Private progress/input',result.stderr)

    def test_linked_source_cannot_escape_allowlist(self):
        target = self.source / 'profiles/games/original.json'
        target.unlink()
        outside = self.root / 'outside.json'
        outside.write_text('Private synthetic marker', encoding='utf-8')
        try:
            target.symlink_to(outside)
        except OSError:
            if sys.platform != 'win32':
                raise
            # Junctions need no symlink privilege on Windows. Both endpoints
            # stay inside this owned temporary fixture, including cleanup.
            target.parent.rmdir()
            outside_dir = self.root / 'outside-directory'
            self.write(outside_dir, ['original.json'])
            result = subprocess.run(['cmd.exe', '/d', '/c', 'mklink', '/J', str(target.parent), str(outside_dir)], capture_output=True)
            if result.returncode != 0:
                self.skipTest('Host prohibits both symlink and junction creation')
        with self.assertRaises(ValueError):
            self.pack()


if __name__ == '__main__':
    unittest.main(argv=[sys.argv[0], *remaining], verbosity=2)

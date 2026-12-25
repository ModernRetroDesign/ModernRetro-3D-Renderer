# SPDX-License-Identifier: MIT
"""Build local allowlisted runtime archives and reproduce pinned runtime notices.

Uses only the existing Python standard library. Never copies a development tree
recursively, removes old packages, or changes an upstream license/source file.
"""
from __future__ import annotations

import argparse
from datetime import datetime, timezone
import hashlib
import json
from pathlib import Path, PurePosixPath
import re
import shutil
import stat
import subprocess
import sys
import tempfile
import zipfile


PRIVATE = {'generated', 'analysis', 'community-quarantine', 'test-results', '.git', 'saves', 'private-saves', 'states', 'save-states', 'savestates', 'controllers', 'controller-profiles', 'memory-cards', 'game-saves', 'private', 'captures', 'screenshots', 'private-scene-captures', 'offline-screenshots'}
PRIVATE_FORMATS = {'mrr-private-progress-export','mrr-private-progress-device','mrr-controller-preferences','mrr-controller-profile','mrr-game-set','mrr-private-launch','mrr-private-offline-usage',
                   'mrr-private-startup-report','mrr-private-renderer-cache-directory','mrr-private-pipeline-cache-index','mrr-private-vulkan-pipeline-cache','mrr-private-photo-bookmark','mrr-private-recording-session','mrr-display-preferences','mrr-presentation-preferences','mrr-display-output-preferences',
                   'mrr-ui-preferences','mrr-recent-files','mrr-session-marker','mrr-local-diagnostic-bundle','mrr-diagnostic-summary','mrr-diagnostic-process-evidence',
                   'mrr-private-native-ci-settings','mrr-private-native-qualification'}
ROOT_FILES = {'LICENSE', 'THIRD_PARTY_LICENSES.md', 'THIRD_PARTY_NOTICES.txt'}
PUBLIC_ROOT_FILES = ROOT_FILES | {'README.md'}
STATE_GUIDES = {'docs/SaveStates.md', 'docs/SaveStateCapabilityAudit.md', 'docs/RemasterProjects.md',
                'docs/GameSaves.md', 'docs/ControllerProfiles.md', 'docs/LaunchPreflight.md',
                'docs/DiscMedia.md', 'docs/GameProgressCapabilities.md', 'docs/Milestone26DiscInvestigation.md',
                'docs/SaveStateCapabilityMatrix.md', 'docs/SceneCaptures.md', 'docs/RendererPresentation.md',
                'docs/RendererPresentationCapabilities.md', 'docs/Milestone28Performance.md',
                'docs/Milestone28ImplementationReport.md', 'docs/Milestone28Licensing.md', 'docs/Milestone28ScopeReview.md',
                'docs/Milestone28Verification.md', 'docs/Milestone28Baseline.md',
                'docs/UserGuide.md', 'docs/ApplicationExperience.md', 'docs/Accessibility.md', 'docs/Localization.md',
                'docs/LocalDiagnostics.md', 'docs/Upgrading.md', 'docs/Milestone29ReleaseNotes.md',
                'docs/Milestone29Development.md', 'docs/Milestone29Verification.md',
                'docs/Milestone29ScopeReview.md', 'docs/Milestone29Plan.md', 'docs/DirectGameOpening.md'}
TOOLS = {'mrr_profile_check.exe', 'mrr_profile_workbench.exe', 'mrr_profile_exchange.exe', 'mrr_compatibility_runner.exe', 'mrr_character_bake.exe', 'mrr_art_batch.exe', 'mrr_scene_viewer.exe'}


def demand(condition: bool, message: str) -> None:
    if not condition:
        raise ValueError(message)


def relative(name: str) -> str:
    demand(bool(name) and name == name.strip() and '\\' not in name and ':' not in name and ';' not in name,
           'Invalid release path')
    p = PurePosixPath(name)
    demand('.mrrstate' not in p.name.casefold() and not p.name.casefold().startswith('.mrr-state-'), 'Private native state payload rejected')
    demand(not any(part.casefold().startswith('.mrr-diagnostic-') or part.casefold() in {'session.lock','ui.lock','recent-files.lock','recent-files.json'} for part in p.parts),
           'Private application journal/staging path rejected')
    demand(not p.is_absolute() and p.as_posix() == name and all(x not in {'.', '..'} for x in p.parts),
           'Release path must be normalized and relative')
    demand(not any(x.casefold() in PRIVATE for x in p.parts), 'Private release path rejected')
    for part in p.parts:
        demand(part.casefold() not in {'save.ram','save.eeprom','save.flash','battery.sav','card-1.mcd','card-2.mcd','controllers.json','.mrr-save-lock'} and '.save-backup-' not in part.casefold() and '.save-tmp-' not in part.casefold() and '.progress-device.json' not in part.casefold(), 'Private save/input payload rejected')
        demand(part == part.rstrip(' .') and not re.search(r'[<>"|?*\x00-\x1f]', part), 'Invalid release filename')
        demand(part.split('.')[0].upper() not in {'CON', 'PRN', 'AUX', 'NUL', *(f'COM{n}' for n in range(1, 10)),
                                                  *(f'LPT{n}' for n in range(1, 10))}, 'Reserved release filename')
    return name


def public_content(name: str, data: bytes) -> None:
    demand(not (data.startswith(b'RIFF') and data[8:12]==b'AVI ' and b'MRR_PRIVATE_RECORDING' in data[:65536]),
           'Private recording rejected even under a renamed public path')
    demand(not data.startswith(b'MRRVKC1\n') and PurePosixPath(name).suffix.casefold() != '.mrrvkcache',
           'Private renderer cache rejected even under a renamed public path')
    demand(PurePosixPath(name).suffix.casefold() != '.mrrscene' and not data.startswith(b'MRRSCN1\n'),
           'Private presentation capture rejected even under a renamed public path')
    # M29's bounded private JSON is also rejected when renamed as an image or
    # binary asset. This is a format gate, not arbitrary binary-data redaction.
    if PurePosixPath(name).suffix.casefold() != '.json' and not data.lstrip().startswith(b'{'):
        return
    demand(len(data)<=16*1024*1024,'Public JSON document exceeds the inspected bound')
    try:
        value=json.loads(data)
    except (ValueError,UnicodeError):
        return  # Existing profile/schema validators handle JSON syntax separately.
    demand(not isinstance(value,dict) or value.get('format') not in PRIVATE_FORMATS,
           'Private progress/input document rejected even under a renamed public path')


def source_file(root: Path, name: str) -> Path:
    name = relative(name)
    root = root.resolve(strict=True)
    current = root
    for part in PurePosixPath(name).parts:
        current = current / part
        s = current.lstat()
        demand(not stat.S_ISLNK(s.st_mode) and not getattr(s, 'st_file_attributes', 0) & stat.FILE_ATTRIBUTE_REPARSE_POINT,
               'Linked/reparse release source rejected')
    demand(current.is_file() and current.resolve().is_relative_to(root), 'Missing or escaping release source')
    # Inspect capture/cache magic and bounded AVI privacy headers for every suffix
    # before package() creates any output.
    # Archive verification is defense in depth, not the first privacy boundary.
    with current.open('rb') as stream:
        public_content(name, stream.read(65536))
    if current.suffix.casefold()=='.json':
        demand(current.stat().st_size<=16*1024*1024,'Public JSON document exceeds the inspected bound')
        public_content(name,current.read_bytes())
    return current


def public_files(manifest: Path) -> list[str]:
    result = []
    seen = set()
    for line in manifest.read_text(encoding='utf-8').splitlines():
        if not line or line.startswith('#'):
            continue
        name = relative(line)
        demand(name in PUBLIC_ROOT_FILES or name in STATE_GUIDES or name.startswith(('profiles/', 'compatibility/', 'assets/demo/')),
               'Unapproved public-runtime category')
        demand(name.casefold() not in seen, 'Duplicate release entry')
        seen.add(name.casefold())
        result.append(name)
    demand(ROOT_FILES <= set(result), 'Required release notices missing from allowlist')
    return result


NOTICE_DEPENDENCIES = ('json', 'sdl3', 'vulkanheaders', 'volk', 'imgui')


def notice_text(source: Path, dependencies: Path | None = None, *,
                dependency_sources: dict[str, Path] | None = None) -> str:
    if dependency_sources is None:
        demand(dependencies is not None, 'Dependency source locations are required')
        sources = {name: dependencies / (name + '-src') for name in NOTICE_DEPENDENCIES}
    else:
        demand(dependencies is None and set(dependency_sources) == set(NOTICE_DEPENDENCIES),
               'Specify all five dependency sources, without a legacy dependency root')
        sources = dependency_sources
    sections: list[tuple[str, str]] = []

    def read(path: Path) -> str:
        return path.read_text(encoding='utf-8').replace('\r\n', '\n')

    def full(label: str, path: Path) -> None:
        text = read(path)
        demand(bool(text.strip()), 'Empty notice source: ' + label)
        sections.append((label, text))

    def stb(label: str, path: Path) -> None:
        text = read(path)
        marker = text.rfind('ALTERNATIVE A - MIT License')
        demand(marker >= 0, 'Missing pinned stb license: ' + label)
        start = text.rfind('/*', 0, marker)
        end = text.find('*/', marker)
        demand(start >= 0 and end > marker, 'Invalid pinned stb notice')
        sections.append((label + ' (MIT option available; upstream alternatives retained)', text[start:end + 2]))

    j = sources['json']
    s = sources['sdl3']
    i = sources['imgui']
    full('nlohmann/json v3.12.0 — LICENSE.MIT', j / 'LICENSE.MIT')
    for name in ('thirdparty/hedley/hedley.hpp', 'detail/conversions/to_chars.hpp', 'detail/output/serializer.hpp'):
        text = read(j / 'include/nlohmann' / name)
        credits = '\n'.join(line for line in text.splitlines() if line.startswith('// SPDX-'))
        demand('SPDX-FileCopyrightText:' in credits and 'SPDX-License-Identifier: MIT' in credits, 'Missing JSON credits')
        sections.append(('JSON embedded component — ' + name, credits + '\n\n' + read(j / 'LICENSE.MIT')))
    full('SDL3 release-3.4.16 — LICENSE.txt', s / 'LICENSE.txt')
    full('SDL HIDAPI — selected BSD-3-Clause option', s / 'src/hidapi/LICENSE-bsd.txt')
    full('SDL yuv2rgb — BSD-3-Clause', s / 'src/video/yuv2rgb/LICENSE')
    stb('SDL stb_image 2.30', s / 'src/video/stb_image.h')
    # Preserve distinct source notices of selected fallback families, including
    # SunPro and qsort. Never copy implementation or bundled font/image data.
    seen = set()
    for folder in ('libm', 'stdlib', 'hidapi/windows', 'hidapi/hidapi', 'joystick/hidapi'):
        for path in sorted((s / 'src' / folder).rglob('*')):
            if path.suffix not in {'.c', '.h'}:
                continue
            for block in re.findall(r'/\*.*?\*/', read(path), re.S):
                if not re.search('copyright', block, re.I) or not re.search(r'permission|redistribution|notice|public domain|licen[cs]', block, re.I):
                    continue
                canonical = re.sub(r'\s+', ' ', re.sub(r'^\s*\* ?', '', block, flags=re.M)).strip()
                if canonical in seen:
                    continue
                seen.add(canonical)
                sections.append(('SDL source notice — ' + path.relative_to(s).as_posix(), block))
    full('Vulkan-Headers vulkan-sdk-1.4.321.0 — LICENSE.md', sources['vulkanheaders'] / 'LICENSE.md')
    # These declaration headers have per-file notices in addition to LICENSE.md.
    header_credits = set()
    for path in sorted((sources['vulkanheaders'] / 'include').rglob('*.h')):
        text = read(path)
        for block in re.findall(r'/\*.*?\*/', text, re.S):
            if re.search('copyright', block, re.I) and re.search(r'SPDX-License-Identifier|Permission is hereby granted', block):
                if block not in header_credits:
                    header_credits.add(block)
                    sections.append(('Vulkan header notice — ' + path.relative_to(sources['vulkanheaders']).as_posix(), block))
    full('Apache-2.0 full terms for applicable Khronos material', source / 'third_party/licenses/Apache-2.0.txt')
    full('Application volk vulkan-sdk-1.4.321.0 — LICENSE.md', sources['volk'] / 'LICENSE.md')
    full('Dear ImGui v1.91.9b — LICENSE.txt', i / 'LICENSE.txt')
    for name in ('imstb_truetype.h', 'imstb_rectpack.h', 'imstb_textedit.h'):
        stb('Dear ImGui embedded ' + name, i / name)
    font = read(i / 'imgui_draw.cpp')
    start = font.rfind('// ProggyClean.ttf')
    end = font.find('#ifndef IMGUI_DISABLE_DEFAULT_FONT', start)
    demand(start >= 0 and end > start and 'Tristan Grimmer' in font[start:end], 'Missing default font attribution')
    mit = read(i / 'LICENSE.txt')
    # The pinned font explicitly declares MIT. Retain its original attribution
    # and the complete, unchanged standard MIT permission/disclaimer text.
    sections.append(('Embedded ProggyClean font — MIT', font[start:end].strip() + '\n\n' + mit[mit.index('Permission is hereby granted'):]))
    full('dr_libs decoder additions — upstream license alternatives', source / 'third_party/dr_libs/LICENSE')
    for name in ('dr_wav.h', 'dr_flac.h'):
        text = read(source / 'third_party/dr_libs' / name)
        start = text.rfind('/*')
        demand(start >= 0 and 'Copyright' in text[start:] and 'Permission is hereby granted' in text[start:], 'Missing dr_libs decoder notice')
        sections.append(('dr_libs ' + name + ' — unmodified per-file terms (MIT-0 option selected)', text[start:]))
    full('stb_vorbis decoder addition — MIT option selected; upstream alternatives retained', source / 'third_party/stb/LICENSE')
    full('Optional FFmpeg 8.0.3 shared libraries — upstream LICENSE.md (disabled GPL/nonfree/version3 features)', source / 'third_party/ffmpeg/LICENSE.md')
    full('Optional FFmpeg 8.0.3 — full LGPL 2.1 terms; corresponding source/build materials accompany enabled packages', source / 'third_party/ffmpeg/COPYING.LGPLv2.1')
    output = ['ModernRetro3dRenderer runtime third-party notices\n',
              'Generated from the existing pinned source texts. Upstream terms remain unchanged.\n'
              'Emulator/component notices also accompany native DLLs as LICENSE.Ares, LICENSE.ymfm, LICENSE.N64 and LICENSE.SameBoy when enabled.\n'
              'Release archives built by mrr_release exclude test executables, compilers, assemblers, developer SDKs and private authoring data.\n']
    for label, text in sections:
        output.append('\n' + '=' * 78 + '\n' + label + '\n' + '=' * 78 + '\n\n' + text.rstrip() + '\n')
    return ''.join(output)


def runtime_files(ares: bool, sameboy: bool, homebrew: list[str], tools: list[str]) -> list[str]:
    files = ['ModernRetro3dRenderer.exe']
    for name in tools:
        demand(name in TOOLS, 'Unapproved release tool')
        files.append(name)
    for name in ('scene', 'sprite', 'advanced', 'shadow', 'post', 'sky'):
        files.extend(f'shaders/{name}.{stage}.spv' for stage in ('vert', 'frag'))
    if ares:
        files.extend(('mrr_ares_native.dll', 'LICENSE.Ares', 'LICENSE.ymfm', 'LICENSE.N64'))
    if sameboy:
        files.extend(('libsameboy.dll', 'LICENSE.SameBoy'))
    allowed = {'signalyard.nes', 'signalyard-composite.nes', 'interface.nes', 'audio.nes', 'relay.sms', 'relay.md', 'relay.sfc', 'mode7.sfc', 'relay.gba',
               'ModernRetro3dRendererN64Demo.z64', 'ModernRetro3dRendererPS1Demo.exe', 'skydock.gb',
               'cinematic.nes','ModernRetro3dRendererN64Cinematic.z64'}
    for name in homebrew:
        demand(name in allowed, 'Unapproved homebrew payload')
        demand(sameboy if name == 'skydock.gb' else ares, 'Homebrew does not match enabled backend')
        files.append('assets/homebrew/' + name)
    return files


def digest(path: Path) -> str:
    return hashlib.sha256(path.read_bytes()).hexdigest()


def verify_archive(archive: Path, expected: dict[str, str] | None = None) -> dict:
    with zipfile.ZipFile(archive) as z:
        entries = z.namelist()
        demand(len(entries) == len({n.casefold() for n in entries}), 'Duplicate archive paths')
        demand(all(n.startswith('ModernRetro3dRenderer/') and relative(n) for n in entries), 'Unsafe archive path')
        manifest = json.loads(z.read('ModernRetro3dRenderer/release-manifest.json'))
        demand(manifest['format'] == 'mrr-release-manifest' and manifest['version'] == 1, 'Unsupported release manifest')
        files = manifest['files']
        demand(set(entries) == {'ModernRetro3dRenderer/' + n for n in files} | {'ModernRetro3dRenderer/release-manifest.json'}, 'Unexpected release payload')
        if expected is not None:
            demand(files == expected, 'Release payload differs from reviewed inputs')
        for name, sha in files.items():
            relative(name)
            data=z.read('ModernRetro3dRenderer/' + name)
            public_content(name,data)
            demand(hashlib.sha256(data).hexdigest() == sha, 'Release digest mismatch')
        demand(ROOT_FILES <= files.keys(), 'Missing release notices')
        decoder_names={'avformat-62.dll','avcodec-62.dll','avutil-60.dll','swscale-9.dll','swresample-6.dll'}
        if decoder_names & files.keys():
            required={*decoder_names,'third_party/ffmpeg/identity.json','third_party/ffmpeg/LICENSE.md',
                      'third_party/ffmpeg/COPYING.LGPLv2.1','third_party/ffmpeg/source/ffmpeg-8.0.3.tar.xz',
                      'third_party/ffmpeg/source/build_ffmpeg_sdk.py','third_party/ffmpeg/source/configuration.txt',
                      'third_party/ffmpeg/source/CHANGES.txt','third_party/ffmpeg/tools/build_ffmpeg_sdk.py',
                      'third_party/ffmpeg/tools/verify_ffmpeg_sdk.py','third_party/ffmpeg/README.txt'}
            demand(required<=files.keys(),'Decoder release is missing corresponding source, terms or build materials')
            identity=json.loads(z.read('ModernRetro3dRenderer/third_party/ffmpeg/identity.json'))
            demand(identity['version']=='8.0.3' and identity['runtimeLicense']=='LGPL-2.1-or-later' and not identity['upstreamChanges'],'Unreviewed packaged decoder')
            demand(files['third_party/ffmpeg/source/ffmpeg-8.0.3.tar.xz']==identity['sourceSha256'],'Packaged decoder corresponding source differs')
            for name in decoder_names:
                demand(files[name]==identity['files']['bin/'+name],'Packaged decoder library identity mismatch')
        return manifest


def package(source: Path, runtime: Path, output: Path, manifest: Path, version: str,
            ares: bool = False, sameboy: bool = False, homebrew: list[str] = (), tools: list[str] = (),
            ffmpeg: Path | None = None) -> tuple[Path, Path]:
    demand(bool(re.fullmatch(r'[0-9]+\.[0-9]+\.[0-9]+', version)), 'Invalid release version')
    public = public_files(manifest)
    native = runtime_files(ares, sameboy, list(homebrew), list(tools))
    names = public + native
    demand(len(names) == len({n.casefold() for n in names}), 'Release input collision')
    # Validate every input before creating an output. New unique directories
    # prevent stale files; existing builds, private profiles and old packages stay intact.
    inputs = {n: source_file(source, n) for n in public} | {n: source_file(runtime, n) for n in native}
    decoder_dlls=['avformat-62.dll','avcodec-62.dll','avutil-60.dll','swscale-9.dll','swresample-6.dll']
    # PE import strings are present in decoder-enabled binaries. Refuse a release
    # missing its matching source package, even if a caller omits --ffmpeg-sdk.
    decoder_linked=any(name.encode() in inputs['ModernRetro3dRenderer.exe'].read_bytes() for name in decoder_dlls)
    demand(not decoder_linked or ffmpeg is not None,'Decoder-enabled application requires audited --ffmpeg-sdk and corresponding source')
    if ffmpeg is not None:
        subprocess.run([sys.executable,str(source/'tools/verify_ffmpeg_sdk.py'),'--sdk',str(ffmpeg)],check=True,capture_output=True)
        identity=json.loads((ffmpeg/'identity.json').read_text())
        for name in decoder_dlls:
            library=source_file(runtime,name)
            demand(digest(library)==identity['files']['bin/'+name],'Packaged decoder runtime differs from audited SDK')
            inputs[name]=library
        for name in ['identity.json','LICENSE.md','COPYING.LGPLv2.1','source/ffmpeg-8.0.3.tar.xz',
                     'source/build_ffmpeg_sdk.py','source/configuration.txt','source/CHANGES.txt']:
            inputs['third_party/ffmpeg/'+name]=source_file(ffmpeg,name)
        for name in ['build_ffmpeg_sdk.py','verify_ffmpeg_sdk.py']:
            inputs['third_party/ffmpeg/tools/'+name]=source_file(source,'tools/'+name)
        inputs['third_party/ffmpeg/README.txt']=source_file(source,'third_party/ffmpeg/README.txt')
    output.mkdir(parents=True, exist_ok=True)
    output_stat = output.lstat()
    demand(not output.is_symlink() and not getattr(output_stat, 'st_file_attributes', 0) & stat.FILE_ATTRIBUTE_REPARSE_POINT,
           'Linked output root rejected')
    stamp = datetime.now(timezone.utc).strftime('%Y%m%dT%H%M%SZ')
    stage = Path(tempfile.mkdtemp(prefix=f'ModernRetro3dRenderer-{version}-{stamp}-', dir=output))
    demand(stage.resolve().parent == output.resolve(), 'Release output escaped destination')
    hashes = {}
    for name, path in inputs.items():
        target = stage / name
        target.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(path, target)
        hashes[name] = digest(target)
    metadata = {'format': 'mrr-release-manifest', 'version': 1, 'projectVersion': version, 'files': hashes}
    (stage / 'release-manifest.json').write_text(json.dumps(metadata, indent=2) + '\n', encoding='utf-8')
    archive = Path(str(stage) + '.zip')
    with zipfile.ZipFile(archive, 'x', zipfile.ZIP_DEFLATED, compresslevel=6) as z:
        for name in [*hashes, 'release-manifest.json']:
            z.write(stage / name, 'ModernRetro3dRenderer/' + name)
    verify_archive(archive, hashes)
    return stage, archive


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    actions = parser.add_subparsers(dest='action', required=True)
    notices = actions.add_parser('notices')
    notices.add_argument('--source', type=Path, required=True)
    notices.add_argument('--dependencies', type=Path)
    for name in NOTICE_DEPENDENCIES:
        notices.add_argument('--' + name + '-source', type=Path)
    notices.add_argument('--output', type=Path, required=True)
    notices.add_argument('--check', action='store_true')
    release = actions.add_parser('package')
    for name in ('source', 'runtime', 'output', 'manifest'):
        release.add_argument('--' + name, type=Path, required=True)
    release.add_argument('--version', required=True)
    release.add_argument('--ares', action='store_true')
    release.add_argument('--sameboy', action='store_true')
    release.add_argument('--homebrew', action='append', default=[])
    release.add_argument('--tool', action='append', default=[])
    release.add_argument('--ffmpeg-sdk', type=Path)
    args = parser.parse_args()
    if args.action == 'notices':
        sources = {name: getattr(args, name + '_source') for name in NOTICE_DEPENDENCIES}
        if any(path is not None for path in sources.values()):
            demand(all(path is not None for path in sources.values()), 'All five dependency sources are required')
            expected = notice_text(args.source, args.dependencies, dependency_sources=sources)
        else:
            expected = notice_text(args.source, args.dependencies)
        if args.check:
            demand(args.output.read_bytes() == expected.encode('utf-8'), 'Runtime notices differ from pinned sources')
            print('Runtime notices match pinned source texts')
        else:
            args.output.write_text(expected, encoding='utf-8', newline='\n')
            print('Wrote runtime notices:', args.output)
    else:
        stage, archive = package(args.source, args.runtime, args.output, args.manifest, args.version,
                                 args.ares, args.sameboy, args.homebrew, args.tool, args.ffmpeg_sdk)
        print('Verified release directory:', stage)
        print('Verified release archive:', archive)


if __name__ == '__main__':
    main()

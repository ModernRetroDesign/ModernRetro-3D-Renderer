#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Verify the reviewed integration inventory; this is a review gate, not a proof of emulation correctness."""
import argparse
import hashlib
import json
from pathlib import Path
import tarfile
import copy
import tempfile


def require(condition, message):
    if not condition:
        raise ValueError(message)


def text_digest(path):
    return hashlib.sha256(path.read_bytes().replace(b'\r\n', b'\n')).hexdigest()


def verify_project(root, policy):
    require(policy['format'] == 'mrr-emulator-observation-policy' and policy['version'] == 1, 'Unknown scope policy')
    seen = set()
    for item in policy['files']:
        name = item['path']
        path = (root / name).resolve()
        path.relative_to(root.resolve())
        require(name not in seen and item['classification'] == 'B', f'Unreviewed scope class: {name}')
        seen.add(name)
        require(item['reason'] and item['publicInterface'] and item['validation'], name)
        require(text_digest(path) == item['sha256Lf'], f'Integration changed without scope review: {name}')
        source = path.read_text(encoding='utf-8')
        for token in policy['prohibitedExperimentSymbols']:
            require(token not in source, f'Withdrawn emulator experiment found: {name} / {token}')
    return len(seen)


def verify_archive(archive, source, expected):
    require(hashlib.sha256(archive.read_bytes()).hexdigest() == expected, 'Pinned archive hash differs')
    checked = 0
    with tarfile.open(archive) as package:
        for entry in package:
            if not entry.isfile():
                continue
            relative = Path(*Path(entry.name).parts[1:])
            path = (source / relative).resolve()
            path.relative_to(source.resolve())
            require(path.is_file(), f'Pinned source file missing: {relative}')
            require(hashlib.sha256(path.read_bytes()).digest() == hashlib.sha256(package.extractfile(entry).read()).digest(), f'Upstream source differs: {relative}')
            checked += 1
    return checked


def verify_overlay(sdk, policy):
    root = sdk / 'include'
    actual = {p.relative_to(root).as_posix() for p in root.rglob('*') if p.is_file()}
    expected = {p['path'] for p in policy['aresOverlays']}
    require(actual == expected, f'Unreviewed/missing native overlays: {actual ^ expected}')
    for item in policy['aresOverlays']:
        require(text_digest(root / item['path']) == item['sha256Lf'], f'Native overlay differs: {item["path"]}')
    return len(actual)


def negative_checks():
    def rejects(work):
        try:
            work()
        except ValueError:
            return
        raise RuntimeError('Scope gate accepted an invalid integration')
    with tempfile.TemporaryDirectory(prefix='mrr-scope-test-') as directory:
        root = Path(directory)
        source = root / 'adapter.cpp'
        source.write_text('// read-only integration\n')
        item = {'path': 'adapter.cpp', 'classification': 'B', 'sha256Lf': text_digest(source),
                'reason': 'test', 'publicInterface': 'test', 'validation': ['test']}
        policy = {'format':'mrr-emulator-observation-policy','version':1,'files':[item],
                  'prohibitedExperimentSymbols':['mrrPs1PowerOn']}
        verify_project(root, policy)
        source.write_text('// unreviewed change\n')
        rejects(lambda: verify_project(root, policy))
        source.write_text('// read-only integration\n')
        invalid = copy.deepcopy(policy)
        invalid['files'][0]['classification'] = 'C'
        rejects(lambda: verify_project(root, invalid))
        source.write_text('void mrrPs1PowerOn();\n')
        invalid = copy.deepcopy(policy)
        invalid['files'][0]['sha256Lf'] = text_digest(source)
        rejects(lambda: verify_project(root, invalid))
        overlay = root / 'include'
        overlay.mkdir()
        (overlay / 'observed.cpp').write_text('// allowed callback\n')
        policy['aresOverlays'] = [{'path':'observed.cpp','sha256Lf':text_digest(overlay/'observed.cpp')}]
        verify_overlay(root, policy)
        (overlay / 'stale-core-patch.cpp').write_text('// unreviewed overlay\n')
        rejects(lambda: verify_overlay(root, policy))
    return 4


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--root', type=Path, default=Path(__file__).resolve().parents[1])
    parser.add_argument('--ares-sdk', type=Path)
    parser.add_argument('--ares-source', type=Path)
    parser.add_argument('--ares-archive', type=Path)
    parser.add_argument('--sameboy-source', type=Path)
    parser.add_argument('--sameboy-archive', type=Path)
    parser.add_argument('--report', type=Path)
    parser.add_argument('--self-test', action='store_true')
    options = parser.parse_args()
    root = options.root.resolve()
    policy = json.loads((root / 'compatibility/emulator-observation-policy.json').read_text())
    result = {'reviewedIntegrationFiles': verify_project(root, policy), 'reviewGateOnly': True}
    if options.self_test:
        result['rejectedNegativeCases'] = negative_checks()
    if options.ares_sdk:
        result['reviewedAresOverlays'] = verify_overlay(options.ares_sdk, policy)
        if options.ares_source and policy.get('n64MediaDerivation'):
            source=(options.ares_source/'mia/medium/nintendo-64.cpp').read_text(encoding='utf-8')
            expected=source[source.index('auto Nintendo64::ipl2checksum('):source.index('auto Nintendo64::load(')]+source[source.index('auto Nintendo64::cic_detect('):]
            generated=(options.ares_sdk/'retail-media/MrrN64Media.inc').read_text(encoding='utf-8')
            require(generated==expected,'Pinned MIA cartridge analysis was changed')
            result['unchangedN64MediaFunctions']=3
        if options.ares_source and policy.get('snesMediaDerivation'):
            source=(options.ares_source/'mia/medium/super-famicom.cpp').read_text(encoding='utf-8')
            generated=(options.ares_sdk/'retail-media/MrrSnesMedia.inc').read_text(encoding='utf-8')
            require(generated==source[source.index('auto SuperFamicom::analyze('):], 'Pinned SNES media analysis was changed')
            declarations=source[source.index('protected:')+10:source.index('\n};')]
            require((options.ares_sdk/'retail-media/MrrSnesMediaDecl.inc').read_text(encoding='utf-8')==declarations,'Pinned SNES metadata declarations were changed')
            boards=(options.ares_source/'mia/Database/Super Famicom Boards.bml').read_text(encoding='utf-8')
            expected='constexpr std::string_view mrrSnesBoards=R"MRRSNES('+boards+')MRRSNES";'
            require((options.ares_sdk/'retail-media/MrrSnesBoards.inc').read_text(encoding='utf-8')==expected,'Pinned SNES board database was changed')
            result['unchangedSnesMediaFunctions']=generated.count('auto SuperFamicom::')
            result['unchangedSnesBoardDatabase']=True
        if options.ares_source and policy.get('cartridgeMediaDerivation'):
            md=(options.ares_source/'mia/medium/mega-drive.cpp').read_text(encoding='utf-8')
            expected=md[md.index('auto MegaDrive::analyzeStorage('):md.index('auto MegaDrive::analyzePeripherals(')]
            generated=(options.ares_sdk/'retail-media/MrrMegaDriveStorage.inc').read_text(encoding='utf-8')
            require(generated==expected,'Pinned MD storage metadata was changed')
            require('analyzeCopyProtection' not in generated,'ROM patch routine was included')
            declarations=md[md.index('  string board;'):md.index('\n};')]
            require((options.ares_sdk/'retail-media/MrrMegaDriveStorageDecl.inc').read_text(encoding='utf-8')==declarations,'Pinned MD storage declarations were changed')
            gba=(options.ares_source/'mia/medium/game-boy-advance.cpp').read_text(encoding='utf-8')
            require((options.ares_sdk/'retail-media/MrrGbaMedia.inc').read_text(encoding='utf-8')==gba[gba.index('auto GameBoyAdvance::analyze('):],'Pinned GBA metadata was changed')
            result['unchangedMdStorageFunctions']=1
            result['unchangedGbaMetadataFunctions']=1
    for name in ('ares', 'sameboy'):
        archive, source = getattr(options, name + '_archive'), getattr(options, name + '_source')
        require(bool(archive) == bool(source), f'{name}: supply both archive and source')
        if archive:
            result[name + 'UnchangedUpstreamFiles'] = verify_archive(archive, source, policy['pins'][name]['archiveSha256'])
    if options.report:
        options.report.parent.mkdir(parents=True, exist_ok=True)
        options.report.write_text(json.dumps(result, indent=2))
    print(json.dumps(result))


if __name__ == '__main__':
    main()

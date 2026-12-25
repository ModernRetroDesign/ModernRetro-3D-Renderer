# SPDX-License-Identifier: MIT
"""Owned direct-opening integration; originals retained, no commercial media or states."""
import argparse
from datetime import datetime, timezone
import hashlib
import json
from pathlib import Path
import subprocess
import tempfile
import uuid

def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    for name in ('app','rom','work'):
        parser.add_argument('--'+name,type=Path,required=True)
    args=parser.parse_args()
    expected='9f0eae1d16e1ddb6f08f2c4925e7989d7a6ba7d93987bdb6e04af6b5a67d2421'
    assert args.rom.is_file() and sha(args.rom)==expected
    root=args.work.resolve()/(datetime.now(timezone.utc).strftime('%Y%m%dT%H%M%SZ-')+uuid.uuid4().hex[:8])
    root.mkdir(parents=True,exist_ok=False)
    # A genuinely unrelated local directory, not a configured library.
    media=Path(tempfile.mkdtemp(prefix='mrr-owned-direct-game-'))/'Juegos con espacios'
    media.mkdir()
    game=media/'original.nes'
    with game.open('xb') as f:f.write(args.rom.read_bytes())
    assert sha(game)==expected and game.stat().st_ino!=args.rom.stat().st_ino
    with (root/'case.private.json').open('x',encoding='utf-8') as f:json.dump({'game':str(game)},f)
    with (root/'unsupported.txt').open('x',encoding='utf-8') as f:f.write('Original owned unsupported text fixture')
    # Structural owned disc descriptor only. Missing firmware must stop preflight;
    # this fixture is never executed by a PlayStation core.
    with (root/'owned-track.bin').open('xb') as f:f.write(bytes(2352*8))
    with (root/'missing-bios.cue').open('x',encoding='ascii') as f:
        f.write('FILE "owned-track.bin" BINARY\n TRACK 01 MODE2/2352\n INDEX 01 00:00:00\n')
    result={'format':'mrr-private-startup-report','version':1,'status':'FAIL','appSha256':sha(args.app),
        'commercialMedia':False,'gameLibraryConfigured':False,'nativeOsDialogVerified':False}
    try:
        with (root/'application.log').open('x',encoding='utf-8') as log:
            child=subprocess.run([str(args.app.resolve()),'--experience-direct-opening',str(root)],stdout=log,stderr=subprocess.STDOUT,timeout=90)
        result['exitCode']=child.returncode
        assert child.returncode==0,'Owned direct opening failed; original logs retained'
        report=json.loads((root/'direct-opening.private.json').read_text())
        assert report['status']=='PASS' and report['validation'] and report['scanRequests']==0
        assert report['normalPreflightAndLoader'] and report['originalPresentationReadback']
        assert report['compatibleOwnedRemasterReadbackDistinct'] and report['invalidRemasterRejected']
        assert report['missingFirmwareRejectedBeforeNativeLoad'] and not report['ps1ExecutionExercised']
        assert sha(args.rom)==sha(game)==expected
        assert 'Vulkan validation error' not in (root/'application.log').read_text()
        result.update(status='PASS',observation=report,originalAndCopyUnchanged=True)
    finally:
        with (root/'result.private.json').open('x',encoding='utf-8') as f:json.dump(result,f,indent=2)
        print(root/'result.private.json')

if __name__=='__main__':main()

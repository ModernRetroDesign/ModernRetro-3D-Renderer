# SPDX-License-Identifier: MIT
"""Existing desktop launcher/registry/native presentation, isolated original assets."""
import argparse,json,os,shutil,subprocess,time
from pathlib import Path
p=argparse.ArgumentParser()
for key in ('application','preparer','profiles','rom','disc','n64','work','report'):p.add_argument('--'+key,required=True)
a=p.parse_args();root=Path(a.work).resolve()/('application-launch-'+str(time.time_ns()));root.mkdir(parents=True)
env=os.environ.copy();env['SDL_JOYSTICK_ALLOW_BACKGROUND_EVENTS']='1'
prepared=root/'prepared'
run=subprocess.run([str(Path(a.preparer).resolve()),str(Path(a.profiles).resolve()),str(Path(a.rom).resolve()),str(prepared)],capture_output=True,text=True,timeout=90,env=env)
(root/'preparation.log').write_text(run.stdout+run.stderr,encoding='utf-8')
if run.returncode:raise RuntimeError('Original package fixture preparation failed; private log retained')
bad=root/'corrupt-projects';shutil.copytree(prepared/'projects',bad)
blob=next(f for f in sorted((bad/'installed-remasters/blobs').iterdir()) if f.is_file() and f.stat().st_size)
data=blob.read_bytes();blob.write_bytes(bytes([data[0]^1])+data[1:]) # Only the new, owned integrity-test copy.
cases=[]
def application(name,rom,system,project,expected=None,positive=False):
    directory=root/name;directory.mkdir();report=directory/'report.private.json'
    command=[str(Path(a.application).resolve()),'--rom',str(Path(rom).resolve()),'--backend','ares','--system',system,
        '--save-root',str(directory/'saves'),'--controller-root',str(directory/'controllers'),'--project-root',str(project),
        '--launch-acceptance' if positive else '--launch-check',str(report)]
    run=subprocess.run(command,capture_output=True,text=True,timeout=180,env=env)
    (directory/'stdout.log').write_text(run.stdout,encoding='utf-8');(directory/'stderr.log').write_text(run.stderr,encoding='utf-8')
    if run.returncode:raise RuntimeError(f'{name} failed; private desktop log retained')
    if any(text in run.stdout+run.stderr for text in ('VUID-','Validation Error','Vulkan validation error')):raise RuntimeError(f'{name} Vulkan validation finding')
    result=json.loads(report.read_text());assert result['nativeStateCalls']==0
    if expected:assert result['status']==expected,(name,result['status'])
    if not positive:assert result['desktopReportRendered'] and result['nativeExecution'] is False
    cases.append(dict(name=name,report=result));return result
application('missing-media',root/'missing.nes','nes-ntsc',root/'missing-projects','MISSING_REQUIRED_MEDIA')
application('missing-firmware',a.disc,'ps1',root/'ps1-projects','MISSING_FIRMWARE')
n64=application('n64-state-gate',a.n64,'n64',root/'n64-projects','READY_WITH_RESTRICTIONS')
assert any(f['code']=='production-gate' for f in n64['findings'])
application('missing-or-modified-asset',a.rom,'nes-ntsc',bad,'INCOMPATIBLE')
configured=application('installed-exact-target',a.rom,'nes-ntsc',prepared/'projects')
assert any(f['code']=='installed-view' and not f['blocking'] for f in configured['findings'])
positive=application('original-and-remastered',a.rom,'nes-ntsc',prepared/'projects',positive=True)
assert all(positive[k] for k in ('installedPackageActivated','originalNativeGameplayAdvanced','originalAndRemasterDifferent','incompatibleTargetRejected'))
result=dict(format='mrr-m26-desktop-launch-campaign',version=1,status='IMPLEMENTED_AND_VERIFIED',cases=cases,
    limits='Existing original NES package/game, owned N64 and CUE fixtures. Missing media/firmware, native state gate, modified installed asset, exact package target/activation, incompatible target refusal and native gameplay/presentation are separate checks. No commercial-data publication or full-game certificate.')
destination=Path(a.report);destination.parent.mkdir(parents=True,exist_ok=True)
if destination.exists():destination=destination.with_name(destination.stem+'-'+str(time.time_ns())+destination.suffix)
with destination.open('x',encoding='utf-8') as f:json.dump(result,f,indent=2)
print(json.dumps(dict(status=result['status'],cases=len(cases))))

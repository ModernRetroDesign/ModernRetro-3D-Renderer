# SPDX-License-Identifier: MIT
"""Fresh production desktop processes: original-game saves, Vulkan and Game Saves UI."""
import argparse
import json
from pathlib import Path
import subprocess
import time

p=argparse.ArgumentParser()
for name in ('application','gb','ps1','work','report'):
    p.add_argument('--'+name,required=True)
a=p.parse_args()
base=Path(a.work).resolve()
base.mkdir(parents=True,exist_ok=True)
root=base/('application-progress-'+str(time.time_ns()))
root.mkdir()
results=[]
for system,backend,rom in (('gameboy','sameboy',a.gb),('gameboy-color','sameboy',a.gb),('ps1','ares',a.ps1)):
    for capture in ('on','off'):
        directory=root/(system+'-'+capture)
        directory.mkdir()
        cases=[]
        for mode in ('write','read'):
            report=directory/(mode+'.private.json')
            command=[str(Path(a.application).resolve()),'--rom',str(Path(rom).resolve()),'--backend',backend,'--system',system,
                     '--save-root',str(directory/'saves'),'--controller-root',str(directory/'controllers'),
                     '--progress-process',mode,str(report),'--progress-observation',capture]
            start=time.perf_counter()
            run=subprocess.run(command,capture_output=True,text=True,timeout=150)
            (directory/(mode+'.stdout.log')).write_text(run.stdout,encoding='utf-8')
            (directory/(mode+'.stderr.log')).write_text(run.stderr,encoding='utf-8')
            if run.returncode:
                raise RuntimeError(f'{system}/{capture}/{mode} application failed ({run.returncode}); private logs retained in {directory}')
            if 'Validation Error' in run.stdout+run.stderr or 'VUID-' in run.stdout+run.stderr:
                raise RuntimeError(f'{system}/{capture}/{mode}: Vulkan validation finding; logs retained')
            result=json.loads(report.read_text(encoding='utf-8'))
            assert result['currentProgress']==3 and result['nativeStateCalls']==0
            assert result['loadedAtBoot']==(0 if mode=='write' else 3)
            assert result['checkpointFrozenObservation'] and result['vulkanReadback'] and result['gameSavesWindowRendered']
            result['processSeconds']=time.perf_counter()-start
            cases.append(result)
        assert cases[0]['sha256']==cases[1]['sha256']
        if system!='ps1':
            assert cases[0]['nativeVideoSha256']==cases[1]['nativeVideoSha256']
        else:
            assert all(c['nativeCounterPixelsVerified'] for c in cases)
        results.append(dict(system=system,graphicsObservation=capture,distinctApplicationProcesses=True,cases=cases))
output=dict(format='mrr-m26-desktop-progress-campaign',version=1,status='IMPLEMENTED_AND_VERIFIED',
            configurations=results,processes=12,physicalDevicesVerified=False,
            scope='Owned GB battery/PS1 EXE fixtures, actual application sessions and Vulkan readback; automated queued production save command and window rendering. No retail, disc, manual widget or hidden-state equivalence claim.')
destination=Path(a.report)
destination.parent.mkdir(parents=True,exist_ok=True)
if destination.exists():
    destination=destination.with_name(destination.stem+'-'+str(time.time_ns())+destination.suffix)
with destination.open('x',encoding='utf-8') as f:
    json.dump(output,f,indent=2)
print(json.dumps(dict(status=output['status'],processes=12,configurations=len(results))))

# SPDX-License-Identifier: MIT
"""Full desktop processes, two explicit SDL virtual devices and native ports."""
import argparse,json,os,subprocess,time
from pathlib import Path
p=argparse.ArgumentParser()
for key in ('application','rom','work','report'):p.add_argument('--'+key,required=True)
a=p.parse_args();root=Path(a.work).resolve()/('application-controllers-'+str(time.time_ns()));root.mkdir(parents=True)
cases=[]
environment=os.environ.copy()
environment['SDL_JOYSTICK_ALLOW_BACKGROUND_EVENTS']='1' # Explicit virtual-device automation; production focus gates stay unchanged.
for observation in ('on','off'):
    directory=root/observation;directory.mkdir();pair=[]
    for mode in ('write','read'):
        report=directory/(mode+'.private.json')
        run=subprocess.run([str(Path(a.application).resolve()),'--rom',str(Path(a.rom).resolve()),'--backend','ares','--system','ps1',
            '--save-root',str(directory/'saves'),'--controller-root',str(directory/'controllers'),
            '--controller-process',mode,str(report),'--progress-observation',observation],capture_output=True,text=True,timeout=150,env=environment)
        (directory/(mode+'.stdout.log')).write_text(run.stdout,encoding='utf-8');(directory/(mode+'.stderr.log')).write_text(run.stderr,encoding='utf-8')
        if run.returncode:raise RuntimeError(f'{observation}/{mode} failed; private application logs retained in {directory}')
        if any(text in run.stdout+run.stderr for text in ('VUID-','Validation Error','Vulkan validation error')):raise RuntimeError('Vulkan validation finding retained in private application logs')
        result=json.loads(report.read_text());assert result['progress']==3 and result['nativeStateCalls']==0
        assert all(result[k] for k in ('nativeIndependentInputs','disconnectAffectedOnly','reconnectPreservedOtherPlayer','captureSuppressedGameplay','durableCalibration','vulkanReadback','checkpointFrozenObservation'))
        pair.append(result)
    assert pair[1]['loadedAtBoot']==3 and pair[1]['reversedArrivalOnRestart']
    cases.append(dict(observation=observation,distinctApplicationProcesses=True,cases=pair))
result=dict(format='mrr-m26-desktop-controllers',version=1,status='IMPLEMENTED_AND_VERIFIED',processes=4,configurations=cases,
    limits='Two owned SDL virtual digital pads, explicit GUID-only identity confirmation on arrival, real application routing and PS1 native port observations. No physical-device or manual widget-sequence certification.')
dest=Path(a.report);dest.parent.mkdir(parents=True,exist_ok=True)
if dest.exists():dest=dest.with_name(dest.stem+'-'+str(time.time_ns())+dest.suffix)
with dest.open('x',encoding='utf-8') as f:json.dump(result,f,indent=2)
print(json.dumps(dict(status=result['status'],processes=4)))

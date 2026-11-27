# SPDX-License-Identifier: MIT
"""Explicit private campaign for existing authorized cases; never uploads media.
Byte-file acceptance and original-game/menu acceptance are recorded separately.
"""
import argparse,hashlib,json,subprocess,time
from pathlib import Path
p=argparse.ArgumentParser()
for key in ('probe','cases','firmware','work','report'):p.add_argument('--'+key,required=True)
a=p.parse_args();probe=Path(a.probe).resolve();binary=hashlib.sha256((probe.parent/'mrr_ares_native.dll').read_bytes()).hexdigest()
cases=json.loads(Path(a.cases).read_text());firmware=json.loads(Path(a.firmware).read_text())
assert len(cases)==3 and {c['system'] for c in cases}=={'snes','n64'}
root=Path(a.work).resolve()/('retail-progress-'+str(time.time_ns()));root.mkdir(parents=True)
reports=[];failures=[]
for case in cases:
    for capture in ('1','0'):
        directory=root/(case['sha256'][:12]+'-'+capture);directory.mkdir()
        base=json.loads(Path(case['recipe']).read_text());assert base['sha256']==case['sha256']
        base['backendBinaryDigest']=binary
        # Existing exact-media input recipe is retained verbatim for the write.
        original=directory/'write-recipe.private.json';original.write_text(json.dumps(base,indent=2),encoding='utf-8')
        boot=dict(base);boot['id']=base['id']+'-fresh-boot';boot['warmup']=1800
        boot['inputs']=[dict(frames=20,input={'start':True},label='normal Start to inspect existing file menu'),dict(frames=300,input={},label='ordinary menu settling')]
        boot['checkpoints']=[1800,2120]
        boot['notes']='Private fresh boot/menu inspection; native file equality alone does not prove gameplay progress acceptance.'
        read=directory/'boot-recipe.private.json';read.write_text(json.dumps(boot,indent=2),encoding='utf-8')
        pair=[]
        try:
            for mode,recipe in [('write',original),('boot',read)]:
                prefix=directory/mode;start=time.perf_counter()
                command=[str(probe),case['rom'],firmware['snesRoot' if case['system']=='snes' else 'n64Root'],str(directory/'saves'),str(recipe),str(prefix),case['device'],mode,capture]
                run=subprocess.run(command,capture_output=True,text=True,timeout=900)
                (directory/(mode+'.log')).write_text(run.stdout+run.stderr,encoding='utf-8')
                if run.returncode:raise RuntimeError(f'native {mode} probe failed; see retained private log')
                result=json.loads(prefix.with_suffix('.private.json').read_text());result['processSeconds']=time.perf_counter()-start
                pair.append(result)
            assert pair[0]['finalSaveDigest']==pair[1]['initialSaveDigest']
            assert pair[0]['steps']>0 and pair[1]['steps']>0 and pair[1]['loadedExistingFile']
            reports.append(dict(title=case['title'],sha256=case['sha256'],capture=capture=='1',distinctProcesses=True,
                initialFileLoadedExactlyBeforeCpu=True,originalGameMenuAcceptance='UNVERIFIED_PENDING_PRIVATE_IMAGE_INSPECTION',cases=pair))
        except Exception as e:
            failures.append(dict(title=case['title'],sha256=case['sha256'],capture=capture=='1',error=str(e),completedPhases=len(pair)))
report=dict(format='mrr-m26-retail-progress',version=1,status='PARTIAL',configurations=reports,failures=failures,
    limits='Only the existing Super Metroid, Mario 64 and Ocarina revisions; exact prior firmware and normal native inputs. Fresh process executes the original game after file import. Native game-generated writes/file integrity and visual menu acceptance are separate. No save-state, ROM patch, host memory write, hardware workaround or full-game certification.')
dest=Path(a.report);dest.parent.mkdir(parents=True,exist_ok=True)
if dest.exists():dest=dest.with_name(dest.stem+'-'+str(time.time_ns())+dest.suffix)
with dest.open('x',encoding='utf-8') as f:json.dump(report,f,indent=2)
print(json.dumps(dict(configurations=len(reports),failures=len(failures),status=report['status'])))
raise SystemExit(1 if failures else 0)

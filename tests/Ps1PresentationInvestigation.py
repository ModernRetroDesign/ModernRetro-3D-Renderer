# SPDX-License-Identifier: MIT
"""Retained owned-disc runs and exact-input independent-frontend comparison.

All native pixel verdicts remain visible. No state API, media mutation, seed,
timing workaround, sleep or wait-for-a-desired-picture is used.
"""
import argparse,ctypes as C,hashlib,json,os,subprocess,time
from pathlib import Path
p=argparse.ArgumentParser()
for key in ('child','discs','firmware-config','work','report'):p.add_argument('--'+key,required=True)
p.add_argument('--standalone');p.add_argument('--repeats',type=int,default=1)
a=p.parse_args();assert 1<=a.repeats<=20
work=Path(a.work).resolve()/('publication-'+str(time.time_ns()));work.mkdir(parents=True,exist_ok=False)
firmware=Path(json.loads(Path(a.firmware_config).read_text())['firmwareRoot'])/'PSX_3.0(A).bin'
def sha(b):return hashlib.sha256(b).hexdigest()
def image(path,w,h,rgba):
    with path.open('xb') as f:f.write(f'P6\n{w} {h}\n255\n'.encode()+b''.join(rgba[i:i+3] for i in range(0,len(rgba),4)))
def replay(config,frames,directory):
    # Each invocation is a new child process, so singleton globals and cards
    # have the same ordinary cold-initialization boundary as the integration.
    worker=Path(__file__).resolve().parents[1]/'tools/ps1_presentation_probe/Replay.py'
    command=[os.sys.executable,str(worker),a.standalone,str(config),str(frames),str(directory)]
    start=time.perf_counter();r=subprocess.run(command,capture_output=True,text=True,timeout=240)
    (directory/'process.log').write_text(r.stdout+'\nSTDERR\n'+r.stderr,encoding='utf-8')
    return dict(returnCode=r.returncode,seconds=time.perf_counter()-start)
cases=[]
for repeat in range(a.repeats):
  for capture in ('on','off'):
    case=work/(str(repeat)+'-'+capture);case.mkdir();phases=[]
    for mode in ('write','read','continue'):
        trace=case/(mode+'-trace');initial=case/(mode+'-initial');initial.mkdir()
        cards=[]
        for port in (1,2):
            found=list((case/'progress/ares/ps1').glob('*/card-'+str(port)+'.mcd'))
            if found:
                assert len(found)==1;target=initial/('card-'+str(port)+'.mcd');target.write_bytes(found[0].read_bytes());cards.append(str(target))
            else:cards.append('')
        env=os.environ.copy();env['MRR_PS1_PRESENTATION_TRACE']=str(trace)
        command=[a.child,mode,str(case),a.discs,a.firmware_config,capture,'--observe-continuation']
        start=time.perf_counter();r=subprocess.run(command,capture_output=True,text=True,timeout=240,env=env)
        (case/(mode+'.process.log')).write_text(r.stdout+'\nSTDERR\n'+r.stderr,encoding='utf-8')
        outcome=dict(mode=mode,returnCode=r.returncode,seconds=time.perf_counter()-start,capture=capture)
        with (case/(mode+'.exit.private.json')).open('x',encoding='utf-8') as f:json.dump(outcome,f)
        rows=[json.loads(line) for line in (trace/'frames.private.jsonl').read_text().splitlines()] if (trace/'frames.private.jsonl').is_file() else []
        regular=[x for x in rows if not x['stage']]
        outcome.update(traceRows=len(rows),nativeAdapterPixelDifferences=sum(x.get('nativeEqualsAdapter') is False for x in rows),
            noNativePublicationButRendered=[x['run'] for x in regular if not(x['boundaryFlags']&2) and x.get('adapter',{}).get('boundary')==1])
        reports=[json.loads(s) for s in r.stdout.splitlines() if s.startswith('{')]
        if reports:outcome['nativeResult']=reports[-1]
        if a.standalone and rows:
            independent=case/(mode+'-standalone');independent.mkdir()
            cfg=dict(media=str(case/'original-media'/('original-disc-2.cue' if mode=='read' else 'original-disc-1.cue')),
                     firmware=str(firmware),owned=False,controllerMask=1,cardMask=3,cards=cards,
                     discs=[str(case/'original-media'/('original-disc-'+str(i)+'.cue')) for i in (1,2)])
            config=independent/'config.private.json';config.write_text(json.dumps(cfg),encoding='utf-8')
            outcome['standalone']=replay(config,trace/'frames.private.jsonl',independent)
        phases.append(outcome)
        if r.returncode:break
    cases.append(dict(repeat=repeat,capture=capture,phases=phases))
result=dict(format='mrr-ps1-presentation-investigation',version=1,work=str(work),cases=cases,
    fixtureOrGameBytesChanged=False,nativeStateCalls=0,
    limits='Owned two-disc CUE, normal local BIOS, one digital pad/two raw cards; explicit observation. Independent frontend omits adapter validation-only work between tray calls, but replays the recorded ordinary native inputs and run boundaries. No whole-game or retail qualification.')
dest=Path(a.report);dest.parent.mkdir(parents=True,exist_ok=True)
with dest.open('x',encoding='utf-8') as f:json.dump(result,f,indent=2)
print(json.dumps(dict(cases=len(cases),phases=sum(len(x['phases']) for x in cases),failures=sum(x['returnCode']!=0 for c in cases for x in c['phases']))))
raise SystemExit(1 if any(x['returnCode']!=0 or x.get('standalone',{}).get('returnCode',0)!=0 for c in cases for x in c['phases']) else 0)

# SPDX-License-Identifier: MIT
"""Strict public observation comparison of preserved/new integration binaries.
No state, debugger-write, synchronization or forced initialization interface.
"""
import argparse,ctypes as c,hashlib,json,subprocess,sys,time
from pathlib import Path

def digest(data):return hashlib.sha256(data).hexdigest()
p=argparse.ArgumentParser()
for key in ('before','after','directory','work','report','dll','rom','system','capture','output'):
    p.add_argument('--'+key)
p.add_argument('--presentation-observation',action='store_true')
p.add_argument('--observe-after',action='store_true')
p.add_argument('--dump-main',action='store_true',help='Keep private whole published RAM at calls 1 and 80')
a=p.parse_args()
if a.dll:
    class Region(c.Structure):
        _fields_=[('id',c.c_char_p),('base',c.c_uint),('size',c.c_uint),('bankSize',c.c_uint),('addressSpace',c.c_uint)]
    dll=c.CDLL(str(Path(a.dll).resolve()))
    def bind(name,result,*args):
        f=getattr(dll,name);f.restype=result;f.argtypes=list(args);return f
    open_core=bind('mrrAresOpen',c.c_void_p,c.c_uint,c.POINTER(c.c_uint8),c.c_size_t)
    close=bind('mrrAresClose',None,c.c_void_p)
    step=bind('mrrAresStep',c.c_int,c.c_void_p,c.c_uint)
    capture=bind('mrrAresCapture',None,c.c_void_p,c.c_int)
    video=bind('mrrAresVideo',c.c_void_p,c.c_void_p,c.POINTER(c.c_uint),c.POINTER(c.c_uint))
    audio=bind('mrrAresAudio',c.c_void_p,c.c_void_p,c.POINTER(c.c_uint))
    regions=bind('mrrAresRegionCount',c.c_uint,c.c_void_p)
    region=bind('mrrAresRegion',c.c_int,c.c_void_p,c.c_uint,c.POINTER(Region))
    memory=bind('mrrAresMemory',c.c_void_p,c.c_void_p,c.c_uint)
    boundary=bind('mrrAresBoundaryFlags',c.c_uint,c.c_void_p)
    data=Path(a.rom).read_bytes();image=(c.c_uint8*len(data)).from_buffer_copy(data)
    core=open_core(int(a.system),image,len(data));assert core,'normal native open failed'
    frames=[]
    try:
        capture(core,a.capture=='on')
        if a.presentation_observation:
            observe=bind('mrrAresObservePresentation',c.c_int,c.c_void_p,c.c_int)
            assert observe(core,1),'optional host publication observation unavailable'
        for frame in range(80):
            buttons=1 if frame<16 else 16 if 20<=frame<32 else 2 if 42<=frame<56 else 0
            result=step(core,buttons)
            w=c.c_uint();h=c.c_uint();pointer=video(core,c.byref(w),c.byref(h))
            assert w.value*h.value<=2048*1024
            rgba=digest(c.string_at(pointer,w.value*h.value*4)) if pointer else None
            count=c.c_uint();pointer=audio(core,c.byref(count));assert count.value<=262144
            pcm=digest(c.string_at(pointer,count.value*4)) if pointer else None
            main=None;main_bytes=0
            for i in range(regions(core)):
                r=Region();assert region(core,i,c.byref(r))
                if r.id in (b'cpu-ram',b'rdram'):
                    pointer=memory(core,i);assert r.size<=8*1024*1024
                    content=c.string_at(pointer,r.size) if pointer else None
                    main=digest(content) if content is not None else None;main_bytes=r.size
                    if a.dump_main and content is not None and frame in (0,79):
                        with Path(a.output+f'.call-{frame+1}.ram').open('xb') as artifact:artifact.write(content)
                    break
            frames.append(dict(call=frame+1,inputMask=buttons,result=result,boundary=boundary(core),width=w.value,height=h.value,
                               mainRamBytes=main_bytes,mainRamSha256=main,rgbaSha256=rgba,pcmSamples=count.value,pcmSha256=pcm))
    finally:close(core)
    report=dict(coreBinarySha256=digest(Path(a.dll).read_bytes()),mediaSha256=digest(data),system=int(a.system),capture=a.capture,presentationObserver=a.presentation_observation,
                normalDefaultOneController=True,persistentImports=False,nativeStateCalls=0,frames=frames)
    Path(a.output).write_text(json.dumps(report,indent=2),encoding='utf-8')
    sys.exit(0)

for key in ('before','after','directory','work','report'):assert getattr(a,key)
root=Path(a.work).resolve()/('integration-comparison-'+str(time.time_ns()));root.mkdir(parents=True)
results=[]
for system,name in [(0,'signalyard.nes'),(3,'relay.sms'),(5,'relay.md'),(7,'relay.sfc'),(9,'relay.gba'),(10,'n64/ModernRetro3dRendererN64Demo.z64'),(11,'ps1/ModernRetro3dRendererPS1Demo.exe')]:
    for observation in ('on','off'):
        pair=[]
        for label,dll in [('before',a.before),('after',a.after)]:
            output=root/f'{system}-{observation}-{label}.private.json'
            command=[sys.executable,__file__,'--dll',str(Path(dll).resolve()),'--system',str(system),
                '--rom',str(Path(a.directory).resolve()/name),'--capture',observation,'--output',str(output)]
            if label=='after' and a.observe_after:command.append('--presentation-observation')
            run=subprocess.run(command,capture_output=True,text=True,timeout=150)
            (root/f'{system}-{observation}-{label}.log').write_text(run.stdout+run.stderr,encoding='utf-8')
            if run.returncode:raise RuntimeError(f'comparison child {system}/{observation}/{label} failed; private evidence retained')
            pair.append(json.loads(output.read_text(encoding='utf-8')))
        assert pair[0]['mediaSha256']==pair[1]['mediaSha256']
        differences=[]
        for old,new in zip(pair[0]['frames'],pair[1]['frames']):
            changed=[key for key in old if old[key]!=new[key]]
            if changed:differences.append(dict(call=old['call'],categories=changed))
        results.append(dict(system=system,mediaSha256=pair[0]['mediaSha256'],observation=observation,identical=not differences,
            firstDifference=differences[0] if differences else None,differingCalls=len(differences),calls=80,inputs=pair[0]['frames'] and 'right 1-16; A 21-32; left 43-56; neutral otherwise (public button masks)',
            beforeBinarySha256=pair[0]['coreBinarySha256'],afterBinarySha256=pair[1]['coreBinarySha256']))
all_equal=all(r['identical'] for r in results)
report=dict(format='mrr-m26-integration-observations',version=1,status='IMPLEMENTED_AND_VERIFIED' if all_equal else 'PARTIAL',configurations=results,processes=28,afterPresentationObserver=a.observe_after,
    scope='80 normal step calls from cold default one-controller/cardless owned-fixture boot per binary/configuration; exact published main RAM (cpu-ram/RDRAM only), native RGBA dimensions/bytes, PCM count/bytes and publication boundary. No save/load or GPU synchronization. Excludes hidden state, other memory/device resources, retail content and full-game equivalence. A difference alone proves no gameplay or upstream defect.')
dest=Path(a.report);dest.parent.mkdir(parents=True,exist_ok=True)
if dest.exists():dest=dest.with_name(dest.stem+'-'+str(time.time_ns())+dest.suffix)
with dest.open('x',encoding='utf-8') as f:json.dump(report,f,indent=2)
print(json.dumps(dict(status=report['status'],configurations=len(results),identical=sum(r['identical'] for r in results))))
sys.exit(0 if all_equal else 1)

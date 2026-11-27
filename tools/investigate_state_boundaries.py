# SPDX-License-Identifier: MIT
"""Private controlled state probe; official sources stay unchanged, no retail publication.

The command-driven frontend is not the official desktop binary. Configuration,
run-call boundaries and native states can be controlled; video thread models and
frontend save/load bookkeeping must be reported rather than assumed identical.
"""
from __future__ import annotations
import argparse
import ctypes as C
import hashlib
import json
from pathlib import Path
import time
import zlib
import struct
from investigate_save_states import Native, prefix, continuation, private_root, media_identity, file_sha, png

sha=lambda b:hashlib.sha256(b).hexdigest()

class Probe:
    def __init__(self, dll, case, integrated=False, capture=False, gpu=True):
        self.system=10 if case['system']=='n64' else 11
        self.integrated=integrated;self.case=case;self.dll=Path(dll).resolve()
        self.native=Native(self.dll.parent,case,gpu,capture) if integrated else None
        self.lib=self.native.lib if integrated else C.CDLL(str(self.dll))
        def api(name,args,res):
            f=getattr(self.lib,name);f.argtypes=args;f.restype=res;return f
        self.obs=api('probeObserve',[C.c_void_p,C.c_uint],C.c_char_p)
        self.ram=api('probeRam',[C.c_uint,C.POINTER(C.c_size_t)],C.c_void_p)
        self.load_api=None
        self.last_publications=0
        if integrated:self.core=self.native.core
        else:
            self.open_api=api('probeOpen',[C.c_uint,C.c_char_p,C.c_char_p,C.c_int,C.c_int],C.c_void_p)
            self.step_api=api('probeStep',[C.c_uint,C.c_int,C.c_int],C.c_int)
            self.save_api=api('probeSave',[C.POINTER(C.c_size_t)],C.c_void_p)
            self.load_api=api('probeLoad',[C.c_void_p,C.c_size_t,C.c_int],C.c_int)
            self.close_api=api('probeClose',[],None)
            firmware='' if case.get('owned') else str(Path(case['firmware'])/('pif.ntsc.rom' if self.system==10 else 'PSX_3.0(A).bin'))
            self.core=self.open_api(self.system,Path(case['rom']).resolve().as_posix().encode(),firmware.encode(),case.get('owned',False),gpu)
            if not self.core:
                error=api('probeLastError',[],C.c_char_p)().decode()
                raise RuntimeError('Unmodified diagnostic frontend load rejected: '+error)
    def tick(self,c):
        return self.native.tick(c) if self.integrated else self.step_api(*c)
    def observe(self, detailed=True):
        # Ordinary reads only. No serialize, scheduler/GPU wait, MMIO or refresh call.
        size=C.c_size_t();p=self.ram(self.system,C.byref(size));ram=C.string_at(p,size.value)
        row=json.loads(self.obs(self.core,self.system)) if detailed else {}
        if 'videoPublications' in row.get('output',{}):
            published=row['output']['videoPublications']
            row['output']['newVideoPublicationsSinceObservation']=published-self.last_publications
            self.last_publications=published
        row['ramSha256']=sha(ram)
        if self.case.get('owned') and len(ram)>=0x1400:
            words=struct.unpack(('>' if self.system==10 else '<')+'256I',ram[0x1000:0x1400])
            if words[0]==(0x4d525239 if self.system==10 else 0x3153524d) and words[1]==1 and words[2] and words[2]==words[10]:
                row['ownedTelemetry']={'frame':words[2],'collectibles':words[3],'grounded':words[7],'action':words[15],
                    'playerPositionFixed':list(struct.unpack(('>' if self.system==10 else '<')+'3i',ram[0x1000+113*4:0x1000+116*4])),
                    'health':words[117],'cameraAndClipWords':list(words[16:25]),'committedBlockSha256':sha(ram[0x1000:0x1400])}
        if self.integrated:
            native,cached,pixels=self.native.observe(force=True)
            row['snapshotRamSha256']=native['ramSha'];row['boundarySnapshotMatchesLiveRam']=cached==ram
            row['availabilityFlags']=native['flags']
        return row,ram
    def save(self):
        if self.integrated:return self.native.save()[1]
        size=C.c_size_t();p=self.save_api(C.byref(size));return C.string_at(p,size.value)
    def load(self,b,undo=False):
        return self.native.load(b) if self.integrated else self.load_api(C.create_string_buffer(b),len(b),undo)
    def finish(self):
        if self.integrated:self.native.finish()
        else:self.close_api()
    def image(self,path):
        f=self.lib.probePixels;f.argtypes=[C.c_void_p,C.POINTER(C.c_size_t),C.POINTER(C.c_uint),C.POINTER(C.c_uint)];f.restype=C.c_void_p
        size=C.c_size_t();w=C.c_uint();h=C.c_uint();p=f(self.core,C.byref(size),C.byref(w),C.byref(h))
        if p and w.value and h.value and size.value==w.value*h.value*4:png(path,w.value,h.value,C.string_at(p,size.value))

def different_fields(a,b,path=''):
    if isinstance(a,dict) and isinstance(b,dict):
        return [n for k in sorted(a.keys()|b.keys()) for n in different_fields(a.get(k),b.get(k),path+'.'+k if path else k)]
    return [] if a==b else [path]

def category(row):
    return {k:v for k,v in row.items() if k not in ('output','trace','ownedTelemetry','ramSha256','snapshotRamSha256','availabilityFlags','boundarySnapshotMatchesLiveRam')}

def run(args):
    start=time.monotonic();case=json.loads(args.case.read_text(encoding='utf-8'));assert media_identity(Path(case['rom']))==case['sha256']
    work=private_root(args.work);work.mkdir(exist_ok=True)
    probe=Probe(args.dll,case,args.integrated,args.capture,args.gpu)
    report=dict(title=case['title'],system=case['system'],mediaSha256=case['sha256'],binarySha256=file_sha(args.dll),
        frontend='integration-diagnostic' if args.integrated else 'unmodified-core-command-frontend',
        prefixInput='preserved recipe' if 'recipe' in case else 'existing controlled prefix',
        offset=args.offset,runCallsEach=args.frames,cycles=[],observerDetailed=not args.observe_off,
        capture=args.capture,gpu=args.gpu,desktopUndo=args.desktop_undo,productionEnabled=False,
        cpuScope='GPR/PC/HI/LO/pipeline and exposed clocks only; not all hidden CPU state',
        privateWork=str(work),nativePayloadPublished=False)
    try:
        for controls in prefix(case):probe.tick(controls)
        for _ in range(args.offset):probe.tick((0,0,0))
        if args.trace:
            assert not args.integrated and case['system']=='ps1'
            probe.lib.probeTrace.argtypes=[C.c_int];probe.lib.probeTrace(1)
        before,unused=probe.observe(not args.observe_off)
        source=None
        if args.source_report:
            source=json.loads(args.source_report.read_text())
            assert source['mediaSha256']==case['sha256'] and source['runCallsEach']==args.frames and source['offset']==args.offset
            source_work=Path(source['privateWork']);state=(source_work/'native-state.bin').read_bytes()
            assert sha(state)==source['payloadSha256']
            assert probe.load(state,args.desktop_undo)==1
        else:state=probe.save()
        assert 533<=len(state)<128*1024*1024
        (work/'native-state.bin').write_bytes(state)
        saved,saved_ram=probe.observe(not args.observe_off)
        if source:
            report['sourcePayloadSameBytes']=True
            report['sourceReferenceIsUninterrupted']=True
            report['freshProcessRelativeToSource']=True
            report['firstMeasuredCycleUsesInitialSharedLoad']=True
            report['sourceSavedRamEqual']=saved_ram==zlib.decompress((source_work/'saved.ram.zlib').read_bytes())
            report['sourceSavedDifferentFields']=different_fields(category(source['saved']),category(saved))
        (work/'saved.ram.zlib').write_bytes(zlib.compress(saved_ram))
        report.update(payloadBytes=len(state),payloadSha256=sha(state),beforeSave=before,saved=saved,
                      saveChangedObservedFields=different_fields(category(before),category(saved)))
        if args.capture_image:probe.image(work/'saved.private.png')
        inputs=[(0,0,0) if args.neutral else continuation(f) for f in range(args.frames)]
        reference=[]
        if source:
            reference=json.loads((source_work/'reference.json').read_text())
            for f in range(args.frames):(work/f'reference-{f}.ram.zlib').write_bytes((source_work/f'reference-{f}.ram.zlib').read_bytes())
        else:
            for f,c in enumerate(inputs):
                probe.tick(c);row,ram=probe.observe(not args.observe_off);reference.append(row)
                (work/f'reference-{f}.ram.zlib').write_bytes(zlib.compress(ram))
        (work/'reference.json').write_text(json.dumps(reference))
        for cycle in range(args.cycles):
            if not(source and cycle==0):assert probe.load(state,args.desktop_undo)==1
            initial,ram=probe.observe(not args.observe_off)
            data=dict(cycle=cycle,immediateRamEqual=ram==saved_ram,
                immediateDifferentFields=different_fields(category(saved),category(initial)),
                earliestByCategory={},counts={},ramDifferences=[],steps=[])
            for f,c in enumerate(inputs):
                probe.tick(c);row,ram=probe.observe(not args.observe_off);ref=reference[f]
                (work/f'cycle-{cycle}-step-{f}.ram.zlib').write_bytes(zlib.compress(ram))
                fields=different_fields(category(ref),category(row))
                groups={p.split('.')[0] for p in fields}
                if row.get('ownedTelemetry') and ref.get('ownedTelemetry') and row['ownedTelemetry']!=ref['ownedTelemetry']:groups.add('ownedTelemetry')
                if row.get('trace') and ref.get('trace') and row['trace']!=ref['trace']:groups.add('instructionTrace')
                if row['ramSha256']!=ref['ramSha256']:
                    groups.add('ram');before=zlib.decompress((work/f'reference-{f}.ram.zlib').read_bytes())
                    diffs=[i for i,(a,b) in enumerate(zip(before,ram)) if a!=b]
                    if len(data['ramDifferences'])<6:data['ramDifferences'].append(dict(step=f,count=len(diffs),firstByte=diffs[0],lastByte=diffs[-1]))
                for k in ('videoSha256','videoWidth','videoHeight','audioSha256','audioSamples'):
                    if row.get('output',{}).get(k)!=ref.get('output',{}).get(k):groups.add(k)
                for k in groups:
                    data['counts'][k]=data['counts'].get(k,0)+1
                    data['earliestByCategory'].setdefault(k,f)
                data['steps'].append(dict(step=f,differentFields=fields,actual=row))
            report['cycles'].append(data)
            if args.capture_image and cycle==0:probe.image(work/'resumed.private.png')
        report['referenceBoundaryMismatches']=sum(r.get('boundarySnapshotMatchesLiveRam') is False for r in reference)
        report['diagnosticScriptSha256']=file_sha(Path(__file__))
        report['seconds']=time.monotonic()-start
        return report
    finally:probe.finish()

if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    for k in ('dll','case','work','report'):p.add_argument('--'+k,type=Path,required=True)
    p.add_argument('--integrated',action='store_true');p.add_argument('--capture',action='store_true')
    p.add_argument('--gpu',action=argparse.BooleanOptionalAction,default=True)
    p.add_argument('--neutral',action='store_true');p.add_argument('--observe-off',action='store_true')
    p.add_argument('--desktop-undo',action='store_true');p.add_argument('--offset',type=int,default=0)
    p.add_argument('--source-report',type=Path)
    p.add_argument('--trace',action='store_true')
    p.add_argument('--capture-image',action='store_true')
    p.add_argument('--frames',type=int,default=30);p.add_argument('--cycles',type=int,default=3)
    a=p.parse_args();assert 1<=a.frames<=300 and 1<=a.cycles<=3 and 0<=a.offset<=600
    r=run(a);a.report.parent.mkdir(parents=True,exist_ok=True);a.report.write_text(json.dumps(r,indent=2)+'\n')
    print(json.dumps({k:r[k] for k in ('title','frontend','offset','runCallsEach','referenceBoundaryMismatches','seconds')}))
    print(json.dumps([{k:v for k,v in c.items() if k!='steps'} for c in r['cycles']]))

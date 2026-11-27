# SPDX-License-Identifier: MIT
"""Private same-pin native state investigation; never modifies emulator/content bytes.

Uses the existing C bridge and public upstream serialization. Reports phase outcomes
separately from cause: this is not a standalone-desktop or upstream-defect proof.
Opaque states/reference memory stay in a dedicated directory outside source checkouts.
"""
from __future__ import annotations
import argparse
import ctypes as C
import hashlib
import json
import os
from pathlib import Path
import re
import struct
import tempfile
import time
import zlib

REVISION='0aafd85789215e84e1e43415c07d4c88461b7899'
OWNED_N64='88e9918ce849728b877b6a509b8ef60f23346d69a14304d15e42868a00e188d2'
BUTTONS=dict(right=1,left=2,up=4,down=8,primary=16,jumpPressed=16,secondary=32,select=64,start=128,tertiary=256,faceX=512,faceY=1024,shoulderL=2048,shoulderR=4096,triggerZ=8192,cameraUp=16384,cameraDown=32768,cameraLeft=65536,cameraRight=131072,triggerL2=262144,triggerR2=524288)

def sha(data):return hashlib.sha256(data).hexdigest()
def file_sha(path):
    h=hashlib.sha256()
    with Path(path).open('rb') as f:
        for block in iter(lambda:f.read(1024*1024),b''):h.update(block)
    return h.hexdigest()
def media_identity(path):
    if path.suffix.lower()!='.cue':return file_sha(path)
    rows=[file_sha(path)];seen=set()
    for line in path.read_text().splitlines():
        match=re.match(r'^\s*FILE\s+"([^"]+)"\s+BINARY\s*$',line,re.I)
        if not match:continue
        member=(path.parent/match[1]).resolve();assert member.is_relative_to(path.parent.resolve()) and member.is_file()
        if member in seen:continue
        seen.add(member);rows.append({'bytes':member.stat().st_size,'sha256':file_sha(member)})
    assert seen
    return sha(json.dumps(rows,separators=(',',':'),sort_keys=True).encode())
def private_root(path):
    path=Path(path).resolve()
    for parent in [path,*path.parents]:
        if (parent/'.git').exists() or ((parent/'AGENTS.md').exists() and (parent/'CMakeLists.txt').exists()):raise ValueError('Native state work directory must be outside source checkouts')
        if parent.exists() and parent.is_symlink():raise ValueError('Linked private state path rejected')
    path.mkdir(parents=True,exist_ok=True);return path

def controls(value):
    mask=0
    for name,bit in BUTTONS.items():
        if value.get(name,False):mask|=bit
    axis=lambda v:max(-32767,min(32767,int(float(v)*32767)))
    return mask,axis(value.get('analogX',0)),-axis(value.get('analogY',0))

def prefix(case):
    if 'recipe' in case:
        recipe=json.loads(Path(case['recipe']).read_text());yield from ((0,0,0) for _ in range(recipe.get('warmup',0)))
        for item in recipe['inputs']:yield from (controls(item['input']) for _ in range(item['frames']))
    elif case.get('owned',False):
        for f in range(case.get('frames',30)):yield (1,22936,0) if f>=18 else (0,0,0)
    else:
        for f in range(1,case.get('frames',1800)+1):yield (128 if f in [240,720] else 16 if f in [480,960] else 0,0,0)

def continuation(frame):return ((1 if frame%120<80 else 0)|(16 if frame%120==10 else 0),16383 if frame%120<80 else 0,0)

class Region(C.Structure):_fields_=[('id',C.c_char_p),('base',C.c_uint),('size',C.c_uint),('bank',C.c_uint),('space',C.c_uint)]
class Native:
    def __init__(self,sdk,case,gpu,capture):
        self.dll=Path(sdk).resolve()/'mrr_ares_native.dll';self.lib=C.CDLL(str(self.dll));P=C.c_void_p;U=C.c_uint;B=C.c_char_p;Z=C.c_size_t
        def api(name,args,result):
            f=getattr(self.lib,name);f.argtypes=args;f.restype=result;return f
        self.close=api('mrrAresClose',[P],None);self.step=api('mrrAresStep',[P,U],C.c_int);self.analog=api('mrrAresAnalog',[P,C.c_int,C.c_int],None);self.flags=api('mrrAresBoundaryFlags',[P],U)
        self.region=api('mrrAresRegion',[P,U,C.POINTER(Region)],C.c_int);self.regions=api('mrrAresRegionCount',[P],U);self.memory=api('mrrAresMemory',[P,U],P);self.video=api('mrrAresVideo',[P,C.POINTER(U),C.POINTER(U)],P);self.audio=api('mrrAresAudio',[P,C.POINTER(U)],P)
        self.save_api=api('mrrAresSaveState',[P,C.POINTER(P),C.POINTER(Z)],C.c_int);self.load_api=api('mrrAresLoadState',[P,P,Z],C.c_int);self.marker=api('mrrAresStateCompatibility',[P],B)
        opener=api('mrrAresOpenPersistentOptions',[U,B,Z,B,Z,B,P,U,C.c_int],P);failure=api('mrrAresLastLoadFailure',[],B)
        rom=Path(case['rom']);data=rom.read_bytes();system=case['system'];owned=case.get('owned',False);firmware=b'';self.firmware_sha=None
        if system=='ps1' and rom.suffix.lower()=='.cue':firmware=(Path(case['firmware'])/'PSX_3.0(A).bin').read_bytes()
        elif system=='n64' and not owned:firmware=(Path(case['firmware'])/case.get('pif','pif.ntsc.rom')).read_bytes()
        if firmware:self.firmware_sha=sha(firmware)
        self.core=opener(10 if system=='n64' else 11,data,len(data),firmware or None,len(firmware),rom.resolve().as_posix().encode('utf-8') if rom.suffix.lower()=='.cue' else None,None,0,1 if gpu else 0)
        if not self.core:raise RuntimeError(failure().decode())
        api('mrrAresCapture',[P,C.c_int],None)(self.core,int(capture));self.main=None
        for i in range(self.regions(self.core)):
            info=Region();assert self.region(self.core,i,C.byref(info))
            if info.id.decode()==('rdram' if system=='n64' else 'cpu-ram'):self.main=(i,info.size)
        assert self.main and self.main[1]<=8*1024*1024;self.call_count=0;self.owned=owned and system=='n64' and case['sha256']==OWNED_N64;self.system=system
    def tick(self,control):
        buttons,x,y=control;self.analog(self.core,x,y);result=self.step(self.core,buttons);self.call_count+=1;return result
    def observe(self,result=None,force=False):
        flags=self.flags(self.core);fresh=bool(flags&1) or force;ram=C.string_at(self.memory(self.core,self.main[0]),self.main[1]) if fresh else None
        w=C.c_uint();h=C.c_uint();p=self.video(self.core,C.byref(w),C.byref(h));pixels=C.string_at(p,w.value*h.value*4) if p and w.value and h.value else b''
        count=C.c_uint();pcm=self.audio(self.core,C.byref(count));audio=C.string_at(pcm,count.value*4) if pcm and count.value else b''
        semantic=None
        if ram and self.owned and self.system=='n64':
            words=struct.unpack('>256I',ram[0x1000:0x1400])
            if words[0]==0x4d525239 and words[1]==1 and words[2] and words[2]==words[10]:semantic={'gameFrame':words[2],'playerPositionFixed':list(struct.unpack('>3i',ram[0x1000+113*4:0x1000+116*4])),'action':words[15],'collectibles':words[3]}
        return dict(runResult=result,flags=flags,freshSnapshot=fresh,ramSha=sha(ram) if ram is not None else None,videoSha=sha(pixels),videoSize=[w.value,h.value],audioSha=sha(audio),audioSamples=count.value,semantic=semantic),ram,pixels
    def save(self):
        ptr=C.c_void_p();size=C.c_size_t();result=self.save_api(self.core,C.byref(ptr),C.byref(size));return result,C.string_at(ptr,size.value) if result else b''
    def load(self,state):
        image=C.create_string_buffer(state);return self.load_api(self.core,image,len(state))
    def finish(self):
        if self.core:self.close(self.core);self.core=None

def png(path,width,height,rgba):
    if not rgba:return
    def chunk(name,data):return struct.pack('>I',len(data))+name+data+struct.pack('>I',zlib.crc32(name+data)&0xffffffff)
    raw=b''.join(b'\0'+rgba[y*width*4:(y+1)*width*4] for y in range(height));Path(path).write_bytes(b'\x89PNG\r\n\x1a\n'+chunk(b'IHDR',struct.pack('>2I5B',width,height,8,6,0,0,0))+chunk(b'IDAT',zlib.compress(raw))+chunk(b'IEND',b''))

def main(args):
    case=json.loads(args.case.read_text());identity=media_identity(Path(case['rom']));assert identity==case['sha256'],'Private case media hash differs'
    root=private_root(args.work_root or tempfile.mkdtemp(prefix='mrr-state-investigation-'));n=Native(args.sdk,case,args.renderer=='gpu',not args.capture_off);started=time.monotonic()
    report=dict(format='mrr-private-state-investigation',version=1,revision=REVISION,title=case.get('title','Owned fixture'),system=case['system'],sha256=identity,serializer=n.marker(n.core).decode(),renderer=args.renderer if case['system']=='n64' else 'pinned PS1 software GPU',capture=not args.capture_off,coreBinarySha256=file_sha(n.dll),firmwareSha256=n.firmware_sha,memoryBytes=n.main[1],memoryCards='none (existing adapter configuration)',statePayloadPublished=False,workRootOutsideSource=True,privateWorkRoot=str(root),standaloneVerified=False,cause='UNCONFIRMED',mode=args.mode,cycles=[])
    state_file=root/'state.native';ref_file=root/'reference.private.json';saved_file=root/'saved.private.json';binding={k:report[k] for k in ['revision','system','sha256','serializer','renderer','capture','coreBinarySha256','firmwareSha256']}
    def run_prefix():
        for control in prefix(case):n.tick(control)
    try:
        if args.mode!='load':
            run_prefix();report['prefixCalls']=n.call_count
            result,state=n.save();report['saveApiResult']=result;report['payloadBytes']=len(state)
            if not result:report['status']='SAVE_FAILED';return report
            saved,ram,pixels=n.observe(force=True);assert ram is not None
            report['savedObservation']=saved
            # An immediate genuine load is measured separately. Keep the reference
            # uninterrupted from the save; reloading here would hide a bad first load.
            if args.immediate:
                loaded=n.load(state);immediate,after,_=n.observe(force=True)
                report['immediateLoad']={'loadApiResult':loaded,'ramEqual':ram==after}
                report['status']='LOAD_FAILED' if not loaded else 'CONTINUATION_FAILED' if ram!=after else 'IMMEDIATE_MEMORY_RESTORED'
                return report
            if args.capture_image:png(args.report.with_suffix('.private.png'),*saved['videoSize'],pixels)
            state_file.write_bytes(state);(root/'saved-ram.zlib').write_bytes(zlib.compress(ram));saved_file.write_text(json.dumps({'binding':binding,'payloadSha256':sha(state),'saved':saved},indent=2))
            expected=[]
            for f in range(args.frames):
                observation,ram,_=n.observe(n.tick(continuation(f)));expected.append(observation)
                if ram is not None:(root/f'reference-{f}.zlib').write_bytes(zlib.compress(ram))
            ref_file.write_text(json.dumps({'binding':binding,'inputs':[continuation(f) for f in range(args.frames)],'observations':expected},indent=2))
            report['referenceUniqueRamSnapshots']=len({r['ramSha'] for r in expected if r['ramSha']})
            if args.mode=='save':report['status']='REFERENCE_SAVED';return report
        else:
            # Ordinary cold load and prefix, then native restoration in a new process.
            run_prefix();data=json.loads(saved_file.read_text());assert data['binding']==binding,'Reference configuration mismatch'
            state=state_file.read_bytes();assert sha(state)==data['payloadSha256'];saved=data['saved'];report['saveApiResult']='from-previous-process';report['payloadBytes']=len(state);report['prefixCalls']=n.call_count
        reference=json.loads(ref_file.read_text());assert reference['binding']==binding;expected=reference['observations'];inputs=reference['inputs'];assert len(expected)<=600
        for cycle in range(args.cycles):
            result=n.load(state);row={'cycle':cycle,'loadApiResult':result,'payloadBytes':len(state)};report['cycles'].append(row)
            if not result:row['status']='LOAD_FAILED';row['detail']='LOAD_REJECTED';continue
            immediate,ram,_=n.observe(force=True);row['initialRamEqual']=ram==zlib.decompress((root/'saved-ram.zlib').read_bytes());row['continuedCalls']=len(inputs)
            counters=dict(ramDifferences=0,snapshotAvailabilityDifferences=0,videoDifferences=0,videoPublicationDifferences=0,audioDifferences=0,semanticDifferences=0,freshSnapshots=0,newVideoFrames=0);first={};details=[]
            for f,control in enumerate(inputs):
                actual,ram,pixels=n.observe(n.tick(control));target=expected[f];ram_diff=actual['ramSha']!=target['ramSha'];snapshot_diff=actual['freshSnapshot']!=target['freshSnapshot'];video_diff=actual['videoSha']!=target['videoSha'] or actual['videoSize']!=target['videoSize'];publication_diff=bool(actual['flags']&2)!=bool(target['flags']&2);audio_diff=actual['audioSha']!=target['audioSha'];semantic_diff=actual['semantic']!=target['semantic']
                if args.capture_image and cycle==0 and f==len(inputs)-1:png(args.report.with_suffix('.continued.private.png'),*actual['videoSize'],pixels)
                for key,value in [('ramDifferences',ram_diff),('snapshotAvailabilityDifferences',snapshot_diff),('videoDifferences',video_diff),('videoPublicationDifferences',publication_diff),('audioDifferences',audio_diff),('semanticDifferences',semantic_diff)]:
                    counters[key]+=value
                    if value and key not in first:first[key]=f
                counters['freshSnapshots']+=actual['freshSnapshot'];counters['newVideoFrames']+=bool(actual['flags']&2)
                if ram_diff and ram is not None and target['ramSha'] is not None and len(details)<3:
                    before=zlib.decompress((root/f'reference-{f}.zlib').read_bytes());offset=next(i for i,(a,b) in enumerate(zip(ram,before)) if a!=b);details.append({'step':f,'firstByteOffset':offset,'differingBytes':sum(a!=b for a,b in zip(ram,before))})
            row.update(counters);row['firstDifference']=first;row['ramDifferenceDetails']=details
            row['status']='NOT_YET_VERIFIED' if counters['freshSnapshots']!=len(inputs) and not counters['snapshotAvailabilityDifferences'] else 'CONTINUATION_FAILED' if not row['initialRamEqual'] or counters['ramDifferences'] or counters['snapshotAvailabilityDifferences'] or counters['semanticDifferences'] else 'PRESENTATION_FAILED' if counters['videoDifferences'] or counters['videoPublicationDifferences'] else 'SUPPORTED_WITH_RESTRICTIONS'
        report['measuredContinuationStatus']=next((r['status'] for r in report['cycles'] if r['status']!='SUPPORTED_WITH_RESTRICTIONS'),'SUPPORTED_WITH_RESTRICTIONS')
        # Matching an uninterrupted reference can repeat an already bad image.
        # This tool alone cannot qualify visual gameplay or enable production states.
        report['status']='NOT_YET_VERIFIED' if report['measuredContinuationStatus']=='SUPPORTED_WITH_RESTRICTIONS' else report['measuredContinuationStatus']
        report['presentationReviewRequired']=True
        report['audioEquivalenceClaimed']=False;report['wholeGameOrHiddenStateEquivalenceClaimed']=False;return report
    finally:
        n.finish();report['cleanupCompleted']=True;report['seconds']=time.monotonic()-started

if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--sdk',type=Path,required=True);p.add_argument('--case',type=Path,required=True);p.add_argument('--report',type=Path,required=True);p.add_argument('--work-root',type=Path);p.add_argument('--renderer',choices=['gpu','software'],default='gpu');p.add_argument('--capture-off',action='store_true');p.add_argument('--capture-image',action='store_true');p.add_argument('--immediate',action='store_true');p.add_argument('--frames',type=int,default=120);p.add_argument('--cycles',type=int,default=3);p.add_argument('--mode',choices=['run','save','load'],default='run');args=p.parse_args();assert 1<=args.frames<=600 and 1<=args.cycles<=5;args.report.parent.mkdir(parents=True,exist_ok=True)
    try:result=main(args)
    except Exception as e:
        result={'status':'INVESTIGATION_SETUP_FAILED','cause':'UNCONFIRMED','error':str(e)};args.report.write_text(json.dumps(result,indent=2)+'\n');raise
    args.report.write_text(json.dumps(result,indent=2)+'\n');print(json.dumps({'status':result['status'],'cycles':result['cycles'],'seconds':result['seconds']},indent=2))

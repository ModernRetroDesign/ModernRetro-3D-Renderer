# SPDX-License-Identifier: MIT
"""Replay recorded ordinary inputs/tray actions through the independent frontend."""
import ctypes as C,hashlib,json,sys
from pathlib import Path
library,configuration,trace,directory=sys.argv[1:];root=Path(directory)
cfg=json.loads(Path(configuration).read_text());dll=C.CDLL(str(Path(library).resolve()))
dll.ps1ProbeOpen.argtypes=[C.c_char_p];dll.ps1ProbeOpen.restype=C.c_int
dll.ps1ProbeError.restype=C.c_char_p
dll.ps1ProbeStep.argtypes=[C.c_uint,C.c_uint];dll.ps1ProbeStep.restype=C.c_int
dll.ps1ProbeObserve.restype=C.c_char_p
dll.ps1ProbeVideo.argtypes=[C.POINTER(C.c_uint),C.POINTER(C.c_uint)];dll.ps1ProbeVideo.restype=C.POINTER(C.c_uint8)
dll.ps1ProbeEject.restype=C.c_int;dll.ps1ProbeInsert.argtypes=[C.c_char_p];dll.ps1ProbeInsert.restype=C.c_int
dll.ps1ProbeExportCard.argtypes=[C.c_uint,C.c_char_p];dll.ps1ProbeExportCard.restype=C.c_int
dll.ps1ProbeClose.restype=None
def pixels():
    w=C.c_uint();h=C.c_uint();p=dll.ps1ProbeVideo(C.byref(w),C.byref(h));return w.value,h.value,C.string_at(p,w.value*h.value*4)
def counter(w,h,p,value):
    return w==320 and h==240 and all((sum(p[(80*w+28+36*b)*4:(80*w+28+36*b)*4+3])>500)==bool(value&(1<<b)) for b in range(8))
assert dll.ps1ProbeOpen(str(Path(configuration).resolve()).encode()),dll.ps1ProbeError().decode()
rows=[];previous=0
try:
    with Path(trace).open(encoding='utf-8') as source,(root/'frames.private.jsonl').open('x',encoding='utf-8') as out:
        for line in source:
            expected=json.loads(line);stage=expected['stage']
            if stage=='native-tray-ejected':assert dll.ps1ProbeEject()
            elif stage=='native-disc-two-inserted':assert dll.ps1ProbeInsert(cfg['discs'][1].encode())
            elif stage=='native-disc-one-inserted':assert dll.ps1ProbeInsert(cfg['discs'][0].encode())
            elif not stage:
                buttons=expected['nativeHostButtons'];assert dll.ps1ProbeStep(buttons[0],buttons[1])
            observed=json.loads(dll.ps1ProbeObserve());w,h,rgba=pixels()
            observed.update(stage=stage,nativeFresh=observed['publications']!=previous,
                sameOwnedTelemetry=observed['ownedTelemetry']==expected.get('ownedTelemetry'),
                sameNativePixels=observed['nativeRgbaSha256']==expected.get('nativeConvertedSha256'))
            if not stage:previous=observed['publications']
            data=observed['ownedTelemetry'];observed['nativeCounterPixelsVerified']=counter(w,h,rgba,data[3]) if data[0] in (0x4436324d,0x4336324d) else None
            out.write(json.dumps(observed)+'\n');out.flush();rows.append(observed)
            if stage:
                with (root/(str(len(rows))+'.native.ppm')).open('xb') as f:f.write(f'P6\n{w} {h}\n255\n'.encode()+b''.join(rgba[i:i+3] for i in range(0,len(rgba),4)))
    cards=[]
    for port in (0,1):
        path=root/('final-card-'+str(port+1)+'.mcd');ok=bool(dll.ps1ProbeExportCard(port,str(path).encode()));cards.append(dict(exported=ok,sha256=hashlib.sha256(path.read_bytes()).hexdigest() if ok else None))
    result=dict(format='mrr-independent-ps1-presentation',version=1,rows=len(rows),
        binarySha256=hashlib.sha256(Path(library).read_bytes()).hexdigest(),
        configurationSha256=hashlib.sha256(Path(configuration).read_bytes()).hexdigest(),
        inputTraceSha256=hashlib.sha256(Path(trace).read_bytes()).hexdigest(),
        firmwareSha256=hashlib.sha256(Path(cfg['firmware']).read_bytes()).hexdigest() if not cfg.get('owned',False) else None,
        initialCardSha256=[hashlib.sha256(Path(p).read_bytes()).hexdigest() if p else None for p in cfg['cards']],
        nativePixelDifferences=sum(not x['sameNativePixels'] for x in rows),
        telemetryDifferences=sum(not x['sameOwnedTelemetry'] for x in rows),stages=[x for x in rows if x['stage']],cards=cards,nativeStateCalls=0,
        limits='Exact recorded input/run/tray sequence; normal same BIOS/controllers/cards. No validation-only filesystem work or project hooks. Native initial entropy and threaded GPU execution are not forced or synchronized.')
    with (root/'result.private.json').open('x',encoding='utf-8') as f:json.dump(result,f,indent=2)
    print(json.dumps(dict(rows=len(rows),pixelDifferences=result['nativePixelDifferences'],telemetryDifferences=result['telemetryDifferences'])))
finally:dll.ps1ProbeClose()

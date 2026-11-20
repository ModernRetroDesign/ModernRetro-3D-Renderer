"""Run the real Release PS1 smoke and report phase timings and Windows process memory."""
import argparse
import ctypes
from ctypes import wintypes
import json
from pathlib import Path
import re
import statistics
import subprocess
import time

p=argparse.ArgumentParser()
p.add_argument('--exe',required=True,type=Path)
p.add_argument('--out',type=Path,default=Path('out/ps1-benchmark'))
p.add_argument('--runs',type=int,default=3)
a=p.parse_args()
if not 1<=a.runs<=10:raise SystemExit('Use 1..10 runs')
a.out.mkdir(parents=True,exist_ok=True)
class Memory(ctypes.Structure):
    _fields_=[('cb',wintypes.DWORD),('faults',wintypes.DWORD)]+[(name,ctypes.c_size_t) for name in
        ('peak','current','peakPaged','paged','peakNonpaged','nonpaged','pagefile','peakPagefile')]
kernel=ctypes.WinDLL('kernel32',use_last_error=True)
kernel.OpenProcess.argtypes=[wintypes.DWORD,wintypes.BOOL,wintypes.DWORD]
kernel.OpenProcess.restype=wintypes.HANDLE
kernel.K32GetProcessMemoryInfo.argtypes=[wintypes.HANDLE,ctypes.POINTER(Memory),wintypes.DWORD]
kernel.K32GetProcessMemoryInfo.restype=wintypes.BOOL
kernel.CloseHandle.argtypes=[wintypes.HANDLE]
records=[]
for i in range(a.runs):
    path=a.out/f'run-{i+1}.log'
    with path.open('w',encoding='utf-8') as log:
        process=subprocess.Popen([str(a.exe.resolve()),'--console-smoke','ps1'],stdout=log,stderr=subprocess.STDOUT)
        handle=kernel.OpenProcess(0x0410,False,process.pid)
        peak=0;commit=0
        try:
            while process.poll() is None:
                memory=Memory();memory.cb=ctypes.sizeof(memory)
                if handle and kernel.K32GetProcessMemoryInfo(handle,ctypes.byref(memory),memory.cb):
                    peak=max(peak,memory.peak);commit=max(commit,memory.peakPagefile)
                time.sleep(.01)
        finally:
            if handle:kernel.CloseHandle(handle)
        if process.returncode:raise SystemExit(f'PS1 smoke failed; see {path}')
    text=path.read_text(encoding='utf-8')
    phases=re.search(r'native ([\d.eE+-]+), snapshot ([\d.eE+-]+), video copy ([\d.eE+-]+), extraction ([\d.eE+-]+), semantic decode ([\d.eE+-]+), scene ([\d.eE+-]+), render ([\d.eE+-]+); GPU ms ([\d.eE+-]+)',text)
    observers=re.search(r'GPU ([\d.eE+-]+), GTE ([\d.eE+-]+), VRAM ([\d.eE+-]+), texture conversion ([\d.eE+-]+); CPU frame range ([\d.eE+-]+)\.\.([\d.eE+-]+) ms; application render targets (\d+) bytes',text)
    if not phases or not observers:raise SystemExit(f'Missing phase report in {path}')
    record=dict(zip(('native_ms','snapshot_ms','video_copy_ms','extraction_ms','semantic_ms','scene_ms','render_cpu_ms','gpu_ms'),map(float,phases.groups())))
    record.update(zip(('gpu_capture_ms','gte_capture_ms','vram_capture_ms','texture_conversion_ms','frame_min_ms','frame_max_ms','render_target_bytes'),map(float,observers.groups())))
    record['peak_working_set_bytes']=peak
    record['peak_private_commit_bytes']=commit
    records.append(record)
report=dict(mode='Unpaced 80-frame PS1 hybrid Vulkan smoke, UI excluded',runs=records,
    medians={key:statistics.median(record[key] for record in records) for key in records[0]},
    memory_note='Working set includes PS1 CPU capture buffers, application Vulkan and driver CPU allocations. Render targets cover the application renderer; total driver GPU VRAM is not measured (PS1 itself uses software rasterization).')
(a.out/'report.json').write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8')
print(json.dumps(report['medians'],indent=2))

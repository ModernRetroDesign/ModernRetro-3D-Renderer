# SPDX-License-Identifier: MIT
"""Local original-fixture benchmark campaign and matched-configuration comparison. No uploads."""
import argparse, hashlib, json, os, pathlib, platform, statistics, subprocess, math

def compare(before, after, relative=.15, absolute=.05,memory_relative=.1,memory_absolute=33554432,upload_allowance=0,variance_relative=.5,variance_absolute=.25):
    if any(not math.isfinite(v) or v<0 for v in (relative,absolute,memory_relative,memory_absolute,upload_allowance,variance_relative,variance_absolute)):raise ValueError('Regression tolerances must be finite and nonnegative')
    keys=('build','device','validation','layerEnvironment','cpu','platform','objects','frames','resolution','hardware','host')
    mismatch=[k for k in keys if k not in before or k not in after or before[k]!=after[k]]
    if mismatch:return {'status':'incomparable','mismatched':mismatch}
    rows=[];variance=[];resources=[]
    for name,b in before['workloads'].items():
        if name not in after['workloads']:continue
        a=after['workloads'][name]
        for stage in ('update','renderCall','prepare','record','GPU','shadow'):
            if min(b[stage]['count'],a[stage]['count'])<16:continue
            old,new=b[stage]['median'],a[stage]['median']
            rows.append({'workload':name,'stage':stage,'beforeMs':old,'afterMs':new,'changePercent':100*(new/old-1) if old else None,'regression':new>old*(1+relative)+absolute})
            if 'variance' in b[stage] and 'variance' in a[stage]:
                oldv,newv=b[stage]['variance'],a[stage]['variance'];variance.append({'workload':name,'stage':stage,'beforeMsSquared':oldv,'afterMsSquared':newv,'regression':newv>oldv*(1+variance_relative)+variance_absolute})
    for section,key in [('memoryAfter','privateCommit'),('memoryAfter','workingSet'),('resources','meshUploads'),('resources','textureUploads')]:
        old=before.get(section,{}).get(key);new=after.get(section,{}).get(key)
        if old is None or new is None:continue
        limit=old*(1+memory_relative)+memory_absolute if section=='memoryAfter' else old+upload_allowance
        resources.append({'metric':key,'before':old,'after':new,'delta':new-old,'limit':limit,'regression':new>limit})
    return {'status':'compared','relativeTolerance':relative,'absoluteMilliseconds':absolute,'memoryRelativeTolerance':memory_relative,'memoryAbsoluteBytes':memory_absolute,'uploadAllowance':upload_allowance,'varianceRelativeTolerance':variance_relative,'varianceAbsoluteMsSquared':variance_absolute,'measurements':rows,'varianceChecks':variance,'resourceChecks':resources,'regressions':sum(r['regression'] for r in rows+variance+resources),'pixelDigestsEqual':all(before['workloads'][n]['pixelDigest']==after['workloads'][n]['pixelDigest'] for n in before['workloads'])}

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--exe',type=pathlib.Path);p.add_argument('--out',type=pathlib.Path,required=True)
    p.add_argument('--runs',type=int,default=3);p.add_argument('--frames',type=int,default=64);p.add_argument('--objects',type=int,default=128);p.add_argument('--seconds',type=int,default=0)
    p.add_argument('--before',type=pathlib.Path);p.add_argument('--after',type=pathlib.Path);p.add_argument('--relative',type=float,default=.15);p.add_argument('--absolute-ms',type=float,default=.05)
    p.add_argument('--memory-relative',type=float,default=.1);p.add_argument('--memory-absolute-bytes',type=int,default=33554432);p.add_argument('--upload-allowance',type=int,default=0);p.add_argument('--variance-relative',type=float,default=.5);p.add_argument('--variance-absolute',type=float,default=.25)
    a=p.parse_args();a.out.mkdir(parents=True,exist_ok=True)
    if a.before and a.after:
        result=compare(json.loads(a.before.read_text()),json.loads(a.after.read_text()),a.relative,a.absolute_ms,a.memory_relative,a.memory_absolute_bytes,a.upload_allowance,a.variance_relative,a.variance_absolute)
        (a.out/'comparison.json').write_text(json.dumps(result,indent=2)+'\n')
        lines=['# Matched performance comparison',json.dumps({k:v for k,v in result.items() if k not in ('measurements','varianceChecks','resourceChecks')}),'','| Workload | Stage | Before ms | After ms | Change % | Regression |','|---|---|---:|---:|---:|---|']
        for r in result.get('measurements',[]):
            change='n/a' if r['changePercent'] is None else f"{r['changePercent']:.2f}"
            lines.append(f"|{r['workload']}|{r['stage']}|{r['beforeMs']:.6f}|{r['afterMs']:.6f}|{change}|{r['regression']}|")
        lines+=['','Variance and resource checks (raw values; process memory includes core/driver allocations):','```json',json.dumps({'variance':result.get('varianceChecks',[]),'resources':result.get('resourceChecks',[])},indent=2),'```']
        (a.out/'comparison.md').write_text('\n'.join(lines)+'\n');print(json.dumps({k:v for k,v in result.items() if k not in ('measurements','varianceChecks','resourceChecks')}));return
    if not a.exe or not 1<=a.runs<=10:p.error('Use --exe and 1..10 runs, or --before/--after')
    for i in range(a.runs):
        output=a.out/f'run-{i+1}.json'
        with (a.out/f'run-{i+1}.log').open('w') as log:
            subprocess.run([str(a.exe.resolve()),'--performance-benchmark',str(output.resolve()),'--benchmark-frames',str(a.frames),'--benchmark-objects',str(a.objects),'--benchmark-seconds',str(a.seconds)],stdout=log,stderr=subprocess.STDOUT,check=True,timeout=600+a.seconds)
        report=json.loads(output.read_text());report['executableSha256']=hashlib.sha256(a.exe.read_bytes()).hexdigest()
        report['host']={'processor':platform.processor(),'system':platform.platform(),'machine':platform.machine()}
        report['layerEnvironment']=os.environ.get('VK_INSTANCE_LAYERS','')
        output.write_text(json.dumps(report,indent=2)+'\n');print('Completed',i+1,'duration',report['durationSeconds'])

if __name__=='__main__':main()

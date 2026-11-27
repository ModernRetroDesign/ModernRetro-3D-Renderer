# SPDX-License-Identifier: MIT
"""Original fixed cartridge devices, genuine input-generated saves and fresh boot."""
import argparse,json,subprocess,time
from pathlib import Path
p=argparse.ArgumentParser()
for key in ('child','directory','work','report'):p.add_argument('--'+key,required=True)
a=p.parse_args();root=Path(a.work).resolve()/('cartridge-progress-'+str(time.time_ns()));root.mkdir(parents=True)
results=[]
for system,name in [('nes-ntsc','progress.nes'),('master-system','progress.sms'),('genesis','progress.md'),('gba','progress-sram.gba'),('gba','progress-flash64.gba'),('gba','progress-flash128.gba')]:
    for observation in ('on','off'):
        directory=root/(name+'-'+observation);directory.mkdir()
        pair=[]
        for mode in ('write','read'):
            run=subprocess.run([a.child,mode,str(directory/'saves'),str(Path(a.directory).resolve()/name),system,observation],capture_output=True,text=True,timeout=120)
            (directory/(mode+'.stdout.log')).write_text(run.stdout,encoding='utf-8');(directory/(mode+'.stderr.log')).write_text(run.stderr,encoding='utf-8')
            if run.returncode:raise RuntimeError(f'{name}/{observation}/{mode} failed; private logs retained in {directory}')
            pair.append(json.loads(run.stdout))
        assert pair[0]['sha256']==pair[1]['sha256'] and pair[0]['nativeVideoSha256']==pair[1]['nativeVideoSha256']
        assert pair[0]['currentProgress']==pair[1]['loadedAtBoot']==3
        results.append(dict(system=system,fixture=name,observation=observation,distinctProcesses=True,cases=pair))
report=dict(format='mrr-m26-fixed-cartridge-progress',version=1,configurations=results,processes=24,
            limits='Owned NROM battery, ordinary Sega SRAM, MD lower-lane SRAM, GBA SRAM/Flash first sector. No retail, all-mapper/Flash protocol, MD EEPROM, GBA dynamic EEPROM, RTC or accessory qualification.')
dest=Path(a.report);dest.parent.mkdir(parents=True,exist_ok=True)
if dest.exists():dest=dest.with_name(dest.stem+'-'+str(time.time_ns())+dest.suffix)
with dest.open('x',encoding='utf-8') as f:json.dump(report,f,indent=2)
print(json.dumps(dict(processes=24,status='IMPLEMENTED_AND_VERIFIED')))

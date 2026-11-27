# SPDX-License-Identifier: MIT
"""Original LoROM progress with normal local firmware, never bundled BIOS data."""
import argparse,json,os,subprocess,time
from pathlib import Path
p=argparse.ArgumentParser()
for key in ('child','rom','work','report'):p.add_argument('--'+key,required=True)
p.add_argument('--firmware-config',default=os.getenv('MRR_TEST_SNES_FIRMWARE_CONFIG'))
a=p.parse_args()
if not a.firmware_config:
    print('SKIP: normal private SNES firmware configuration unavailable');raise SystemExit(77)
root=Path(a.work).resolve()/('snes-progress-'+str(time.time_ns()));root.mkdir(parents=True);cases=[]
for observation in ('on','off'):
    directory=root/observation;directory.mkdir();pair=[]
    for mode in ('write','read'):
        run=subprocess.run([a.child,mode,str(directory/'saves'),a.rom,'snes',observation,a.firmware_config],capture_output=True,text=True,timeout=120)
        (directory/(mode+'.stdout.log')).write_text(run.stdout,encoding='utf-8');(directory/(mode+'.stderr.log')).write_text(run.stderr,encoding='utf-8')
        if run.returncode:raise RuntimeError(f'original SNES {observation}/{mode} failed; private evidence retained')
        pair.append(json.loads(run.stdout))
    assert pair[0]['nativeVideoSha256']==pair[1]['nativeVideoSha256'] and pair[0]['currentProgress']==pair[1]['loadedAtBoot']==3
    cases.append(dict(observation=observation,distinctProcesses=True,cases=pair))
result=dict(format='mrr-m26-original-snes-progress',version=1,status='IMPLEMENTED_AND_VERIFIED',processes=4,configurations=cases,
    limits='One original ordinary LoROM/8-KiB SRAM program, real normal local SPC IPL path, no synthesized boot or state restore. Three native game saves and fresh native progress/color acceptance. Not retail save-point, all-board, coprocessor, RTC or accessory qualification.')
dest=Path(a.report);dest.parent.mkdir(parents=True,exist_ok=True)
if dest.exists():dest=dest.with_name(dest.stem+'-'+str(time.time_ns())+dest.suffix)
with dest.open('x',encoding='utf-8') as f:json.dump(result,f,indent=2)
print(json.dumps(dict(status=result['status'],processes=4)))

# SPDX-License-Identifier: MIT
"""Owned SDL virtual pads through production native adapter, distinct processes."""
import argparse,json,subprocess,tempfile
from pathlib import Path
p=argparse.ArgumentParser()
for name in ('child','rom','report'):p.add_argument('--'+name,required=True)
a=p.parse_args();cases=[]
for capture in ('on','off'):
    with tempfile.TemporaryDirectory(prefix='mrr-owned-sdl-native-') as root:
        pair=[]
        for phase in ('write','read'):
            r=subprocess.run([a.child,phase,root,a.rom,capture],capture_output=True,text=True,timeout=90)
            if r.returncode:raise RuntimeError(f'{capture}/{phase}: {r.stdout} {r.stderr}')
            pair.append(json.loads(r.stdout))
        assert pair[0]['progress']==pair[1]['loadedAtBoot']==3
        cases.append(dict(capture=capture,distinctProcesses=True,cases=pair))
report=dict(format='mrr-m26-sdl-native-restart',version=1,configurations=cases,
    limits='Two owned SDL virtual digital gamepads; explicit weak-identity confirmation, reversed arrival order, normal PS1 card boot. Physical devices, analog native N64 ports and desktop widget operation are separate qualification.')
Path(a.report).parent.mkdir(parents=True,exist_ok=True)
Path(a.report).write_text(json.dumps(report,indent=2),encoding='utf-8')
print(json.dumps(report))

"""Generate scoped PS1 profiles using the shared N64 visual presentation assets."""
import argparse
import hashlib
import json
import re
from pathlib import Path

root=Path(__file__).resolve().parent.parent
p=argparse.ArgumentParser()
p.add_argument('--rom',type=Path,default=root/'out/ps1-homebrew/ModernRetro3dRendererPS1Demo.exe')
a=p.parse_args()
digest=hashlib.sha256(a.rom.read_bytes()).hexdigest()
def save(folder,value):
    (root/'profiles'/folder/(value['id']+'.json')).write_text(json.dumps(value,indent=2)+'\n',encoding='utf-8')
system=dict(type='system',version=1,id='ps1',name='PlayStation · MRR bare-metal EXE family',backend='ares',
    coordinates=dict(up='y',handedness='right',units=1),nativeResolution=[320,240],nativeHz=60,
    capabilities=[dict(key=k,status='verified',evidence='Hash-scoped MRR-PS1-1 metadata cross-checked against actual GPU/GTE observations.')
        for k in ['scene','objectType','actorKind','instance','animation','geometry','texture']],
    memoryRegions=[dict(id=k,start=base,size=size,access='read') for k,base,size in [
        ('cpu-ram',0,2097152),('scratchpad',0x1f800000,1024),('vram',0,1048576),('ps1-gpu',0,131072),
        ('ps1-gte',0,270336),('ps1-gp0',0,65536),('ps1-dma',0,4096),('ps1-capture-state',0,32)]])
save('systems',system)
game=dict(type='game',version=1,id='ps1-demo',name='ModernRetro3dRenderer PS1 Demo',system='ps1',backends=['ares'],
    content=['homebrew:ps1-demo'],romHashes=[digest],scene='ps1-demo',coordinates=dict(offset=[0,0,0],scale=1),dimension='volume',
    camera='decoded',compatibility=dict(systemVersion=1),decoder=dict(id='mrr-ps1-demo',region='cpu-ram',offset=4096,size=1024,version=1),
    defaultVisual='ps1-original-geometry',objects=[dict(type=t,key=k) for t,k in [('player','pilot'),('enemy','drone'),('collectible','crystal')]])
save('games',game)
for mode in ['original-geometry','debug-geometry','meshes','sprites','hybrid']:
    value=json.loads((root/'profiles/visuals'/('n64-'+mode+'.json')).read_text(encoding='utf-8'))
    value.update(id='ps1-'+mode,name='PS1 · '+mode.replace('-',' ').title(),system='ps1',game='ps1-demo')
    save('visuals',value)
source=json.loads((root/'profiles/visuals/ps1-original-geometry.json').read_text(encoding='utf-8'))
source.update(id='ps1-source-order',name='PS1 · Captured world submission order')
source['graphics']=dict(enabled=True,pbr=False,debug=0,shadows=False,bloom=False,fog=False,reflections=False,toneMap=0)
save('visuals',source)
header=root/'include/ModernRetro3dRenderer/Ps1Graphics.hpp'
header.write_text(re.sub(r'(ps1DemoDigest=")[^"]+',r'\g<1>'+digest,header.read_text(encoding='utf-8')),encoding='utf-8')
path=root/'profiles/compatibility.json'
registry=json.loads(path.read_text(encoding='utf-8'))
registry['systems']=[s for s in registry['systems'] if s['system']!='ps1']
registry['systems'].append(dict(system='ps1',family='PlayStation',backend='ares',controller='Digital pad: D-pad, Cross/Circle/Square/Triangle, L1/L2/R1/R2, Start/Select',
    formats=['MRR-marked bare-metal PS-X EXE; no BIOS services'],memory=[r['id'] for r in system['memoryRegions']],
    graphics=dict(GP0_screen_primitives='verified',GTE_RTPS_RTPT='verified',CLUT4_CLUT8_RGB555='verified',world='metadata-assisted'),
    saveData='unavailable',level=2,video='verified-controlled-family',audio='connected-silent-fixture',semanticScene='game-profile-specific',
    replacementRendering='game-profile-specific',saveStates='unavailable',issues=['Original reset stub is not a general BIOS.',
        'No retail disc or BIOS service compatibility claim.','GPU-only primitives have screen-space provenance.',
        'Modern depth/lighting differs from PS1 source order, affine texturing and blend arithmetic.']))
registry['games']=[g for g in registry['games'] if g['profile']!='ps1-demo']
registry['games'].append(dict(profile='ps1-demo',system='ps1',backend='ares',sha256=digest,level=5,semanticScene='verified',
    replacementModes=['original-geometry','modern-meshes','directional-sprites','hybrid'],sourceComparison='verified'))
path.write_text(json.dumps(registry,indent=2)+'\n',encoding='utf-8')
print(digest)

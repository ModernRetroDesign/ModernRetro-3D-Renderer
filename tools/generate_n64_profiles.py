"""Generate the original N64 demo's ordinary version-one profiles."""
import copy
import hashlib
import json
from pathlib import Path
root = Path(__file__).resolve().parent.parent
digest = hashlib.sha256((root/'out/n64-homebrew/ModernRetro3dRendererN64Demo.z64').read_bytes()).hexdigest()
microcode=bytes.fromhex('8c0800108c09001440884000408948000000000d000000000000000000000000')+bytes(4096-32)
microcode_digest=hashlib.sha256(microcode).hexdigest()
def save(folder, value):
    (root/'profiles'/folder/(value['id']+'.json')).write_text(json.dumps(value, indent=2)+'\n', encoding='utf-8')
keys = ['scene','objectType','actorKind','instance','animation','geometry','texture']
system = dict(type='system',version=1,id='n64',name='Nintendo 64 · MRR direct-boot family',backend='ares',
    coordinates=dict(up='y',handedness='right',units=1),nativeResolution=[320,240],nativeHz=48681818/813721,
    capabilities=[dict(key=k,status='verified',evidence='Original MRR-RSP-1 task and hash-scoped telemetry agree at VI.') for k in keys],
    memoryRegions=[dict(id=k,start=base,size=size,access='read') for k,base,size in
        [('rdram',0,4194304),('rsp-imem',0x04001000,4096),('n64-task',0,4096),('n64-rdp',0,32768),('n64-capture-state',0,32),('n64-rsp-imem',0,4096)]])
save('systems',system)
game=dict(type='game',version=1,id='n64-demo',name='ModernRetro3dRenderer N64 Demo',system='n64',backends=['ares'],
    content=['homebrew:n64-demo'],romHashes=[digest],scene='n64-demo',coordinates=dict(offset=[0,0,0],scale=1),dimension='volume',
    camera='decoded',compatibility=dict(systemVersion=1),decoder=dict(id='mrr-n64-demo',region='rdram',offset=4096,size=1024,version=1),
    defaultVisual='n64-original-geometry',objects=[dict(type=t,key=k) for t,k in [('player','pilot'),('enemy','drone'),('collectible','crystal')]])
save('games',game)
game['compatibility']['graphicsDecoder']=dict(version=1,id='mrr-rsp-1',imemSha256=microcode_digest)
save('games',game)
for mode in ['original-geometry','meshes','sprites','hybrid']:
    value=dict(type='visual',version=1,id='n64-'+mode,name='N64 · '+('Original Geometry / Modern Renderer' if mode=='original-geometry' else mode.title()),game='n64-demo',system='n64',
        fallback='original',rendering=dict(mode='retro3d' if mode=='original-geometry' else 'enhanced3d',characters='mixed',world='original',
        background=[.0094,.0094,.0094],lighting=0 if mode=='original-geometry' else .8,shadows=mode!='original-geometry'),
        camera=dict(mode='decoded',projection='perspective',fov=.927295218),
        pixels=dict(lowResolution=False,resolution=[320,240],preserveAspect=True,integerScale=False),assets=[],materials=[],rules=[])
    if mode!='original-geometry':
        value['assets']=[dict(id='robots',kind='atlas',builtin='demo-robots'),dict(id='armor',kind='mesh',file='assets/barricade.mesh.json')]
        value['assets'].append(dict(id='panels',kind='texture',file='assets/industrial.rgba',dimensions=[16,16]))
        value['materials']=[dict(id='modern-prop',value=dict(color=[.6,.8,.9],texture='panels',metallic=.55,roughness=.35))]
        value['rules'].append(dict(id='prop-material',scope='instance',match=dict(instance=10),appearance=dict(kind='material',material='modern-prop')))
        for kind in ['pilot','drone']:
            sprite=mode=='sprites' or (mode=='hybrid' and kind=='pilot')
            look=dict(kind='sprite',asset='robots',actor='arenaPlayer' if kind=='pilot' else 'arenaPatrol',billboard='upright',offset=[0,-1,0]) if sprite else dict(kind='mesh',asset='armor',scale=[.7,.8,.7],tint=[.25,.85,.9,1])
            if sprite:look.update(spriteLighting='directional',spriteShadow='proxy' if mode=='hybrid' else 'contact')
            value['rules'].append(dict(id=kind+'-replacement',scope='game',match=dict(objectType=kind),appearance=look))
        modern=json.loads((root/'profiles/visuals/arena-modern-mesh.json').read_text(encoding='utf-8'))
        if 'graphics' in modern:value['graphics']=copy.deepcopy(modern['graphics'])
        if 'lights' in modern:value['lights']=copy.deepcopy(modern['lights'])
    save('visuals',value)
debug=json.loads((root/'profiles/visuals/n64-original-geometry.json').read_text(encoding='utf-8'))
debug.update(id='n64-debug-geometry',name='N64 · Geometry diagnostics')
debug['graphics']=dict(enabled=True,pbr=False,debug=1,shadows=False,bloom=False,fog=False,reflections=False,toneMap=0)
save('visuals',debug)
header=root/'include/ModernRetro3dRenderer/N64Graphics.hpp'
text=header.read_text(encoding='utf-8')
import re
text=re.sub(r'(n64DemoDigest = ")[^"]+',r'\g<1>'+digest,text)
text=re.sub(r'(n64MicrocodeDigest = ")[^"]+',r'\g<1>'+microcode_digest,text)
header.write_text(text,encoding='utf-8')
registry_path=root/'profiles/compatibility.json'
registry=json.loads(registry_path.read_text(encoding='utf-8'))
registry['systems']=[s for s in registry['systems'] if s['system']!='n64']
registry['systems'].append(dict(system='n64',family='Nintendo 64',backend='ares',controller='Analog stick, D-pad, A/B/Z/Start, L/R and four C buttons',
    formats=['128 KiB big-endian MRRN64 direct-boot cartridge family'],memory=['rdram','rsp-imem','n64-task','n64-rdp','n64-capture-state','n64-rsp-imem'],
    graphics=dict(MRR_RSP_1='verified',RDP_screen_triangles='verified',RGBA16_8x8='verified',F3DEX='unsupported',other_microcode='unsupported'),
    saveData='unavailable',level=2,video='verified-controlled-family',audio='connected-silent-fixture',semanticScene='game-profile-specific',
    replacementRendering='game-profile-specific',saveStates='unavailable',issues=['Native N64 graphics requires paraLLEl-RDP and a supported Vulkan driver.',
        'Original direct boot does not support Nintendo IPL3/retail ROM boot.','Only the original MRR graphics protocol and scoped RGBA16 texture path are verified.']))
registry['games']=[g for g in registry['games'] if g['profile']!='n64-demo']
registry['games'].append(dict(profile='n64-demo',system='n64',backend='ares',sha256=digest,level=5,semanticScene='verified',
    replacementModes=['original-geometry','modern-meshes','directional-sprites','hybrid'],sourceComparison='verified'))
registry_path.write_text(json.dumps(registry,indent=2)+'\n',encoding='utf-8')
print(digest)

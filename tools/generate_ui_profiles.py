#!/usr/bin/env python3
"""Original UI20 presentation examples; no commercial content or inferred values."""
import copy
import json
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
def write(path, value):
    path.write_text(json.dumps(value, indent=2) + '\n', encoding='utf-8')

def main():
    game = json.loads((ROOT/'profiles/games/signal-yard.json').read_text(encoding='utf-8'))
    game.update(id='signal-interface', name='Signal Interface · original UI20 demonstration',
                content=['homebrew:signal-interface'], scene='signal-interface',
                romHashes=['d7c2c2813c3a4f6f3dc60bfee017e9687d3df8d0e567736c419d13571ad7c24b'],
                decoder=dict(id='mrr-ui20', region='cpu-ram', offset=1024, size=64, version=1),
                defaultVisual='interface-enhanced',
                objects=[dict(type='player',key='pilot'),dict(type='enemy',key='boss'),dict(type='other',key='spark')],
                tiles=[dict(source=1,id='floor',group='solid',layer='foreground')])
    write(ROOT/'profiles/games/signal-interface.json', game)
    visual=json.loads((ROOT/'profiles/visuals/signal-yard-2d.json').read_text(encoding='utf-8'))
    visual.update(version=2,id='interface-enhanced',name='Signal Interface · oversized sprites and HD UI',game='signal-interface',fallback='original')
    visual['rendering']['background']=[.025,.045,.09]
    visual['pixels']=dict(lowResolution=False,resolution=[256,240],preserveAspect=True,integerScale=False)
    visual['assets']=[dict(id=name,kind='atlas',file='assets/enhanced2d/'+file+'.json')
                      for name,file in [('oversized','oversized'),('font-hd','font-hd'),('font-symbols','font-symbols'),('panels','panels')]]
    visual['assets'].append(dict(id='portrait',kind='texture',file='assets/enhanced2d/portrait.rgba',dimensions=[128,128],mipmaps=True))
    visual['rules']=[dict(id='pilot',scope='instance',match=dict(instance=1),requires=['instance'],appearance=dict(kind='sprite',asset='oversized',actor='hero',billboard='upright')),
                     dict(id='boss',scope='instance',match=dict(instance=2),requires=['instance'],appearance=dict(kind='sprite',asset='oversized',actor='boss',billboard='upright')),
                     dict(id='floor',scope='scene',match=dict(scene='signal-interface',tile='floor'),appearance=dict(kind='mesh',material='base',scale=[1,1,.25]))]
    visual['effects']=[]
    ui=dict(version=1,logicalSize=[640,480],safeMargins=[16,16,16,16],scale=1,textScale=1,
            aspect='window',fontFallback=['font-hd','font-symbols'],reducedFlashing=True,reducedBloom=True,
            messages={'message-1':'THE GATE IS OPEN.','message-2':'KEEP YOUR FEET HERE.','message-3':'END OF MESSAGE.'},bindings=[])
    def bind(id,source,kind,bounds,**kwargs):
        b=dict(id=id,source=source,kind=kind,bounds=bounds,layer=20)
        b.update(kwargs);ui['bindings'].append(b)
    def text(id,source,bounds,**kw):
        bind(id,source,'text',bounds,font='font-hd',fontSize=20,outlineWidth=1,**kw)
    for source,x,anchor,pivot,color in [('health',0,[0,0],[0,0],[.2,.9,.5,1]),('ammo',0,[1,0],[1,0],[.9,.7,.2,1])]:
        bind(source+'-panel',source,'panel',[x,0,190,62],anchor=anchor,pivot=pivot,asset='panels',frame=0,nineSlice=6,sourceCover=[.025,.045,.09,1])
        bx=8 if source=='health' else -182
        text(source+'-label',source,[bx,4,140,22],anchor=anchor)
        text(source+'-value',source,[bx+140,4,35,22],anchor=anchor,textMode='value',alignment='right')
        bind(source+'-bar',source,'bar',[bx,34,174,14],anchor=anchor,color=color,background=[.08,.09,.12,1])
    bind('menu-panel','menu','panel',[-200,-100,400,230],anchor=[.5,.5],asset='panels',frame=0,nineSlice=6,sourceCover=[.025,.045,.09,1])
    text('menu-title','menu',[-180,-84,360,30],anchor=[.5,.5],alignment='center',color=[.5,.9,1,1])
    for i in range(3):
        source='menu-'+str(i);y=-35+i*48
        bind(source+'-selection',source,'selection',[-170,y-3,340,38],anchor=[.5,.5],selectedOnly=True,color=[.08,.3,.44,1],sourceCover=[.025,.045,.09,1])
        text(source+'-text',source,[-158,y,316,32],anchor=[.5,.5],alignment='center',sourceCover=[.025,.045,.09,1])
    bind('dialogue-panel','dialogue','panel',[0,-102,608,102],anchor=[0,1],asset='panels',frame=0,nineSlice=6,sourceCover=[.025,.045,.09,1])
    text('dialogue-text','dialogue',[94,-84,492,76],anchor=[0,1],textMode='message')
    bind('portrait','portrait','image',[12,-90,68,76],anchor=[0,1],asset='portrait',filter='linear',sourceCover=[.025,.045,.09,1])
    bind('inventory-panel','inventory','panel',[0,-65,608,65],anchor=[0,1],asset='panels',frame=0,nineSlice=6,sourceCover=[.025,.045,.09,1])
    text('inventory-text','inventory',[14,-50,580,38],anchor=[0,1])
    bind('menu-transition','transition','transition',[-200,-100,400,230],anchor=[.5,.5],color=[.025,.045,.09,.65],layer=40)
    visual['ui']=ui
    write(ROOT/'profiles/visuals/interface-enhanced.json',visual)
    for i,label in enumerate(['native-size','2x','3x','4x','8x','arbitrary']):
        v=copy.deepcopy(visual);v.update(id='interface-'+label,name='Signal Interface · '+label+' texture, unchanged logical size')
        v['rules'][0]['appearance']['actor']='scale-'+str(i)
        write(ROOT/('profiles/visuals/'+v['id']+'.json'),v)
    hybrid=copy.deepcopy(visual);hybrid.update(id='interface-hybrid',name='Signal Interface · hybrid 3D world and oversized 2D actors')
    hybrid['rendering'].update(mode='spritesIn3d',shadows=True,lighting=.6)
    write(ROOT/'profiles/visuals/interface-hybrid.json',hybrid)
    small=copy.deepcopy(visual);small.update(id='interface-16to32',name='Signal Interface · 16 logical pixels, 32 texture pixels')
    small['rules'].append(dict(id='spark',scope='instance',match=dict(instance=3),requires=['instance'],appearance=dict(kind='sprite',asset='oversized',actor='scale-0',sizing=dict(sourceSize=[16,16],logicalSize=[16,16],visualSize=[16,16],unitsPerLogical=.0625,anchor='bottom-center'))))
    write(ROOT/'profiles/visuals/interface-16to32.json',small)

if __name__=='__main__': main()

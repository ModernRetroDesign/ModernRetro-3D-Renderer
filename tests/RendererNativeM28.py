#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Owned NES/Game Boy prefixes: preserve full cold traces and within-step authority.
Cold RAM variation is reported, never normalized or called broken gameplay.
"""
import argparse,hashlib,json,os,subprocess,time
from pathlib import Path
parser=argparse.ArgumentParser(description=__doc__);parser.add_argument('--app',type=Path,required=True);parser.add_argument('--work',type=Path,required=True)
args=parser.parse_args();root=args.work.resolve()/('q-native-'+str(time.time_ns()));root.mkdir(parents=True,exist_ok=False)
env=dict(os.environ);env['SDL_AUDIO_DRIVER']='dummy';env['VK_LAYER_VALIDATE_SYNC']='1';env['VK_LOADER_LAYERS_DISABLE']='~implicit~';env.pop('VK_LAYER_ENABLES',None)
rows=[]
for system in ['nes','gb']:
    cases={}
    for name,mode in [('control1','off'),('record','on'),('control2','off')]:
        path=root/(system+'-'+name+'.json')
        with (root/(system+'-'+name+'.log')).open('x',encoding='utf-8') as log:
            code=subprocess.call([str(args.app.resolve()),'--native-recording-case',system,mode,str(path),'--display-output','sdr'],env=env,stdout=log,stderr=subprocess.STDOUT)
        if code:raise RuntimeError('Native prefix failed; retained '+str(root))
        cases[name]=json.loads(path.read_text());assert len(cases[name]['trace'])==180 and cases[name]['saveStateCalls']==0 and cases[name]['extraNativeSteps']==0
    controls=cases['control1']['trace']==cases['control2']['trace'];recorded=cases['control1']['trace']==cases['record']['trace']
    columns={}
    for key in ['RAM','video','videoFrame','videoBoundary','PCM','frame','input']:
        columns[key]={name:next((n for n,(a,b) in enumerate(zip(cases['control1']['trace'],cases[name]['trace'])) if a[key]!=b[key]),None) for name in ['control2','record']}
    rows.append({'system':system,'controlsEqual':controls,'recordingEqual':recorded,'earliestDifferences':columns,
        'classification':'EXACT_TESTED_PREFIX' if controls and recorded else 'STRICT_BYTE_DIFFERENCES_UNCONFIRMED_IMPACT' if not controls else 'UNCONFIRMED_RECORDING_ASSOCIATION',
        'withinStepAuthority':'All original RAM/native video/PCM/frame checks before and after rendering pass; no assertion is relaxed',
        'recording':cases['record']['recording'],'mediaSha256':cases['record']['mediaSha256']})
result={'format':'mrr-private-native-recording-m28-regression','version':1,'status':'within-step-observation-passed','cases':rows,
        'appSha256':hashlib.sha256(args.app.read_bytes()).hexdigest(),'scope':'Original fixtures only; no retail gameplay or save-state equivalence claim','M275':'not resumed'}
(root/'result.private.json').write_text(json.dumps(result,indent=2)+'\n');print(json.dumps({'evidence':str(root),'cases':rows}))

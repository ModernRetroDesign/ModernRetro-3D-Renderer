# SPDX-License-Identifier: MIT
"""Private end-to-end qualification. No ROM, BIOS, native DLL or state copied to the viewer."""
import hashlib, json, pathlib, shutil, struct, subprocess, sys, time, zlib

app, viewer, system = map(str, sys.argv[1:4])
app, viewer = pathlib.Path(app).resolve(), pathlib.Path(viewer).resolve()
root = pathlib.Path.cwd().resolve()
evidence = root / 'out' / 'm27-fresh-process' / (system + '-' + str(time.time_ns()))
evidence.mkdir(parents=True, exist_ok=False)
captures = root / 'out' / 'm27-native-capture'
def run(args, cwd, log):
    with (evidence / log).open('x', encoding='utf-8') as stream:
        result = subprocess.run(list(map(str,args)), cwd=cwd, stdout=stream, stderr=subprocess.STDOUT, timeout=180)
    if result.returncode:
        raise RuntimeError(f'{log}: child exited {result.returncode}; failed evidence retained')
try:
    if system=='owned':
        native=evidence/'owned-fixtures'
        run([viewer,'--qualify',native],root,'owned-gpu.log')
        source=json.loads((native/'qualification.json').read_text())
        source_capture=native/'owned-3d.mrrscene'
    else:
        if system=='retail':
            if len(sys.argv)!=5:raise RuntimeError('Existing private retail case required')
            run([app,'--scene-capture-retail-case',pathlib.Path(sys.argv[4]).resolve(),evidence/'native-report.private.json'],root,'native.log')
        else:run([app,'--scene-capture-smoke',system], root, 'native.log')
        marker='M27 capture passed: '
        paths=[pathlib.Path(line[len(marker):]).resolve() for line in (evidence/'native.log').read_text(encoding='utf-8').splitlines() if line.startswith(marker)]
        if len(paths)!=1 or paths[0].parent!=captures.resolve():
            raise RuntimeError('Expected one child-specific confined native evidence directory')
        native = paths[0]
        source = json.loads((native/'report.json').read_text())
        source_capture=native/'scene.mrrscene'
    isolated = evidence/'isolated-viewer'; isolated.mkdir()
    shutil.copy2(viewer, isolated/viewer.name)
    for dll in viewer.parent.glob('*.dll'):
        if dll.name.lower() in ('mrr_ares_native.dll','libsameboy.dll'): continue
        shutil.copy2(dll, isolated/dll.name)
    shutil.copy2(source_capture, isolated/'scene.mrrscene')
    initial = sorted(p.name for p in isolated.iterdir())
    if any(p.suffix.lower() not in ('.exe','.dll','.mrrscene') for p in isolated.iterdir()):
        raise RuntimeError('Unapproved viewer startup input')
    # Native child has exited before this separate executable starts.
    run([isolated/viewer.name,'--capture','scene.mrrscene','--project','project','--smoke'], isolated, 'offline.log')
    report = json.loads((isolated/'project'/'offline-verification.json').read_text())
    if report['readbackSha256'] != source['readbackSha256'] or report['nativeExecutionCalls'] != 0:
        raise RuntimeError('Fresh-process presentation/authority mismatch')
    # Decode the existing lossless PNG independently with the standard library.
    png = (isolated/'project'/report['png']).read_bytes()
    if png[:8] != b'\x89PNG\r\n\x1a\n': raise RuntimeError('Invalid PNG signature')
    at=8; compressed=bytearray(); width=height=None
    while at<len(png):
        size=struct.unpack_from('>I',png,at)[0]; kind=png[at+4:at+8]; data=png[at+8:at+8+size]
        if len(data)!=size: raise RuntimeError('Truncated PNG')
        if zlib.crc32(kind+data)!=struct.unpack_from('>I',png,at+8+size)[0]: raise RuntimeError('PNG CRC')
        if kind==b'IHDR':
            width,height,depth,color,*_=struct.unpack('>IIBBBBB',data)
            if depth!=8 or color!=6: raise RuntimeError('Expected unchanged RGBA8')
        if kind==b'IDAT': compressed.extend(data)
        at+=12+size
    raw=zlib.decompress(compressed); stride=width*4
    if len(raw)!=(stride+1)*height or any(raw[y*(stride+1)]!=0 for y in range(height)):
        raise RuntimeError('PNG dimensions/filter mismatch')
    pixels=b''.join(raw[y*(stride+1)+1:(y+1)*(stride+1)] for y in range(height))
    if hashlib.sha256(pixels).hexdigest()!=report['readbackSha256']:
        raise RuntimeError('PNG orientation/color/alpha changed from GPU readback')
    if system=='owned':
        for name in ('owned-2d','owned-25d'):
            shutil.copy2(native/(name+'.mrrscene'),isolated/(name+'.mrrscene'))
            run([isolated/viewer.name,'--capture',name+'.mrrscene','--project',name+'-project','--smoke'],isolated,name+'.log')
            check=json.loads((isolated/(name+'-project')/'offline-verification.json').read_text())
            if not check['expectedPixelsAvailable']:raise RuntimeError('Owned variant was not compared against actual source pixels')
        shutil.copytree(native/'project',isolated/'edited-project')
        run([isolated/viewer.name,'--project','edited-project','--smoke'],isolated,'edited-reopen.log')
        edited=json.loads((isolated/'edited-project'/'offline-verification.json').read_text())
        if edited['readbackSha256']!=source['editedReadbackSha256'] or not edited['expectedPixelsAvailable']:
            raise RuntimeError('Fresh-process edited project did not reproduce its recorded actual Vulkan pixels')
        run([isolated/viewer.name,'--capture','scene.mrrscene','--project','high-res-project','--smoke','--screenshot-size','1600x1200'],isolated,'high-resolution.log')
        high_root=isolated/'high-res-project';head=json.loads((high_root/'head.json').read_text())
        document=json.loads((high_root/'revisions'/(head['revision']+'.json')).read_text())
        shots=document['authoring']['offlineScene']['screenshots']
        if not any(s['width']==1600 and s['height']==1200 for s in shots):
            raise RuntimeError('Requested high-resolution output was not actually rendered and recorded')
        shutil.copy2(native/'original.png',isolated/'authorized-original.png')
        run([isolated/viewer.name,'--capture','scene.mrrscene','--project','png-project','--smoke',
             '--select-object','0','--apply-png','authorized-original.png','--compare-current','yes'],isolated,'png-import.log')
        imported=json.loads((isolated/'png-project'/'offline-verification.json').read_text())
        if not imported['expectedPixelsAvailable'] or imported['readbackSha256']==source['readbackSha256']:
            raise RuntimeError('Actual PNG import/activation/comparison was not verified')
        def project_document(name):
            folder=isolated/name;head=json.loads((folder/'head.json').read_text())
            return folder,json.loads((folder/'revisions'/(head['revision']+'.json')).read_text())
        folder,document=project_document('png-project')
        bundle=folder/'blobs'/document['files'][document['authoring']['offlineScene']['resourceFile']]['sha256']
        encoded=bundle.read_bytes();length=struct.unpack_from('<Q',encoded,8)[0];manifest=json.loads(encoded[16:16+length])
        if not any(r['kind']=='rgba8' and r['sha256']==source['readbackSha256'] for r in manifest['resources']):
            raise RuntimeError('SDL PNG import changed decoded pixel orientation/color/alpha')
        run([isolated/viewer.name,'--project','png-project','--smoke'],isolated,'png-reopen.log')
        shutil.copytree(folder,isolated/'revision-project')
        original_revision=None
        for marker in (folder/'manual').glob('*.json'):
            old=json.loads((folder/'revisions'/(marker.stem+'.json')).read_text())
            if 'offlineScene' in old['authoring'] and 'resourceFile' not in old['authoring']['offlineScene']:
                original_revision=marker.stem;break
        if original_revision is None:raise RuntimeError('Original saved authoring revision missing')
        run([isolated/viewer.name,'--project','revision-project','--restore-revision',original_revision,'--smoke'],isolated,'revision-restore.log')
        restored_reports=sorted((isolated/'revision-project').glob('offline-verification*.json'),key=lambda p:p.stat().st_mtime_ns)
        if json.loads(restored_reports[-1].read_text())['readbackSha256']!=source['readbackSha256']:
            raise RuntimeError('Saved authoring revision did not restore its exact original rendered pixels')
        positions=[-1.,0.,0.,1.,0.,0.,0.,1.5,0.];normals=[0.,0.,1.]*3;uv=[0.,0.,1.,0.,.5,1.]
        binary=struct.pack('<24f3H',*(positions+normals+uv),0,1,2)
        (isolated/'owned.bin').write_bytes(binary)
        gltf={'asset':{'version':'2.0'},'buffers':[{'uri':'owned.bin','byteLength':len(binary)}],
            'bufferViews':[{'buffer':0,'byteOffset':offset,'byteLength':size} for offset,size in [(0,36),(36,36),(72,24),(96,6)]],
            'accessors':[{'bufferView':i,'componentType':5126 if i<3 else 5123,'count':3,'type':kind} for i,kind in enumerate(['VEC3','VEC3','VEC2','SCALAR'])],
            'meshes':[{'primitives':[{'attributes':{'POSITION':0,'NORMAL':1,'TEXCOORD_0':2},'indices':3}]}]}
        (isolated/'owned.gltf').write_text(json.dumps(gltf))
        run([isolated/viewer.name,'--capture','scene.mrrscene','--project','gltf-project','--smoke',
             '--select-object','0','--apply-gltf','owned.gltf','--compare-current','yes'],isolated,'gltf-import.log')
        imported=json.loads((isolated/'gltf-project'/'offline-verification.json').read_text())
        if not imported['expectedPixelsAvailable'] or imported['readbackSha256']==source['readbackSha256']:
            raise RuntimeError('Actual glTF import/activation/comparison was not verified')
        gltf['buffers'][0]['uri']='../owned.bin';(isolated/'escaping.gltf').write_text(json.dumps(gltf))
        with (evidence/'rejected-import.log').open('x',encoding='utf-8') as log:
            rejected=subprocess.run([str(isolated/viewer.name),'--capture','scene.mrrscene','--project','rejected-project','--smoke',
                                    '--select-object','0','--apply-gltf','escaping.gltf'],cwd=isolated,stdout=log,stderr=subprocess.STDOUT,timeout=180)
        if rejected.returncode==0:raise RuntimeError('Escaping glTF buffer path was not rejected')
        if hashlib.sha256((isolated/'scene.mrrscene').read_bytes()).hexdigest()!=hashlib.sha256(source_capture.read_bytes()).hexdigest():
            raise RuntimeError('Asset import modified the original capture')
    result={'status':'passed','system':system,'source':str(native),'initialViewerFiles':initial,
            'nativeChildExitedBeforeViewer':True,'noRomBiosStateOrNativeDllCopied':True,
            'readback':report,'pngDecodedPixelsByteIdentical':True,'sourceFileSha256':hashlib.sha256(source_capture.read_bytes()).hexdigest()}
    (evidence/'result.private.json').write_text(json.dumps(result,indent=2))
    print('Fresh-process offline capture passed:',system)
except Exception as error:
    (evidence/'failed.private.json').write_text(json.dumps({'status':'failed','error':str(error)},indent=2))
    raise

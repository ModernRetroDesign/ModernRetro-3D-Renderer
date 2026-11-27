#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Owned renderer regression workflows. Retains each run; no emulator or private media.
AVI/PNG checks below are independent stdlib readers for the exact output subset.
"""
import argparse,array,binascii,json,os,struct,subprocess,time,zlib,hashlib
from fractions import Fraction
from pathlib import Path

def need(value,why):
    if not value:raise RuntimeError(why)

def chunks(data,begin,end):
    p=begin
    while p+8<=end:
        tag=data[p:p+4];size=struct.unpack_from('<I',data,p+4)[0];finish=p+8+size
        need(finish<=end,'Container chunk exceeds its parent')
        yield tag,p,p+8,finish
        p=finish+(size&1)
    need(p==end,'Container padding or trailing bytes differ')

def png_rgb(path):
    data=path.read_bytes();need(len(data)<16*1024*1024 and data[:8]==b'\x89PNG\r\n\x1a\n','Expected bounded owned PNG')
    p=8;compressed=bytearray();size=None
    while p<len(data):
        count=struct.unpack_from('>I',data,p)[0];tag=data[p+4:p+8];body=data[p+8:p+8+count]
        need(p+12+count<=len(data) and binascii.crc32(tag+body)&0xffffffff==struct.unpack_from('>I',data,p+8+count)[0],'PNG integrity mismatch')
        if tag==b'IHDR':
            w,h,depth,color,compression,filtering,interlace=struct.unpack('>IIBBBBB',body)
            need(depth==8 and color==6 and compression==filtering==interlace==0 and 0<w<=4096 and 0<h<=4096,'Owned PNG output subset differs');size=(w,h)
        if tag==b'IDAT':compressed.extend(body)
        p+=12+count
    need(size is not None,'PNG header absent');w,h=size;raw=zlib.decompress(compressed);need(len(raw)==h*(w*4+1),'PNG decoded length differs')
    result=bytearray(w*h*3)
    for y in range(h):
        start=y*(w*4+1);need(raw[start]==0,'Owned PNG uses an unqualified filter');row=raw[start+1:start+1+w*4]
        need(all(a==255 for a in row[3::4]),'Opaque output policy differs')
        for c in range(3):result[y*w*3+c:(y+1)*w*3:3]=row[c::4]
    return w,h,bytes(result)

def avi(path):
    data=path.read_bytes();need(len(data)<=128*1024*1024 and data[:4]==b'RIFF' and data[8:12]==b'AVI ','Expected bounded real AVI')
    need(struct.unpack_from('<I',data,4)[0]+8==len(data),'AVI final size differs')
    need(b'MRR_PRIVATE_RECORDING' in data[:65536],'Recording privacy marker absent')
    streams=[];video=[];audio=bytearray();index=[];positions=[];main=None
    for tag,offset,start,end in chunks(data,12,len(data)):
        if tag==b'LIST' and data[start:start+4]==b'hdrl':
            for sub,_,first,last in chunks(data,start+4,end):
                if sub==b'avih':main=data[first:last]
                if sub==b'LIST' and data[first:first+4]==b'strl':
                    fields={s:data[a:b] for s,_,a,b in chunks(data,first+4,last)};streams.append(fields)
        elif tag==b'LIST' and data[start:start+4]==b'movi':
            for kind,position,first,last in chunks(data,start+4,end):
                body=data[first:last];positions.append((kind,position-start,len(body)))
                if kind==b'00db':video.append(body)
                elif kind==b'01wb':audio.extend(body)
                else:raise RuntimeError('Unexpected recorded media chunk')
        elif tag==b'idx1':
            need((end-start)%16==0,'AVI index length');index=[struct.unpack_from('<4sIII',data,n) for n in range(start,end,16)]
    need(main is not None and streams and len(index)==len(positions),'AVI required headers/index absent')
    need([(e[0],e[2],e[3]) for e in index]==positions,'AVI index does not address actual chunks')
    vh=streams[0][b'strh'];vf=streams[0][b'strf'];need(vh[:4]==b'vids','Video stream absent')
    w,h=struct.unpack_from('<ii',vf,4);need(0<w<=1920 and 0<h<=1080 and struct.unpack_from('<H',vf,14)[0]==24 and struct.unpack_from('<I',vf,16)[0]==0,'Expected uncompressed BGR24')
    scale,rate=struct.unpack_from('<II',vh,20);fps=Fraction(rate,scale);need(fps in (30,60),'Video clock differs')
    need(struct.unpack_from('<I',main,16)[0]==len(video)==struct.unpack_from('<I',vh,32)[0],'Actual video frame count differs from headers')
    pitch=(w*3+3)&~3;rgb=[]
    for frame in video:
        need(len(frame)==pitch*h,'Video frame byte count');image=bytearray(w*h*3)
        for y in range(h):
            row=frame[(h-1-y)*pitch:(h-1-y)*pitch+w*3]
            for c in range(3):image[y*w*3+c:(y+1)*w*3:3]=row[2-c::3]
        rgb.append(bytes(image))
    pcm=array.array('h');pcm.frombytes(audio)
    if len(streams)==2:
        ah=streams[1][b'strh'];af=streams[1][b'strf'];need(ah[:4]==b'auds' and struct.unpack_from('<HHI',af,0)==(1,2,48000),'PCM format differs')
        need(struct.unpack_from('<I',ah,32)[0]*4==len(audio),'Actual PCM extent differs from its header')
        ascale,arate=struct.unpack_from('<II',ah,20);need(Fraction(arate,ascale)==48000,'PCM clock differs')
        need(Fraction(len(pcm)//2,48000)==Fraction(len(rgb),fps),'Decoded track extents differ')
    else:need(len(streams)==1 and not audio,'Unexpected audio stream')
    return w,h,fps,rgb,pcm

def main():
    parser=argparse.ArgumentParser(description=__doc__);parser.add_argument('--viewer',type=Path,required=True);parser.add_argument('--work',type=Path,required=True)
    parser.add_argument('--mode',choices=['cache','crt','recording','recording_hdr','hdr','photo'],required=True);args=parser.parse_args()
    root=args.work.resolve()/('q-'+args.mode+'-'+str(time.time_ns()));root.mkdir(parents=True,exist_ok=False)
    env=dict(os.environ);env['SDL_AUDIO_DRIVER']='dummy';env['VK_LAYER_VALIDATE_SYNC']='1';env['VK_LOADER_LAYERS_DISABLE']='~implicit~';env.pop('VK_LAYER_ENABLES',None)
    def run(name,*command):
        with (root/(name+'.log')).open('x',encoding='utf-8') as log:code=subprocess.call([str(args.viewer.resolve()),*map(str,command)],env=env,stdout=log,stderr=subprocess.STDOUT)
        need(code==0,'Renderer child failed; retained '+str(root/(name+'.log')))
    result={'format':'mrr-private-renderer-m28-regression','version':1,'mode':args.mode,'evidence':str(root)}
    if args.mode=='photo':
        original=root/'owned';run('owned','--qualify',original,'--display-output','sdr')
        immutable=hashlib.sha256((original/'owned-3d.mrrscene').read_bytes()).hexdigest()
        def saved_state():
            project=original/'project';head=json.loads((project/'head.json').read_text())
            return json.loads((project/'revisions'/(head['revision']+'.json')).read_text())['authoring']['offlineScene']
        bookmark_index=len(saved_state()['bookmarks'])
        run('photo','--project',original/'project','--photo-mode','yes','--photo-move','orbit-left','--photo-move','pan-up','--photo-move','zoom-in','--photo-move','roll-right',
            '--photo-save-viewpoint','Owned photo view','--screenshot-size','1600x1200','--screenshot-folder',root/'photos','--render-frames','65','--record-offline',root/'offline.avi','--recording-seconds','1','--display-output','sdr')
        w,h,_,frames,pcm=avi(root/'offline.avi');need(frames and not pcm,'Offline capture invented/missed audio or video')
        recording=json.loads((root/'offline.avi.session.json').read_text())
        need(recording['maximumSeconds']==1 and len(frames)<=30 and recording['frames']==len(frames),
             'Explicit offline recording duration bound was not applied')
        # The renderer returns to the capture viewport after its actual high-resolution photo.
        result.update(recordedWidth=w,recordedHeight=h,recordedFrames=len(frames),audio='disabled for static capture')
        need(len(saved_state()['bookmarks'])==bookmark_index+1,'Named viewpoint did not persist')
        run('restore','--project',original/'project','--photo-mode','yes','--photo-restore-viewpoint',bookmark_index,'--photo-export-viewpoint',root/'viewpoint.json','--smoke','--display-output','sdr')
        run('delete','--project',original/'project','--photo-delete-viewpoint',bookmark_index,'--smoke','--display-output','sdr')
        need(len(saved_state()['bookmarks'])==bookmark_index,'Viewpoint deletion did not persist')
        viewpoint=json.loads((root/'viewpoint.json').read_text());need(viewpoint['format']=='mrr-private-photo-bookmark' and viewpoint['name']=='Owned photo view','Named viewpoint export absent')
        photos=list((root/'photos').glob('*.png'));need(photos,'Actual photo output absent');pw,ph,_=png_rgb(photos[0]);need((pw,ph)==(1600,1200),'High-resolution geometry photo dimensions differ')
        need(hashlib.sha256((original/'owned-3d.mrrscene').read_bytes()).hexdigest()==immutable,'Photo actions changed the immutable source capture')
    else:
        flag={'cache':'cache','crt':'display','recording':'recording','recording_hdr':'recording','hdr':'output'}[args.mode]
        output=root/'first.json';command=['--renderer-'+flag+'-probe',output,root/'c','--validation','--display-output','scrgb' if args.mode in ['hdr','recording_hdr'] else 'sdr']
        run('first',*command);first=json.loads(output.read_text())
        if args.mode=='cache':
            warm=root/'warm.json';run('warm','--renderer-cache-probe',warm,root/'c','--validation','--display-output','sdr');second=json.loads(warm.read_text())
            need(first['notes']['project pipeline cache']['saved'] and second['notes']['project pipeline cache']['acceptedByCreatePipelineCache'],'Real project cache did not survive restart')
            need(first['notes']['controlled original fixture']['pixelSha256']==second['notes']['controlled original fixture']['pixelSha256'],'Cache restart pixels differ');result['exactPixels']=True
        elif args.mode=='crt':need(first['notes']['CRT fixture']['neutralExact'] and first['notes']['CRT fixture']['staticStable'],'CRT fixture did not qualify')
        elif args.mode=='hdr':
            result['activeHDR']=first['notes']['display output']['activeHDR'];result['physicalHDRTesting']='unverified'
            need(first['notes']['display output qualification']['staticCRT'],'Output/CRT fixture did not qualify')
            need(len(first['notes']['display output qualification']['resizes'])==3,'Actual output resize cases absent')
            sdr=root/'sdr.json';run('sdr','--renderer-output-probe',sdr,root/'sdr-c','--validation','--display-output','sdr')
            second=json.loads(sdr.read_text());need(not second['notes']['display output']['activeHDR'],'Explicit SDR restart remained HDR')
            result['returnedToSDROnRestart']=True
        else:
            result['activeHDR']=first['notes']['display output']['activeHDR']
            w,h,reference=png_rgb(root/'first-reference.png');rows=[]
            for case in first['notes']['recording GPU fixture']['cases']:
                aw,ah,fps,frames,pcm=avi(root/case['file']);need((aw,ah)==(w,h) and len(frames)==case['frames'],'Independent media dimensions/count differ')
                need(case['sourceEvents']==(1 if case['animated'] else 0),'Owned audiovisual source event count differs')
                session=json.loads((root/(case['file']+'.session.json')).read_text())
                offset=session['timelineOffsetSeconds']
                need(offset==float(Fraction(session['omittedLeadingVideoIntervals'],fps)) and
                     0<=session['firstVideoSourceActiveSeconds']-offset<1/float(fps),
                     'Recording source origin differs from its first observed video interval')
                differences=[n for n,frame in enumerate(frames) if frame!=reference]
                if not case['animated']:need(not differences,'Editor leaked or unchanged static pixels differ')
                else:need(differences and differences==list(range(differences[0],len(frames))),'Animated fixture source transition differs')
                left,right=pcm[0::2],pcm[1::2];need(left==right and 6500<max(left)<6600,'Actual mixed PCM differs')
                marker=None
                if differences:
                    crosses=[n for n in range(1,len(left)) if left[n-1]<=0<left[n]]
                    marker=next(crosses[n]/48000 for n in range(1,len(crosses)-3) if all(35<crosses[k+1]-crosses[k]<70 for k in range(n,n+3)))
                    # Check the source clock independently of the video match;
                    # a recorder must not shift PCM to manufacture alignment.
                    source_marker=case['expectedAudioMarkerHostSeconds']-(case['resumeHostSeconds']-case['pauseHostSeconds'])-offset
                    need(case['audioDiscontinuities']==0 and abs(marker-source_marker)<=800/48000,'Decoded audio marker differs from its continuous source clock')
                    need(abs(marker-float(Fraction(differences[0],fps)))<=1/30+800/48000,'Original A/V markers exceed one video frame plus one source PCM block')
                if case.get('paused'):need(case['pauses']==1,'Actual GPU recording did not pause/resume')
                rows.append({'frames':len(frames),'PCMFrames':len(left),'audioMarker':marker,'firstDifferentVideo':differences[0] if differences else None,'paused':case.get('paused',False)})
            need(any(row['paused'] for row in rows),'GPU pause/resume movie was not independently decoded')
            result['independentDecode']=rows
    result['status']='passed';(root/'result.private.json').write_text(json.dumps(result,indent=2)+'\n');print(json.dumps(result))

if __name__=='__main__':main()

# SPDX-License-Identifier: MIT
"""Deterministic original Enhanced 2D artwork and bitmap font; no game assets."""
import argparse,json,pathlib,struct,zlib
PATTERNS={
'A':['01110','10001','10001','11111','10001','10001','10001'],
'B':['11110','10001','10001','11110','10001','10001','11110'],
'C':['01111','10000','10000','10000','10000','10000','01111'],
'D':['11110','10001','10001','10001','10001','10001','11110'],
'E':['11111','10000','10000','11110','10000','10000','11111'],
'F':['11111','10000','10000','11110','10000','10000','10000'],
'G':['01111','10000','10000','10111','10001','10001','01111'],
'H':['10001','10001','10001','11111','10001','10001','10001'],
'I':['11111','00100','00100','00100','00100','00100','11111'],
'J':['00111','00010','00010','00010','10010','10010','01100'],
'K':['10001','10010','10100','11000','10100','10010','10001'],
'L':['10000','10000','10000','10000','10000','10000','11111'],
'M':['10001','11011','10101','10101','10001','10001','10001'],
'N':['10001','11001','11001','10101','10011','10011','10001'],
'O':['01110','10001','10001','10001','10001','10001','01110'],
'P':['11110','10001','10001','11110','10000','10000','10000'],
'Q':['01110','10001','10001','10001','10101','10010','01101'],
'R':['11110','10001','10001','11110','10100','10010','10001'],
'S':['01111','10000','10000','01110','00001','00001','11110'],
'T':['11111','00100','00100','00100','00100','00100','00100'],
'U':['10001','10001','10001','10001','10001','10001','01110'],
'V':['10001','10001','10001','10001','10001','01010','00100'],
'W':['10001','10001','10001','10101','10101','10101','01010'],
'X':['10001','10001','01010','00100','01010','10001','10001'],
'Y':['10001','10001','01010','00100','00100','00100','00100'],
'Z':['11111','00001','00010','00100','01000','10000','11111'],
'0':['01110','10001','10011','10101','11001','10001','01110'],
'1':['00100','01100','00100','00100','00100','00100','01110'],
'2':['01110','10001','00001','00010','00100','01000','11111'],
'3':['11110','00001','00001','01110','00001','00001','11110'],
'4':['00010','00110','01010','10010','11111','00010','00010'],
'5':['11111','10000','10000','11110','00001','00001','11110'],
'6':['01110','10000','10000','11110','10001','10001','01110'],
'7':['11111','00001','00010','00100','01000','01000','01000'],
'8':['01110','10001','10001','01110','10001','10001','01110'],
'9':['01110','10001','10001','01111','00001','00001','01110'],
' ':['00000']*7,'.':['00000']*5+['00100','00100'],',':['00000']*5+['00100','01000'],
':':['00000','00100','00100','00000','00100','00100','00000'],
'!':['00100']*5+['00000','00100'],'?':['01110','10001','00001','00010','00100','00000','00100'],
'-':['00000']*3+['11111']+['00000']*3,'+':['00000','00100','00100','11111','00100','00100','00000'],
'/':['00001','00001','00010','00100','01000','10000','10000'],
'(':['00010','00100','01000','01000','01000','00100','00010'],')':['01000','00100','00010','00010','00010','00100','01000'],
'[':['01110','01000','01000','01000','01000','01000','01110'],']':['01110','00010','00010','00010','00010','00010','01110'],
'=':['00000','00000','11111','00000','11111','00000','00000'],
'>':['10000','01000','00100','00010','00100','01000','10000'],
'<':['00001','00010','00100','01000','00100','00010','00001'],
"'":['00100','00100','00000','00000','00000','00000','00000'],
'_':['00000']*6+['11111'],'\ufffd':['11111','10001','10101','10101','10101','10001','11111'],
'\u03c0':['00000','11111','01010','01010','01010','01010','11011'],
'\u2192':['00000','00100','00010','11111','00010','00100','00000'],
}
class Image:
 def __init__(self,w,h):self.w=w;self.h=h;self.p=bytearray(w*h*4)
 def rect(self,x,y,w,h,c):
  for yy in range(max(0,y),min(self.h,y+h)):
   for xx in range(max(0,x),min(self.w,x+w)):
    n=(yy*self.w+xx)*4;self.p[n:n+4]=bytes(c)
 def png(self,p):
  p.with_suffix('.rgba').write_bytes(self.p)
  def chunk(k,v):return struct.pack('>I',len(v))+k+v+struct.pack('>I',zlib.crc32(k+v)&0xffffffff)
  raw=b''.join(b'\0'+self.p[y*self.w*4:(y+1)*self.w*4] for y in range(self.h))
  p.write_bytes(b'\x89PNG\r\n\x1a\n'+chunk(b'IHDR',struct.pack('>IIBBBBB',self.w,self.h,8,6,0,0,0))+chunk(b'IDAT',zlib.compress(raw,9))+chunk(b'IEND',b''))
def write(path,value):path.write_text(json.dumps(value,indent=2)+'\n',encoding='utf-8')
def fonts(root):
 for name,chars in [('font-hd',sorted(k for k in PATTERNS if k not in ('\u03c0','\u2192'))+[chr(c) for c in range(97,123)]),('font-symbols',['\u03c0','\u2192','\ufffd'])]:
  image=Image(512,256);frames=[];glyphs=[]
  for i,c in enumerate(chars):
   x=(i%16)*32;y=(i//16)*36;frames.append(dict(x=x,y=y,width=24,height=32))
   for row,bits in enumerate(PATTERNS.get(c.upper(),PATTERNS[c] if c in PATTERNS else PATTERNS['\ufffd'])):
    for col,bit in enumerate(bits):
     if bit=='1':image.rect(x+col*4,y+row*4,4,4,(255,255,255,255))
   glyphs.append(dict(codepoint=ord(c),frame=i,advance=6,size=[6,8]))
  image.png(root/(name+'.png'));write(root/(name+'.json'),dict(version=2,texture=name+'.rgba',width=image.w,height=image.h,frames=frames,actors={},font=dict(lineHeight=9,missingGlyph=65533,glyphs=glyphs,kerning=[[65,86,-1],[84,65,-.5]] if name=='font-hd' else [])))
def sprites(root):
 rects=[(0,0,32,32),(40,0,64,64),(112,0,96,96),(216,0,128,128),(352,0,256,256),(616,0,137,91),(0,272,128,192),(136,272,144,192),(288,272,256,192),(552,272,192,96),(0,480,384,320),(392,480,384,320)]
 image=Image(1024,832);frames=[]
 for i,(x,y,w,h) in enumerate(rects):
  frames.append(dict(x=x,y=y,width=w,height=h))
  if i<6:
   image.rect(x+w//4,y+h//5,w//2,h*3//5,(35,185,225,255));image.rect(x+w//3,y+h//4,w//3,h//6,(255,205,75,255));image.rect(x+w//4,y+h-3,w//2,2,(255,255,255,255))
  elif i<10:
   feetx={6:64,7:72,8:76,9:96}[i];feety={6:184,7:184,8:184,9:88}[i]
   image.rect(x+feetx-22,y+max(4,feety-132),44,min(128,feety-4),(25,165,220,255));image.rect(x+feetx-20,y+max(4,feety-130),40,38,(250,200,90,255));image.rect(x+feetx-24,y+feety-8,20,8,(255,255,255,255));image.rect(x+feetx+4,y+feety-8,20,8,(255,255,255,255))
   if i==8:image.rect(x+feetx+20,y+feety-90,w-feetx-26,10,(255,225,70,255))
  else:
   image.rect(x+48,y+40,w-96,h-48,(160,45,155,255));image.rect(x+76,y+60,w-152,54,(255,150,50,255));image.rect(x+112,y+80,24,24,(20,20,35,255));image.rect(x+w-136,y+80,24,24,(20,20,35,255));image.rect(x+64,y+h-16,w-128,8,(255,255,255,255))
   if i==11:image.rect(x+12,y+130,w-24,16,(255,235,65,255))
 def clip(indices,loop=True):
  track=dict(frames=[dict(index=i,ms=120) for i in indices])
  return dict(loop=loop,directions=[track,dict(mirrorFrom=0),track,track])
 def sizing(visual,pivot=None):
  d=dict(sourceSize=[32,32],logicalSize=[32,32],visualSize=visual,unitsPerLogical=.0625,overflow=True)
  if pivot:d['pixelPivot']=pivot
  else:d['anchor']='bottom-center'
  return d
 actors={}
 for i in range(6):actors['scale-'+str(i)]=dict(size=[2,2],sizing=sizing([32,32]),defaultClip='idle',clips={k:clip([i]) for k in ('idle','walk','jump','fall','attack','hurt','death')})
 actors['hero']=dict(size=[2,2],sizing=sizing([48,72],[64,184]),frameSizing=[dict(frame=7,sizing=sizing([56,72],[72,184])),dict(frame=8,sizing=sizing([112,80],[76,184])),dict(frame=9,sizing=sizing([96,48],[96,88]))],defaultClip='idle',clips=dict(idle=clip([6]),walk=clip([6,7]),jump=clip([7]),fall=clip([7]),attack=clip([8],False),hurt=clip([6],False),death=clip([9],False)))
 actors['boss']=dict(size=[2,2],sizing=sizing([192,160],[192,312]),defaultClip='idle',clips=dict(idle=clip([10]),walk=clip([10,11]),attack=clip([11,10],False),hurt=clip([11],False),death=clip([10],False)))
 image.png(root/'oversized.png');write(root/'oversized.json',dict(version=2,texture='oversized.rgba',width=image.w,height=image.h,frames=frames,actors=actors))
 panel=Image(96,32)
 for i,color in enumerate(((20,34,65,255),(35,180,220,255),(250,210,80,255))):
  panel.rect(i*32,0,32,32,color);panel.rect(i*32+4,4,24,24,(8,13,30,255));panel.rect(i*32+8,8,16,16,color)
 panel.rect(72,9,4,4,(8,13,30,255));panel.rect(84,9,4,4,(8,13,30,255));panel.rect(74,20,12,3,(8,13,30,255))
 panel.png(root/'panels.png');write(root/'panels.json',dict(version=2,texture='panels.rgba',width=96,height=32,frames=[dict(x=i*32,y=0,width=32,height=32) for i in range(3)],actors={}))
 portrait=Image(128,128)
 for y in range(128):
  for x in range(128):
   src=((y//4)*96+64+x//4)*4;dst=(y*128+x)*4;portrait.p[dst:dst+4]=panel.p[src:src+4]
 portrait.png(root/'portrait.png')
def chr_file(path):
 data=bytearray(8192)
 for c,pattern in PATTERNS.items():
  if ord(c)>=256:continue
  for y,row in enumerate(pattern):data[ord(c)*16+y]=int(row,2)<<2
 # Original world tiles and sixteen distinct hardware components per actor.
 for y in range(8):data[16+y]=255;data[32+y]=0xaa if y%2 else 0x55
 for y,value in enumerate((0x7e,0x81,0xa5,0x81,0x99,0x81,0x7e,0)):data[48+y]=value
 for tile in range(32):
  for y in range(8):
   data[4096+tile*16+y]=0xff if y in (0,7) else (0x81|((tile*7+y*13)&0x7e));data[4096+tile*16+8+y]=0 if tile<16 else 0x7e
 path.parent.mkdir(parents=True,exist_ok=True);path.write_bytes(data)
def main():
 p=argparse.ArgumentParser();p.add_argument('--out',type=pathlib.Path,required=True);p.add_argument('--native-chr',type=pathlib.Path);a=p.parse_args();a.out.mkdir(parents=True,exist_ok=True)
 fonts(a.out);sprites(a.out)
 if a.native_chr:chr_file(a.native_chr)
 print('Generated original sprite, panel and two font atlases; optional original NES CHR')
if __name__=='__main__':main()

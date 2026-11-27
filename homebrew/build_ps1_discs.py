# SPDX-License-Identifier: MIT
"""Author two original Mode-2/Form-1 ISO9660 discs with the pinned build tools.

No commercial sectors, logos, BIOS or emulator code are copied or modified.
Sector layout: ECMA-168 C.2.1; ISO9660 records: ECMA-119. Parity is standard
GF(256) arithmetic (polynomial 0x11d); EDC polynomial 0xd8018001.
"""
import argparse,hashlib,json,struct,subprocess
from pathlib import Path

def both16(v):return struct.pack('<H',v)+struct.pack('>H',v)
def both32(v):return struct.pack('<I',v)+struct.pack('>I',v)
def record(name,extent,size,flags=0):
    n=33+len(name);n+=n%2
    b=bytearray(n);b[0]=n;b[2:10]=both32(extent);b[10:18]=both32(size)
    b[18:25]=bytes([126,1,1,0,0,0,0]);b[25]=flags;b[28:32]=both16(1);b[32]=len(name);b[33:33+len(name)]=name
    return bytes(b)

GF_DOUBLE=[((i<<1)^(0x11d if i&128 else 0))&255 for i in range(256)]
GF_DIVIDE3=[0]*256
for i in range(256):GF_DIVIDE3[i^GF_DOUBLE[i]]=i
EDC=[]
for i in range(256):
    value=i
    for _ in range(8):value=(value>>1)^(0xd8018001 if value&1 else 0)
    EDC.append(value)
def parity(source,majors,minors,major_step,minor_step):
    out=bytearray(majors*2)
    for major in range(majors):
        index=(major//2)*major_step+major%2;a=b=0
        for _ in range(minors):
            value=source[index];index=(index+minor_step)%len(source)
            a=GF_DOUBLE[a^value];b^=value
        first=GF_DIVIDE3[GF_DOUBLE[a]^b];out[major]=first;out[major+majors]=first^b
    return out
def sector(data,lba):
    assert len(data)==2048
    b=bytearray(2352);b[1:11]=bytes([255])*10
    address=lba+150;values=[address//4500,address//75%60,address%75]
    b[12:16]=bytes([(v//10)*16+v%10 for v in values]+[2])
    b[16:24]=bytes([0,0,8,0])*2;b[24:2072]=data
    value=0
    for byte in b[16:2072]:value=(value>>8)^EDC[(value^byte)&255]
    struct.pack_into('<I',b,2072,value)
    address_bytes=b[12:16];b[12:16]=bytes(4)
    b[2076:2248]=parity(b[12:2076],86,24,2,86)
    b[2248:2352]=parity(b[12:2248],52,43,86,88)
    b[12:16]=address_bytes
    return b
def iso(executable,disc):
    volume=bytearray(256*2048)
    def put(lba,data):volume[lba*2048:lba*2048+len(data)]=data
    cnf=b'BOOT = cdrom:\\PSX.EXE;1\r\nTCB = 4\r\nEVENT = 10\r\nSTACK = 801fff00\r\n'
    assert 32+(len(executable)+2047)//2048<200
    root=record(bytes([0]),20,2048,2)+record(bytes([1]),20,2048,2)+record(b'SYSTEM.CNF;1',21,len(cnf))+record(b'PSX.EXE;1',32,len(executable))+record(b'MARKER.BIN;1',200,2048)
    put(20,root);put(21,cnf);put(32,executable)
    put(200,struct.pack('<III',0x4436324d,disc,disc^0x26f00d55)+b'Original M26 disc continuation content')
    pvd=bytearray(b' '*2048);pvd[0:8]=b'\x01CD001\x01\0';pvd[8:40]=b'PLAYSTATION'.ljust(32);pvd[40:72]=(f'MRR26_ORIGINAL_DISC_{disc}'.encode()).ljust(32)
    pvd[72:80]=bytes(8);pvd[80:88]=both32(256);pvd[88:120]=bytes(32);pvd[120:124]=both16(1);pvd[124:128]=both16(1)
    pvd[128:132]=both16(2048);pvd[132:140]=both32(10);struct.pack_into('<IIII',pvd,140,18,0,0,0);pvd[148:152]=struct.pack('>I',19)
    pvd[156:190]=record(bytes([0]),20,2048,2)
    for at in (813,830,847,864):pvd[at:at+17]=b'2026010100000000\0'
    pvd[881:883]=bytes([1,0]);pvd[883:]=bytes(2048-883);pvd[1024:1032]=b'CD-XA001'
    put(16,pvd);put(17,b'\xffCD001\x01'+bytes(2041));put(18,b'\x01\0'+struct.pack('<IH',20,1)+bytes(2));put(19,b'\x01\0'+struct.pack('>IH',20,1)+bytes(2))
    return volume

def main():
    p=argparse.ArgumentParser()
    for key in ('zig','objcopy','lld','out'):p.add_argument('--'+key,type=Path,required=True)
    a=p.parse_args();assert subprocess.check_output([str(a.zig),'version'],text=True).strip()=='0.14.1'
    src=Path(__file__).parent;a.out.mkdir(parents=True,exist_ok=True);objects=[]
    for source in (src/'ps1-demo/start.S',src/'ps1-disc/disc.c'):
        target=a.out/(source.name+'.o')
        subprocess.run([str(a.zig),'cc','-target','mipsel-freestanding-none','-mcpu=mips1+soft_float+noabicalls','-mabi=32','-msoft-float','-mno-abicalls','-fno-pic','-G0','-mno-check-zero-division','-ffreestanding','-fno-builtin','-fno-stack-protector','-O2','-c',str(source),'-o',str(target)],check=True);objects.append(target)
    elf=a.out/'disc.elf';subprocess.run([str(a.lld),'-m','elf32ltsmip','-T',str(src/'ps1-demo/executable.ld'),'-o',str(elf),*map(str,objects)],check=True)
    binary=a.out/'disc-code.bin';subprocess.run([str(a.objcopy),'-O','binary',str(elf),str(binary)],check=True)
    data=binary.read_bytes();data+=bytes(-len(data)%2048);header=bytearray(2048);header[:8]=b'PS-X EXE';struct.pack_into('<IIII',header,0x10,0x80010000,0,0x80010000,len(data))
    header[0x4c:0x55]=b'MRR26DISC';executable=header+data;(a.out/'OriginalDiscProgress.exe').write_bytes(executable)
    hashes={}
    for disc in (1,2):
        volume=iso(executable,disc);path=a.out/f'original-disc-{disc}.bin'
        with path.open('wb') as f:
            for lba in range(256):f.write(sector(volume[lba*2048:(lba+1)*2048],lba))
        cue=a.out/f'original-disc-{disc}.cue';cue.write_text(f'FILE "{path.name}" BINARY\n  TRACK 01 MODE2/2352\n    INDEX 01 00:00:00\n',encoding='ascii')
        hashes[path.name]=hashlib.sha256(path.read_bytes()).hexdigest();hashes[cue.name]=hashlib.sha256(cue.read_bytes()).hexdigest()
    print(json.dumps(dict(format='mrr-original-disc-build',version=1,executableSha256=hashlib.sha256(executable).hexdigest(),files=hashes)))
if __name__=='__main__':main()

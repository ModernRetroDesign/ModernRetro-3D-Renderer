"""Original bare-metal PS-X EXE, built with pinned Zig 0.14.1/LLVM tools."""
import argparse
import hashlib
import struct
import subprocess
from pathlib import Path

p = argparse.ArgumentParser()
for name in ('zig', 'objcopy', 'lld', 'out'):
    p.add_argument('--'+name, required=True, type=Path)
p.add_argument('--digest')
a = p.parse_args()
if subprocess.check_output([str(a.zig), 'version'], text=True).strip() != '0.14.1':
    raise SystemExit('Use pinned Zig 0.14.1')
src = Path(__file__).parent/'ps1-demo'
a.out.mkdir(parents=True, exist_ok=True)
objects=[]
for name in ('start.S', 'demo.c'):
    obj=a.out/(name+'.o')
    subprocess.run([str(a.zig),'cc','-target','mipsel-freestanding-none',
        '-mcpu=mips1+soft_float+noabicalls','-mabi=32','-msoft-float','-mno-abicalls',
        '-fno-pic','-G0','-mno-check-zero-division','-ffreestanding','-fno-builtin','-fno-stack-protector',
        '-O2','-c',str(src/name),'-o',str(obj)],check=True)
    objects.append(obj)
elf=a.out/'demo.elf'
subprocess.run([str(a.lld),'-m','elf32ltsmip','-T',str(src/'executable.ld'),
    '-Map='+str(a.out/'demo.map'),'-o',str(elf),*map(str,objects)],check=True)
symbols=subprocess.check_output([str(a.objcopy.with_name('llvm-nm.exe')),'-n',str(elf)],text=True)
(a.out/'demo.sym').write_text(symbols,encoding='utf-8')
values={s[2]:int(s[0],16) for line in symbols.splitlines() if len(s:=line.split())==3}
if values.get('_start')!=0x80010000 or values.get('__bss_end',0xffffffff)>0x80100000:
    raise SystemExit('Entry or BSS bounds invalid')
raw=a.out/'demo.bin'
subprocess.run([str(a.objcopy),'-O','binary',str(elf),str(raw)],check=True)
payload=raw.read_bytes()
payload+=bytes(-len(payload)%2048)
header=bytearray(2048)
header[:8]=b'PS-X EXE'
struct.pack_into('<IIII',header,0x10,0x80010000,0,0x80010000,len(payload))
header[0x4c:0x56]=b'MRRPS1DEMO'
image=header+payload
digest=hashlib.sha256(image).hexdigest()
if a.digest and digest!=a.digest:
    raise SystemExit('Executable SHA-256 differs: '+digest)
path=a.out/'ModernRetro3dRendererPS1Demo.exe'
path.write_bytes(image)
print(str(path)+': '+digest)

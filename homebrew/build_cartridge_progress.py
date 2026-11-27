# SPDX-License-Identifier: MIT
"""Build only original progress programs, using existing pinned local tools."""
import argparse
import hashlib
import json
from pathlib import Path
import subprocess

p=argparse.ArgumentParser()
p.add_argument('--sdk',type=Path,required=True)
p.add_argument('--llvm',type=Path,required=True)
p.add_argument('--out',type=Path,required=True)
a=p.parse_args();sdk=a.sdk.resolve();llvm=a.llvm.resolve();out=a.out.resolve()
out.mkdir(parents=True,exist_ok=True)
source=Path(__file__).resolve().parent/'cartridge-progress'
def run(*args):
    subprocess.run([str(x) for x in args],cwd=out,check=True)
run(sdk/'ca65.exe','-o','nes.o',source/'nes.s')
run(sdk/'ld65.exe','-C',source.parent/'nes-demo/nrom.cfg','-o','progress.nes','nes.o')
run(sdk/'ca65.exe','-o','snes.o',source/'snes.asm')
run(sdk/'ld65.exe','-C',source.parent/'snes-demo/lorom.cfg','-o','progress.sfc','snes.o')
snes=out/'progress.sfc';data=snes.read_bytes();checksum=sum(data)&65535
snes.write_bytes(data[:0x7fdc]+(checksum^65535).to_bytes(2,'little')+checksum.to_bytes(2,'little')+data[0x7fe0:])
for system,assembler in [('sms','wla-z80.exe'),('md','wla-68000.exe')]:
    run(sdk/assembler,'-o',system+'.o',source/(system+'.asm'))
    (out/(system+'.link')).write_text('[objects]\n'+system+'.o\n',encoding='ascii')
    run(sdk/'wlalink.exe','-S',system+'.link','progress.'+system)
md=out/'progress.md';data=md.read_bytes();checksum=sum(int.from_bytes(data[i:i+2],'big') for i in range(0x200,len(data),2))&65535
md.write_bytes(data[:0x18e]+checksum.to_bytes(2,'big')+data[0x190:])
common=['--target=arm-none-eabi','-mcpu=arm7tdmi','-marm','-ffreestanding','-fno-unwind-tables','-fno-asynchronous-unwind-tables']
run(llvm/'clang.exe',*common,'-c',source/'gba.S','-o','gba-start.o')
for name,size in [('sram',0),('flash64',65536),('flash128',131072)]:
    run(llvm/'clang.exe',*common,'-O2','-Wall','-Wextra','-Werror','-Wno-unused-function',f'-DMRR_FLASH_BYTES={size}','-c',source/'gba.c','-o',name+'.o')
    run(llvm/'ld.lld.exe','-T',source/'gba.ld','-o',name+'.elf','gba-start.o',name+'.o')
    file=out/('progress-'+name+'.gba')
    run(llvm/'llvm-objcopy.exe','-O','binary',name+'.elf',file)
    data=file.read_bytes();check=(-0x19-sum(data[0xa0:0xbd]))&255
    file.write_bytes(data[:0xbd]+bytes([check])+data[0xbe:])
files=[out/'progress.nes',out/'progress.sms',md,snes,*sorted(out.glob('progress-*.gba'))]
report={f.name:hashlib.sha256(f.read_bytes()).hexdigest() for f in files}
(out/'identities.json').write_text(json.dumps(report,indent=2)+'\n',encoding='ascii')
print(json.dumps(report))

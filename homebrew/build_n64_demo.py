"""Reproducible original N64 ROM; Zig 0.14.1's bundled Clang, then LLVM objcopy."""
import argparse
import hashlib
from pathlib import Path
import subprocess

p = argparse.ArgumentParser()
p.add_argument('--zig', required=True, type=Path)
p.add_argument('--objcopy', required=True, type=Path)
p.add_argument('--lld', required=True, type=Path)
p.add_argument('--out', required=True, type=Path)
p.add_argument('--digest', help='Expected SHA-256 for an ordinary packaged build')
p.add_argument('--controllers', action='store_true',help='Separate original four-controller fixture; ordinary fixture bytes stay unchanged')
a = p.parse_args()
if subprocess.check_output([str(a.zig), 'version'], text=True).strip() != '0.14.1':
    raise SystemExit('Use pinned Zig 0.14.1')
src = Path(__file__).parent / 'n64-demo'
a.out.mkdir(parents=True, exist_ok=True)
objects = []
extra=['-DMRR_MULTI_CONTROLLER_FIXTURE=1'] if a.controllers else []
for name in ('start.S', 'demo.c'):
    obj = a.out / (name + '.o')
    subprocess.run([str(a.zig), 'cc', '-target', 'mips-freestanding-none', '-mcpu=mips2+soft_float+noabicalls',
                    '-mabi=32', '-msoft-float', '-mno-abicalls', '-fno-pic', '-G0',
                    '-ffreestanding', '-fno-builtin', '-fno-stack-protector', '-O2',
                    *extra,'-c', str(src / name), '-o', str(obj)], check=True)
    objects.append(obj)
elf = a.out / 'demo.elf'
subprocess.run([str(a.lld), '-m', 'elf32btsmip', '-T', str(src / 'cartridge.ld'),
                '-Map='+str(a.out/'demo.map'), '-o', str(elf), *map(str, objects)], check=True)
symbols = subprocess.check_output([str(a.objcopy.with_name('llvm-nm.exe')), '-n', str(elf)], text=True)
(a.out/'demo.sym').write_text(symbols, encoding='utf-8')
values = {line.split()[2]:int(line.split()[0],16) for line in symbols.splitlines() if len(line.split())==3}
if values.get('_start') != 0x80010000 or values.get('microcode',1)&7 or values.get('__bss_end',0xffffffff)>=0x80020000:
    raise SystemExit('Entry, RSP DMA alignment or memory layout verification failed')
raw = a.out / 'demo.bin'
subprocess.run([str(a.objcopy), '-O', 'binary', str(elf), str(raw)], check=True)
payload = raw.read_bytes()
if len(payload) > 0x1f000:
    raise SystemExit('ROM payload exceeds direct-boot region')
rom = bytearray(0x20000)
rom[:4] = bytes.fromhex('80371240')
rom[0x20:0x20+20] = b'MRR N64 DEMO        '
rom[0x40:0x46] = b'MRRN64'
rom[0x1000:0x1000+len(payload)] = payload
path = a.out / 'ModernRetro3dRendererN64Demo.z64'
digest = hashlib.sha256(rom).hexdigest()
if a.digest and digest != a.digest:
    raise SystemExit(f'ROM SHA-256 differs: {digest}; intentionally regenerate the game profile after source/tool changes')
path.write_bytes(rom)
print(f'{path}: {digest}')


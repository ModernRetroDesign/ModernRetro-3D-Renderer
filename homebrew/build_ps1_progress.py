# SPDX-License-Identifier: MIT
"""Build the separate original card fixture with the existing pinned toolchain."""
import argparse
import hashlib
from pathlib import Path
import struct
import subprocess

p = argparse.ArgumentParser()
for name in ('zig', 'objcopy', 'lld', 'out'):
    p.add_argument('--' + name, type=Path, required=True)
p.add_argument('--card-port', type=int, choices=(0, 1), default=0)
a = p.parse_args()
if subprocess.check_output([str(a.zig), 'version'], text=True).strip() != '0.14.1':
    raise SystemExit('Use pinned Zig 0.14.1')
src = Path(__file__).parent
a.out.mkdir(parents=True, exist_ok=True)
objects = []
for source in (src / 'ps1-demo/start.S', src / 'ps1-progress/progress.c'):
    obj = a.out / (source.name + '.o')
    subprocess.run([str(a.zig), 'cc', '-target', 'mipsel-freestanding-none',
                    '-mcpu=mips1+soft_float+noabicalls', '-mabi=32', '-msoft-float', '-mno-abicalls',
                    '-fno-pic', '-G0', '-mno-check-zero-division', '-ffreestanding', '-fno-builtin',
                    '-fno-stack-protector', '-DMRR_CARD_PORT=' + str(a.card_port),
                    '-O2', '-c', str(source), '-o', str(obj)], check=True)
    objects.append(obj)
elf = a.out / 'progress.elf'
subprocess.run([str(a.lld), '-m', 'elf32ltsmip', '-T', str(src / 'ps1-demo/executable.ld'),
                '-Map=' + str(a.out / 'progress.map'), '-o', str(elf), *map(str, objects)], check=True)
symbols = subprocess.check_output([str(a.objcopy.with_name('llvm-nm.exe')), '-n', str(elf)], text=True)
(a.out / 'progress.sym').write_text(symbols, encoding='utf-8')
values = {s[2]: int(s[0], 16) for line in symbols.splitlines() if len(s := line.split()) == 3}
if values.get('_start') != 0x80010000 or values.get('__bss_end', 0xffffffff) > 0x80100000:
    raise SystemExit('Entry or BSS bounds invalid')
raw = a.out / 'progress.bin'
subprocess.run([str(a.objcopy), '-O', 'binary', str(elf), str(raw)], check=True)
payload = raw.read_bytes()
payload += bytes(-len(payload) % 2048)
header = bytearray(2048)
header[:8] = b'PS-X EXE'
struct.pack_into('<IIII', header, 0x10, 0x80010000, 0, 0x80010000, len(payload))
header[0x4c:0x55] = b'MRR26CARD'
image = header + payload
path = a.out / 'OriginalCardProgress.exe'
path.write_bytes(image)
print(str(path) + ': ' + hashlib.sha256(image).hexdigest())

"""Collect the exact pinned ares N64 renderer's redistributable notices."""
import argparse
from pathlib import Path
import re

p=argparse.ArgumentParser()
p.add_argument('--ares',required=True,type=Path)
p.add_argument('--out',required=True,type=Path)
a=p.parse_args()
tree=a.ares/'ares/n64/vulkan/parallel-rdp'
parts=['ares v148 Nintendo 64 renderer component notices\n\n'+(tree/'LICENSE').read_text(encoding='utf-8')]
seen=set()
for source in sorted(tree.rglob('*')):
    if source.suffix not in ('.h','.hpp','.c','.cpp'):continue
    text=source.read_text(encoding='utf-8',errors='strict')
    for match in re.finditer(r'/\*.*?\*/',text,re.S):
        block=match.group()
        if ('Copyright' not in block and 'copyright' not in block):continue
        if not any(s in block for s in ('Permission is hereby granted','Redistribution and use','SPDX-License-Identifier: Apache-2.0')):continue
        if block in seen:continue
        seen.add(block)
        parts.append(str(source.relative_to(a.ares)).replace('\\','/')+'\n'+block)
apache=Path(__file__).resolve().parent.parent/'third_party/licenses/Apache-2.0.txt'
parts.append('Apache-2.0 full terms for the pinned Khronos headers\n'+apache.read_text(encoding='utf-8'))
a.out.parent.mkdir(parents=True,exist_ok=True)
a.out.write_text('\n\n'.join(parts)+'\n',encoding='utf-8')
print(f'{a.out}: {len(seen)} distinct source notices')

# SPDX-License-Identifier: MIT
"""Verify owned fixture sectors/ISO records before diagnosing native CD failures."""
import argparse,struct
from pathlib import Path
p=argparse.ArgumentParser();p.add_argument('--directory',type=Path,required=True);a=p.parse_args()
double=lambda n:((n<<1)^(0x11d if n&128 else 0))&255
def syndromes(codeword):
    first=second=0
    for value in codeword:first^=value;second=double(second)^value
    return first,second
def verify(raw):
    assert len(raw)==2352 and raw[:12]==b'\0'+bytes([255])*10+b'\0' and raw[15]==2
    assert raw[16:20]==raw[20:24] and not raw[18]&32
    # Bitwise polynomial check, separate from the builder's table recurrence.
    value=0
    for byte in raw[16:2072]:
        value^=byte
        for _ in range(8):value=(value>>1)^(0xd8018001 if value&1 else 0)
    assert value==struct.unpack_from('<I',raw,2072)[0]
    work=bytearray(raw);work[12:16]=bytes(4)
    for x in range(43):
        for w in range(2):assert syndromes([work[12+(y*43+x)*2+w] for y in range(24)]+[work[2076+x*2+w],work[2162+x*2+w]])==(0,0)
    for y in range(26):
        for w in range(2):assert syndromes([work[12+((x*44+y*43)*2+w)%2236] for x in range(43)]+[work[2248+y*2+w],work[2300+y*2+w]])==(0,0)
for disc in (1,2):
    data=(a.directory/f'original-disc-{disc}.bin').read_bytes();assert len(data)==256*2352
    for at in range(0,len(data),2352):verify(data[at:at+2352])
    pvd=data[16*2352+24:17*2352];assert pvd[:7]==b'\x01CD001\x01';assert pvd[128:132]==b'\x00\x08\x08\x00'
    assert struct.unpack_from('<I',pvd,158)[0]==20
    marker=data[200*2352+24:200*2352+36];assert struct.unpack('<III',marker)==(0x4436324d,disc,disc^0x26f00d55)
    for offset in (100,2300):
        damaged=bytearray(data[:2352]);damaged[offset]^=1
        try:verify(damaged)
        except AssertionError:pass
        else:raise AssertionError('Verifier accepted a deliberately damaged original sector')
print('Verified 512 original Mode-2/Form-1 sectors, EDC, P/Q syndromes, boot records and distinct disc markers; damaged sectors rejected.')

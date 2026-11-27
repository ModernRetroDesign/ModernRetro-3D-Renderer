# SPDX-License-Identifier: MIT
"""Measure order-dependent continuity separately from arbitrary track numbering.

Reads explicit private diagnostic exports. The baseline is an analysis-only
reference for the pre-M16 greedy tracker, not an emulator or semantic oracle.
"""
from __future__ import annotations
import argparse
import copy
import hashlib
import json
import math
from pathlib import Path
import struct


def require(ok, message):
    if not ok:
        raise ValueError(message)


def strict_json(raw):
    def pairs(items):
        result={}
        for key,value in items:
            require(key not in result, 'Duplicate evidence key')
            result[key]=value
        return result
    def constant(value):
        raise ValueError('Non-JSON evidence constant: '+value)
    return json.loads(raw, object_pairs_hook=pairs, parse_constant=constant)


def f32(value):
    return struct.unpack('<f', struct.pack('<f', value))[0]


def distance(a, b):
    d = [f32(x-y) for x, y in zip(a, b)]
    square = f32(f32(f32(d[0]*d[0])+f32(d[1]*d[1]))+f32(d[2]*d[2]))
    return f32(math.sqrt(square))


class LegacyTracker:
    """Literal pre-M16 observation-order greedy policy, screen candidates only."""
    def __init__(self):
        self.tracks = []
        self.next = 1

    def update(self, frame, groups):
        used = set()
        added = []
        for group in groups:
            best, matches = 1e30, []
            pos = tuple(map(f32, group['position']))
            for i, track in enumerate(self.tracks):
                if i in used or track['removed']:
                    continue
                dt = f32(frame-track['last'])
                predicted = tuple(f32(p+f32(v*dt)) for p, v in zip(track['position'], track['velocity']))
                cost = distance(predicted, pos)
                if cost > 32:
                    continue
                if track['appearance'] != group['appearance']:
                    cost += 16
                if track['source'] == group['source']:
                    cost *= .9
                if cost < best-1e-5:
                    best, matches = cost, [i]
                elif abs(cost-best) < 1e-5:
                    matches.append(i)
            if len(matches) == 1:
                index = matches[0]
                used.add(index)
                track = self.tracks[index]
                factor = f32(1/f32(frame-track['last']))
                track['velocity'] = tuple(f32(f32(p-q)*factor) for p, q in zip(pos, track['position']))
                track.update(source=group['source'], appearance=group['appearance'], position=pos,
                             last=frame, missed=0, ambiguous=False)
            else:
                added.append(dict(id=self.next, first=frame, last=frame, source=group['source'],
                    appearance=group['appearance'], position=pos, velocity=(0.,0.,0.),
                    missed=0, removed=False, ambiguous=len(matches)>1,
                    origin=str(frame)+'/'+group['source']))
                self.next += 1
        for i, track in enumerate(self.tracks):
            if i not in used and not track['removed']:
                track['missed'] += 1
                track['removed'] = track['missed'] > 3
        self.tracks.extend(added)
        if len(self.tracks) > 1024:
            self.tracks = [t for t in self.tracks if not t['removed']]
            require(len(self.tracks) <= 1024, 'Legacy active track budget exceeded')

    def current(self, source, frame):
        found = [t for t in self.tracks if not t['removed'] and t['last']==frame and t['source']==source]
        require(len(found)==1, 'Non-unique active source in legacy reference')
        return found[0]


def validate(data):
    require(data.get('format')=='mrr-private-track-inputs' and data.get('version')==1, 'Unsupported input format')
    require(data.get('nativeCaptureEqual') is True and data.get('truncated') is False, 'Incomplete authority/input evidence')
    sha = data.get('sha256', '')
    require(len(sha)==64 and all(c in '0123456789abcdef' for c in sha), 'Invalid exact content identity')
    require(isinstance(data.get('system'),str) and bool(data['system']), 'Missing system identity')
    frames = data.get('frames')
    require(isinstance(frames,list) and 0<len(frames)<=512, 'Frame budget exceeded or empty')
    previous, total = -1, 0
    for sample in frames:
        frame = sample['frame']
        require(type(frame) is int and frame>previous, 'Frame order changed')
        previous = frame
        require(type(sample['videoDigest']) is int and 0<sample['videoDigest']<2**64, 'Missing native video identity')
        groups = sample['groups']
        require(isinstance(groups,list) and len(groups)<=256, 'Group budget exceeded')
        total += len(groups)
        require(total<=32768, 'History group budget exceeded')
        unique = set()
        for group in groups:
            source=group['source']
            require(isinstance(source,str) and source.startswith('group/') and len(source)<=8192 and source not in unique, 'Duplicate/invalid source')
            unique.add(source)
            position=group['position']
            require(isinstance(position,list) and len(position)==3 and all(type(x) in (int,float) and math.isfinite(x) and abs(x)<=1e6 for x in position), 'Invalid screen coordinates')
            appearance=group['appearance']
            require(isinstance(appearance,str) and appearance.isdecimal() and len(appearance)<=20 and int(appearance)<2**64, 'Invalid appearance descriptor')
            require(type(group['ambiguous']) is bool, 'Missing source ambiguity')
            for field in ('normalOrigin','reverseOrigin'):
                value=group[field]
                require(isinstance(value,str) and 0<len(value)<=8256 and '/group/' in value, 'Missing production birth provenance')


def measure(data):
    validate(data)
    normal, reverse = LegacyTracker(), LegacyTracker()
    numeric = continuity = unambiguous = production = groups = 0
    examples = []
    for index, sample in enumerate(data['frames']):
        frame, current = sample['frame'], sample['groups']
        normal.update(frame,current)
        reverse.update(frame,list(reversed(current)) if index else current)
        for group in current:
            a,b = normal.current(group['source'],frame),reverse.current(group['source'],frame)
            groups += 1
            numeric += a['id']!=b['id']
            changed = a['origin']!=b['origin']
            continuity += changed
            unambiguous += changed and not (a['ambiguous'] or b['ambiguous'] or group['ambiguous'])
            production += group['normalOrigin']!=group['reverseOrigin']
            if changed and len(examples)<16:
                examples.append(dict(frame=frame, source=group['source'], normalOrigin=a['origin'], reverseOrigin=b['origin']))
    return dict(format='mrr-track-continuity-measurement', version=1, sha256=data['sha256'],
        system=data['system'],frames=len(data['frames']),groupObservations=groups,
        legacyNumericDifferences=numeric,legacyContinuityDifferences=continuity,
        legacyUnambiguousContinuityDifferences=unambiguous,productionContinuityDifferences=production,
        examples=examples,scope='Pre-M16 policy replay on the same copied screen groups; birth frame/source normalizes numeric IDs. Not semantic object ground truth.')


def self_test():
    def group(source,x,frame):
        return dict(source='group/'+source,position=[x,0,0],appearance='1',ambiguous=False,
            normalOrigin=str(frame)+'/group/'+source,reverseOrigin=str(frame)+'/group/'+source)
    data=dict(format='mrr-private-track-inputs',version=1,nativeCaptureEqual=True,truncated=False,
        sha256='a'*64,system='original-fixture',frames=[dict(frame=1,videoDigest=1,groups=[group('left',0,1),group('right',10,1)]),
        dict(frame=2,videoDigest=2,groups=[group('left',6,1),group('right',9,1)])])
    result=measure(data)
    require(result['legacyContinuityDifferences']==2, 'Crossed associations not detected')
    births=copy.deepcopy(data)
    births['frames'][0]['groups']=[]
    for g in births['frames'][1]['groups']:
        g['normalOrigin']=g['reverseOrigin']='2/'+g['source']
    result=measure(births)
    require(result['legacyNumericDifferences']==2 and result['legacyContinuityDifferences']==0, 'Harmless renumbering counted as continuity error')
    mutations=[lambda d:d.update(truncated=True),lambda d:d.update(nativeCaptureEqual=False),
        lambda d:d.update(sha256='filename.nes'),lambda d:d['frames'][1].update(frame=1),
        lambda d:d['frames'][0]['groups'].append(copy.deepcopy(d['frames'][0]['groups'][0])),
        lambda d:d['frames'][0]['groups'][0].update(position=[float('nan'),0,0]),
        lambda d:d['frames'][0].update(videoDigest=0),
        lambda d:d['frames'][0]['groups'][0].update(normalOrigin='unknown')]
    for mutation in mutations:
        invalid=copy.deepcopy(data);mutation(invalid)
        try:measure(invalid)
        except ValueError:continue
        raise AssertionError('Accepted invalid continuity evidence')
    for invalid in ('{"nativeCaptureEqual":false,"nativeCaptureEqual":true}', '{"position":NaN}'):
        try:strict_json(invalid)
        except ValueError:continue
        raise AssertionError('Accepted duplicate/nonfinite JSON evidence')
    print('Continuity: crossing/renumbering checks and 10 negative evidence cases passed')


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--input',type=Path)
    parser.add_argument('--input-sha256')
    parser.add_argument('--expected-legacy-numeric',type=int)
    parser.add_argument('--output',type=Path)
    parser.add_argument('--self-test',action='store_true')
    args=parser.parse_args()
    if args.self_test:self_test()
    if not args.input:return
    require(args.output is not None and args.input_sha256 is not None,'Supply frozen input SHA-256 and a new local output')
    raw=args.input.read_bytes()
    require(len(raw)<=16*1024*1024 and hashlib.sha256(raw).hexdigest()==args.input_sha256,'Input evidence size/hash changed')
    result=measure(strict_json(raw))
    if args.expected_legacy_numeric is not None:
        require(result['legacyNumericDifferences']==args.expected_legacy_numeric,'Legacy reference disagrees with recorded pre-fix measurement')
    result['validatedAgainstRecordedLegacyCount']=args.expected_legacy_numeric is not None
    result['inputSha256']=args.input_sha256
    with args.output.open('x',encoding='utf-8') as output:json.dump(result,output,indent=2)
    print(json.dumps({k:v for k,v in result.items() if k not in ('examples','scope')}))


if __name__=='__main__':main()

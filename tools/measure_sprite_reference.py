#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Measure screen-space candidate coverage against frozen private native-video references.

This evaluates geometry only. It never accepts mappings or verifies semantic identity.
Run from the project root; reference images must stay inside that root.
"""
import argparse
import copy
import hashlib
import json
import math
import re
from pathlib import Path
import struct


def require(ok, message):
    if not ok:
        raise ValueError(message)


def box(value):
    require(isinstance(value, list) and len(value) == 4, 'Expected XYXY bounds')
    require(all(type(n) in (int, float) and math.isfinite(n) and abs(n) <= 1_000_000 for n in value), 'Invalid coordinate')
    require(value[0] < value[2] and value[1] < value[3], 'Empty or reversed bounds')
    return value


def iou(a, b):
    width = max(0, min(a[2], b[2]) - max(a[0], b[0]))
    height = max(0, min(a[3], b[3]) - max(a[1], b[1]))
    intersection = width * height
    return intersection / ((a[2]-a[0])*(a[3]-a[1]) + (b[2]-b[0])*(b[3]-b[1]) - intersection)


def measure(reference, observed, legacy=False):
    require(reference['format'] == 'mrr-private-native-video-reference' and reference['version'] == 1, 'Unknown reference format')
    require(observed['format'] == 'mrr-private-visual-groups' and observed['version'] == 1 and observed['space'] == 'screen', 'Unknown candidate format/space')
    require(reference['sha256'] == observed['sha256'] and reference['system'] == observed['system'], 'Content/system mismatch')
    require(re.fullmatch('[0-9a-f]{64}',reference['sha256']) is not None, 'Invalid exact-content hash')
    if legacy: require(observed.get('legacyTransparencyModel'), 'Legacy transparency model provenance missing')
    snapshots = {}
    for snapshot in observed['checkpoints']:
        frame = snapshot['frame']
        require(type(frame) is int and frame > 0 and frame not in snapshots, 'Duplicate/invalid candidate frame')
        snapshots[frame] = snapshot
    rows, seen = [], set()
    require(0 < len(reference['annotations']) <= 64, 'Reference count out of bounds')
    for annotation in reference['annotations']:
        frame = annotation['frame']
        require(type(frame) is int and frame not in seen and frame in snapshots, 'Missing/duplicate reference frame')
        seen.add(frame)
        require(annotation['visible'] is True, 'This metric requires a visible-object reference')
        bounds = box(annotation['boundsXYXY'])
        require(0 <= bounds[0] < bounds[2] <= reference['width'] and 0 <= bounds[1] < bounds[3] <= reference['height'], 'Reference outside native image')
        require(0 <= annotation['uncertaintyPixels'] <= 8, 'Invalid annotation uncertainty')
        snapshot = snapshots[frame]
        require(snapshot['videoDigest'] == annotation['videoDigest'], 'Native pixels changed between reference and candidate capture')
        candidates = snapshot['legacyTransparentGroups'] if legacy else snapshot['groups']
        require(len(candidates) <= 512, 'Candidate count out of bounds')
        keys = set()
        for candidate in candidates:
            require(candidate['key'] not in keys and type(candidate['ambiguous']) is bool, 'Duplicate/invalid candidate')
            keys.add(candidate['key'])
            box(candidate['boundsXYXY'])
        best = max(candidates, key=lambda candidate: iou(bounds, candidate['boundsXYXY']), default=None)
        overlap = iou(bounds, best['boundsXYXY']) if best else 0
        distance = math.hypot((bounds[0]+bounds[2]-best['boundsXYXY'][0]-best['boundsXYXY'][2])/2,
                              (bounds[1]+bounds[3]-best['boundsXYXY'][1]-best['boundsXYXY'][3])/2) if best else None
        rows.append({'frame': frame, 'referenceLabel': annotation['label'], 'referenceBounds': bounds,
                     'uncertaintyPixels': annotation['uncertaintyPixels'], 'candidateCount': len(candidates),
                     'bestCandidate': best['key'] if best else None, 'candidateBounds': best['boundsXYXY'] if best else None,
                     'iou': overlap, 'centerDistancePixels': distance, 'ambiguous': best['ambiguous'] if best else None,
                     'identityStatus': 'unverified; geometric correspondence only'})
    return {'format': 'mrr-private-sprite-reference-measurement', 'version': 1, 'sha256': reference['sha256'],
            'candidateSet': 'legacy-transparent-inclusion-model' if legacy else 'current',
            'annotatedFrames': len(rows), 'meanBestIou': sum(row['iou'] for row in rows)/len(rows),
            'minimumBestIou': min(row['iou'] for row in rows),
            'coverageAtIou0_5': sum(row['iou'] >= .5 for row in rows),
            'ambiguousBestCandidates': sum(row['ambiguous'] is True for row in rows), 'frames': rows,
            'scope': 'Visible-reference box coverage only. Other scene entities are unannotated; no semantic precision/recall, stable identity, world/camera/animation correctness or accepted mapping is established. No compatibility outcome is changed.'}


def verify_images(reference, root):
    for annotation in reference['annotations']:
        path = (root / annotation['nativeImage']).resolve()
        path.relative_to(root.resolve())
        require(path.stat().st_size <= 20*1024*1024, 'Oversized native image')
        raw = path.read_bytes()
        require(hashlib.sha256(raw).hexdigest() == annotation['nativeImageSha256'], 'Reference image changed')
        # Only this project's bounded top-down 32-bit BMP export is accepted.
        require(len(raw) >= 54 and raw[:2] == b'BM' and struct.unpack_from('<I', raw, 10)[0] == 54, 'Unknown native BMP')
        width, height = struct.unpack_from('<ii', raw, 18)
        require(width == reference['width'] and height == -reference['height'] and struct.unpack_from('<H',raw,28)[0] == 32 and struct.unpack_from('<I',raw,30)[0] == 0, 'Native image format/viewport changed')
        require(len(raw) == 54 + width*(-height)*4, 'Native image byte count differs')
        pixels = bytearray(raw[54:])
        pixels[0::4], pixels[2::4] = pixels[2::4], pixels[0::4]
        digest = 14695981039346656037
        for value in pixels:
            digest = ((digest ^ value)*1099511628211) & ((1 << 64)-1)
        require(digest == annotation['videoDigest'], 'Native RGBA digest differs')


def self_test():
    require(iou([0,0,2,2],[1,0,3,2]) == 1/3, 'Overlap metric failed')
    require(iou([0,0,2,2],[2,0,4,2]) == 0, 'Touching bounds must have zero overlap')
    reference = {'format':'mrr-private-native-video-reference','version':1,'sha256':'a'*64,'system':'fixture',
                 'width':32,'height':32,'annotations':[{'frame':1,'visible':True,'boundsXYXY':[0,0,8,8],
                 'label':'original fixture','uncertaintyPixels':0,'videoDigest':1}]}
    groups = {'format':'mrr-private-visual-groups','version':1,'sha256':'a'*64,'system':'fixture','space':'screen',
              'checkpoints':[{'frame':1,'videoDigest':1,'groups':[{'key':'candidate','boundsXYXY':[0,0,8,8],'ambiguous':True}]}]}
    result = measure(reference,groups)
    require(result['coverageAtIou0_5'] == 1 and result['ambiguousBestCandidates'] == 1 and result['frames'][0]['identityStatus'].startswith('unverified'), 'Coverage must preserve ambiguity and unverified identity')
    legacy=copy.deepcopy(groups)
    legacy['legacyTransparencyModel']='Original fixture analytical comparison'
    legacy['checkpoints'][0]['legacyTransparentGroups']=[{'key':'legacy','boundsXYXY':[0,0,16,16],'ambiguous':False}]
    require(measure(reference,legacy,True)['meanBestIou']==.25, 'Legacy candidate selection must not read corrected bounds')
    for mutation in ('content','pixels','duplicate','missing','bounds','space'):
        invalid=copy.deepcopy(groups)
        if mutation=='content': invalid['sha256']='b'*64
        if mutation=='pixels': invalid['checkpoints'][0]['videoDigest']=2
        if mutation=='duplicate': invalid['checkpoints']*=2
        if mutation=='missing': invalid['checkpoints']=[]
        if mutation=='bounds': invalid['checkpoints'][0]['groups'][0]['boundsXYXY'][0]=float('nan')
        if mutation=='space': invalid['space']='world'
        try: measure(reference,invalid)
        except ValueError: continue
        raise RuntimeError('Invalid measurement accepted: '+mutation)
    return 6


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--reference',type=Path)
    parser.add_argument('--groups',type=Path)
    parser.add_argument('--expected-reference-sha256')
    parser.add_argument('--output',type=Path)
    parser.add_argument('--root',type=Path,default=Path.cwd())
    parser.add_argument('--self-test',action='store_true')
    parser.add_argument('--legacy-transparent-inclusion',action='store_true')
    args=parser.parse_args()
    if args.self_test:
        print(f'Pixel-box metric checks passed; {self_test()} invalid evidence cases rejected')
        return
    require(all((args.reference,args.groups,args.expected_reference_sha256,args.output)), 'Supply reference, expected reference SHA-256, groups and output')
    require(args.reference.stat().st_size <= 2*1024*1024 and args.groups.stat().st_size <= 8*1024*1024, 'Input metadata over budget')
    raw=args.reference.read_bytes()
    require(hashlib.sha256(raw).hexdigest()==args.expected_reference_sha256,'Frozen reference metadata changed')
    reference=json.loads(raw)
    verify_images(reference,args.root)
    result=measure(reference,json.loads(args.groups.read_text()),args.legacy_transparent_inclusion)
    result['referenceSha256']=args.expected_reference_sha256
    args.output.parent.mkdir(parents=True,exist_ok=True)
    # Preserve earlier measurements and frozen evidence on accidental path reuse.
    with args.output.open('x',encoding='utf-8') as output:
        output.write(json.dumps(result,indent=2)+'\n')
    print(f"Measured {result['annotatedFrames']} native-video reference frames; mean best IoU {result['meanBestIou']:.4f}; semantic identity remains unverified")


if __name__=='__main__':
    main()

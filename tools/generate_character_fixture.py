# SPDX-License-Identifier: MIT
"""Author the original articulated M18 robot. No game or third-party model data."""
import json
import math
import pathlib
import struct

ROOT = pathlib.Path(__file__).resolve().parents[1] / 'profiles' / 'assets' / 'characters'


def generate(stem='robot', proportion=1.0):
    data = bytearray()
    views, accessors = [], []

    def acc(rows, shape, component=5126):
        while len(data) % 4:
            data.append(0)
        start = len(data)
        fmt = {5126: 'f', 5123: 'H', 5121: 'B'}[component]
        for row in rows:
            data.extend(struct.pack('<' + fmt * len(row), *row))
        views.append(dict(buffer=0, byteOffset=start, byteLength=len(data) - start))
        accessors.append(dict(bufferView=len(views) - 1, componentType=component, count=len(rows), type=shape))
        return len(accessors) - 1

    nodes = [dict(name='root', children=[1]), dict(name='hips', translation=[0, .9, 0], children=[2, 4, 5]),
             dict(name='arm', translation=[-.45 * proportion, .35, 0], children=[3]),
             dict(name='hand', translation=[-.38 * proportion, 0, 0]),
             dict(name='legL', translation=[-.19, -.45 * proportion, 0]),
             dict(name='legR', translation=[.19, -.45 * proportion, 0]),
             dict(name='bodyMesh', mesh=0, skin=0)]
    parents = [-1, 0, 1, 2, 1, 1, -1]
    global_pos = []
    for i, node in enumerate(nodes):
        t = node.get('translation', [0, 0, 0])
        p = global_pos[parents[i]] if parents[i] >= 0 else [0, 0, 0]
        global_pos.append([a + b for a, b in zip(t, p)])
    ibm = []
    for x, y, z in global_pos[:6]:
        ibm.append([1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, -x, -y, -z, 1])
    inverse = acc(ibm, 'MAT4')
    primitives = []
    faces = [(0, 1, 2, 3, (0, 0, -1)), (4, 7, 6, 5, (0, 0, 1)),
             (0, 4, 5, 1, (0, -1, 0)), (3, 2, 6, 7, (0, 1, 0)),
             (0, 3, 7, 4, (-1, 0, 0)), (1, 5, 6, 2, (1, 0, 0))]
    for joint, center, extent, mat in [(1, (0, 1.15, 0), (.30, .4, .17), 0),
                                      (2, (-.55 * proportion, 1.25, 0), (.23, .10, .10), 1),
                                      (3, (-.86 * proportion, 1.25, 0), (.10, .12, .10), 1),
                                      (4, (-.19, .29, 0), (.12, .28, .13), 1),
                                      (5, (.19, .29, 0), (.12, .28, .13), 1)]:
        x, y, z = center
        a, b, c = extent
        corners = [(x-a, y-b, z-c), (x+a, y-b, z-c), (x+a, y+b, z-c), (x-a, y+b, z-c),
                   (x-a, y-b, z+c), (x+a, y-b, z+c), (x+a, y+b, z+c), (x-a, y+b, z+c)]
        pos, normal, uv, joints, weights, indices = [], [], [], [], [], []
        for f0, f1, f2, f3, n in faces:
            base = len(pos)
            for k, tex in zip((f0, f1, f2, f3), ((0, 0), (1, 0), (1, 1), (0, 1))):
                pos.append(corners[k]); normal.append(n); uv.append(tex)
                joints.append((joint, max(0, parents[joint]), 0, 0))
                weights.append((.9, .1, 0, 0))
            indices.extend([(base,), (base+2,), (base+1,), (base,), (base+3,), (base+2,)])
        attrs = {name: acc(rows, shape, ct) for name, rows, shape, ct in [
            ('POSITION', pos, 'VEC3', 5126), ('NORMAL', normal, 'VEC3', 5126),
            ('TEXCOORD_0', uv, 'VEC2', 5126), ('JOINTS_0', joints, 'VEC4', 5121),
            ('WEIGHTS_0', weights, 'VEC4', 5126)]}
        primitives.append(dict(attributes=attrs, indices=acc(indices, 'SCALAR', 5123), material=mat))
    animations = []
    for name, angle, duration in [('idle', .05, 1), ('walk', .5, .8), ('run', .9, .5), ('jump', .7, .7),
                                  ('fall', -.5, .7), ('land', -.2, .3), ('attack', 1.6, .5),
                                  ('hurt', -.6, .4), ('death', 1.3, .8)]:
        times = acc([(0,), (duration/2,), (duration,)], 'SCALAR')
        samplers, channels = [], []
        for node, sign in [(2, 1), (4, 1), (5, -1)]:
            rotations = [(math.sin(a/2), 0, 0, math.cos(a/2)) for a in [0, sign*angle, 0]]
            samplers.append(dict(input=times, output=acc(rotations, 'VEC4'), interpolation='LINEAR'))
            channels.append(dict(sampler=len(samplers)-1, target=dict(node=node, path='rotation')))
        # Deliberate authored root drift: acceptance must remove it, never change source coordinates.
        samplers.append(dict(input=times, output=acc([(0, 0, 0), (.7, 0, .2), (1.4, 0, .4)], 'VEC3')))
        channels.append(dict(sampler=len(samplers)-1, target=dict(node=0, path='translation')))
        animations.append(dict(name=name, samplers=samplers, channels=channels))
    model = dict(asset=dict(version='2.0', generator='ModernRetro3dRenderer original MIT fixture'),
                 scene=0, scenes=[dict(nodes=[0, 6])], nodes=nodes, skins=[dict(skeleton=0, joints=list(range(6)), inverseBindMatrices=inverse)],
                 meshes=[dict(primitives=primitives)], materials=[dict(pbrMetallicRoughness=dict(baseColorFactor=[.2, .65, .9, 1], metallicFactor=0)),
                   dict(pbrMetallicRoughness=dict(baseColorFactor=[.85, .4, .12, 1], metallicFactor=0))],
                 animations=animations, buffers=[dict(uri=stem+'.bin', byteLength=len(data))], bufferViews=views, accessors=accessors)
    ROOT.mkdir(parents=True, exist_ok=True)
    (ROOT / (stem+'.bin')).write_bytes(data)
    (ROOT / (stem+'.gltf')).write_text(json.dumps(model, indent=2)+'\n', encoding='utf8')
    model['buffers'][0].pop('uri')
    encoded = json.dumps(model, separators=(',', ':')).encode()
    encoded += b' ' * (-len(encoded) % 4)
    binary = bytes(data) + b'\0' * (-len(data) % 4)
    glb = struct.pack('<III', 0x46546c67, 2, 12+8+len(encoded)+8+len(binary))
    glb += struct.pack('<II', len(encoded), 0x4e4f534a)+encoded
    glb += struct.pack('<II', len(binary), 0x004e4942)+binary
    (ROOT / (stem+'.glb')).write_bytes(glb)


if __name__ == '__main__':
    generate()
    generate('robot-tall', 1.3)

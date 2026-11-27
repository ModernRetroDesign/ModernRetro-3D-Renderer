# SPDX-License-Identifier: MIT
"""Reuse the existing optional JSON Schema QA dependency; no runtime dependency."""
import copy
import json
import hashlib
from pathlib import Path
from jsonschema import Draft202012Validator

root = Path(__file__).resolve().parents[1]
schema = json.loads((root / 'profiles/schemas/audio-profile.schema.json').read_text())
Draft202012Validator.check_schema(schema)
validator = Draft202012Validator(schema)
profiles = sorted((root / 'profiles/audio').glob('*.json'))
assert len(profiles) >= 2
for path in profiles:
    document = json.loads(path.read_text())
    validator.validate(document)
    for key, value in [('version', 999), ('mode', 'mute-hardware-channels'), ('unexpected', True)]:
        invalid = copy.deepcopy(document)
        invalid[key] = value
        assert not validator.is_valid(invalid), (path, key)
    invalid = copy.deepcopy(document)
    invalid['binding']['sha256'] = 'unverified'
    assert not validator.is_valid(invalid)
    invalid = copy.deepcopy(document)
    invalid['effects'] = [{}]
    assert not validator.is_valid(invalid)
print(f'PASS audio schema, {len(profiles)} real profiles and version/suppression/binding/mapping negative mutations')

for folder in [root / 'profiles/assets/audio', root / 'third_party/dr_libs', root / 'third_party/stb']:
    identity = json.loads((folder / 'identity.json').read_text())
    files = identity.get('files', identity)
    for name, expected in files.items():
        assert hashlib.sha256((folder / name).read_bytes()).hexdigest() == expected, (folder.name, name)
    assert (folder / ('LICENSE' if folder.name != 'audio' else 'LICENSE.txt')).is_file()
print('PASS owned audio assets and unchanged pinned decoder/license hashes')

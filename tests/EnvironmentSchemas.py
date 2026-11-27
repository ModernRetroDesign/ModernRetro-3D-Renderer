# SPDX-License-Identifier: MIT
"""Structural boundaries for public environment profiles; runtime verifies identity/references."""
import copy
import json
import hashlib
from pathlib import Path
from jsonschema import Draft202012Validator

root = Path(__file__).resolve().parents[1]
schema = json.loads((root / 'profiles/schemas/environment-profile.schema.json').read_text())
Draft202012Validator.check_schema(schema)
validator = Draft202012Validator(schema)
profiles = sorted((root / 'profiles/environments').glob('*.json'))
assert profiles
for path in profiles:
    document = json.loads(path.read_text())
    validator.validate(document)
    for key, value in [('version', 2), ('unexpected', True), ('enabled', 'yes')]:
        invalid = copy.deepcopy(document)
        invalid[key] = value
        assert not validator.is_valid(invalid), (path, key)
    for asset_path in ['../escape.png', '/outside.png', 'C:/outside.png', 'a/../escape.png', '..\\escape.png']:
        invalid = copy.deepcopy(document)
        invalid['assets']['invalid'] = {'path': asset_path, 'author': 'Owned', 'license': 'CC0-1.0'}
        assert not validator.is_valid(invalid), asset_path
    for policy in ['selective-music', 'full-replacement', 'mute-native']:
        invalid = copy.deepcopy(document)
        state = next(iter(invalid['states'].values()))
        state['audio'] = {'policy': policy}
        assert not validator.is_valid(invalid), policy
    invalid = copy.deepcopy(document)
    next(iter(invalid['states'].values()))['particleBudget'] = 4097
    assert not validator.is_valid(invalid)
folder=root/'profiles/assets/environment'
for name,sha in json.loads((folder/'identity.json').read_text())['files'].items():
    assert hashlib.sha256((folder/name).read_bytes()).hexdigest()==sha,name
print(f'PASS {len(profiles)} owned environment profiles, path/policy/type/budget negatives and original asset/license hashes')

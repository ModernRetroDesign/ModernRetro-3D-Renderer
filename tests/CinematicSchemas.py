# SPDX-License-Identifier: MIT
"""Public owned cinematic profiles and structural negative cases."""
import copy
import hashlib
import json
from pathlib import Path
from jsonschema import Draft202012Validator

root = Path(__file__).resolve().parents[1]
schema = json.loads((root / 'profiles/schemas/cinematic-profile.schema.json').read_text())
Draft202012Validator.check_schema(schema)
validator = Draft202012Validator(schema)
profiles = sorted((root / 'profiles/cinematics').glob('*.json'))
assert len(profiles) == 2
for path in profiles:
    document = json.loads(path.read_text())
    validator.validate(document)
    for key, value in [('version', 999), ('mode', 'rewrite-game'), ('unexpected', True)]:
        invalid = copy.deepcopy(document)
        invalid[key] = value
        assert not validator.is_valid(invalid), (path, key)
    for invalid_path in ['../escape.webm', '/outside.webm', 'C:/outside.webm', 'a/../escape.webm']:
        invalid = copy.deepcopy(document)
        invalid['assets']['invalid'] = {'path': invalid_path, 'author': 'Owned', 'license': 'MIT'}
        assert not validator.is_valid(invalid)
    invalid = copy.deepcopy(document)
    invalid['binding']['sha256'] = 'candidate'
    assert not validator.is_valid(invalid)
    invalid = copy.deepcopy(document)
    invalid['detection']['identity']['width'] = 3
    assert not validator.is_valid(invalid)
for folder in ['profiles/assets/cinematic', 'third_party/ffmpeg', 'tests/fixtures/cinematic/codecs']:
    directory = root / folder
    record = json.loads((directory / 'identity.json').read_text())
    for name, sha in record.get('files', record).items():
        assert hashlib.sha256((directory / name).read_bytes()).hexdigest() == sha, name
print('PASS two owned cinematic profiles, unsafe paths/binding/field/policy negatives and asset/license hashes')

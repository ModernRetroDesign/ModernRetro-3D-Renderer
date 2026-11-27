# SPDX-License-Identifier: MIT
"""Independent offline schema checks; runtime also validates paths/dependencies."""
import argparse
import copy
import json
from pathlib import Path
from jsonschema import Draft202012Validator

parser = argparse.ArgumentParser()
parser.add_argument('--package', type=Path, action='append', default=[])
args = parser.parse_args()
root = Path(__file__).resolve().parents[1]
schemas = {kind: json.loads((root / 'profiles/schemas' / ('profile-' + kind + '.schema.json')).read_text())
           for kind in ('template', 'package')}
for value in schemas.values():
    Draft202012Validator.check_schema(value)
templates = sorted((root / 'profiles/templates').glob('*.json'))
assert len(templates) == 7
for path in templates:
    value = json.loads(path.read_text())
    validator = Draft202012Validator(schemas['template'])
    validator.validate(value)
    for key, bad in [('version', 2), ('unexpected', True), ('kind', 'native-code')]:
        invalid = copy.deepcopy(value)
        invalid[key] = bad
        assert not validator.is_valid(invalid), (path, key)
for path in args.package:
    value = json.loads(path.read_text())
    validator = Draft202012Validator(schemas['package'])
    validator.validate(value)
    for key, bad in [('version', 2), ('unexpected', True), ('localVerification', True)]:
        invalid = copy.deepcopy(value)
        invalid[key] = bad
        assert not validator.is_valid(invalid), (path, key)
print(f'PASS two offline schemas, seven templates, {len(args.package)} actual exported packages and negative mutations')

# SPDX-License-Identifier: MIT
"""Optional developer QA. Uses jsonschema; never runs in the renderer."""
import copy
import json
from pathlib import Path

from jsonschema import Draft202012Validator
from referencing import Registry, Resource

ROOT = Path(__file__).resolve().parents[1]
SCHEMAS = ROOT / "profiles" / "schemas"
EXAMPLES = ROOT / "examples" / "reconstruction"
schemas = {
    path.name: json.loads(path.read_text(encoding="utf-8"))
    for path in SCHEMAS.glob("*.schema.json")
    if path.name in {
        "environment-rules.schema.json", "graphics-signatures.schema.json",
        "asset-library.schema.json", "reconstruction-review.schema.json",
        "baking-model.schema.json", "reconstruction-project.schema.json",
    }
}
registry = Registry().with_resources(
    (schema["$id"], Resource.from_contents(schema)) for schema in schemas.values()
)
for schema in schemas.values():
    Draft202012Validator.check_schema(schema)

pairs = {
    "original-stone.rules.json": "environment-rules.schema.json",
    "original-robot.model.json": "baking-model.schema.json",
    "asset-library.json": "asset-library.schema.json",
    "review.json": "reconstruction-review.schema.json",
    "signatures.json": "graphics-signatures.schema.json",
    "sample.project.json": "reconstruction-project.schema.json",
}
for example, schema_name in pairs.items():
    value = json.loads((EXAMPLES / example).read_text(encoding="utf-8"))
    validator = Draft202012Validator(schemas[schema_name], registry=registry)
    validator.validate(value)
    for mutation in ("version", "unknown-field"):
        invalid = copy.deepcopy(value)
        invalid["version" if mutation == "version" else "unexpected"] = 999
        assert not validator.is_valid(invalid), (example, mutation)
    print(f"PASS {example}: valid; unknown version/field rejected")
profile_schemas={kind:json.loads((SCHEMAS/(kind+'-profile.schema.json')).read_text()) for kind in ('system','game','visual')}
profile_schemas['decoder']=json.loads((SCHEMAS/'declarative-decoder.schema.json').read_text())
for schema in profile_schemas.values():Draft202012Validator.check_schema(schema)
pack=EXAMPLES/'m16-smb-display/profiles'
profile_examples={kind:json.loads(next((pack/folder).glob('*.json')).read_text()) for kind,folder in
                  [('system','systems'),('game','games'),('visual','visuals')]}
profile_examples['decoder']=profile_examples['game']['decoder']['rules']
for kind,value in profile_examples.items():
    validator=Draft202012Validator(profile_schemas[kind])
    validator.validate(value)
    for field in ('version','unexpected'):
        invalid=copy.deepcopy(value);invalid[field]=999
        assert not validator.is_valid(invalid),(kind,field)
for kind in ('game','decoder'):
    validator=Draft202012Validator(profile_schemas[kind])
    for bad_delay in (-1,9,'constant'):
        invalid=copy.deepcopy(profile_examples[kind])
        program=invalid['decoder']['rules'] if kind=='game' else invalid
        program['objects'][0]['fields']['z' if bad_delay=='constant' else 'x']['frameDelay']=1 if bad_delay=='constant' else bad_delay
        assert not validator.is_valid(invalid),(kind,bad_delay)
model_pack=EXAMPLES/'m16-ridge-model/profiles'
for kind,folder in [('system','systems'),('game','games'),('visual','visuals')]:
    validator=Draft202012Validator(profile_schemas[kind])
    for path in (model_pack/folder).glob('*.json'):validator.validate(json.loads(path.read_text()))
model=json.loads(next((model_pack/'games').glob('*.json')).read_text())
for kind in ('game','decoder'):
    value=model if kind=='game' else model['decoder']['rules']
    validator=Draft202012Validator(profile_schemas[kind]);validator.validate(value)
    for fault in ('version','age','axes','grid','viewport','review','evidence','scale','step','unknown','camera'):
        invalid=copy.deepcopy(value);program=invalid['decoder']['rules'] if kind=='game' else invalid
        rule=program['projectionModel']
        if fault=='version':rule['version']=2
        elif fault=='age':rule['age']=5
        elif fault=='axes':rule['axes']=[0,0]
        elif fault=='grid':rule['grid']=[1,21]
        elif fault=='viewport':rule['viewport']=[0,240]
        elif fault=='review':rule['review']=2
        elif fault=='evidence':rule['evidence']=''
        elif fault=='scale':rule['scale']=0
        elif fault=='step':rule['step']=0
        elif fault=='unknown':rule['unchecked']=True
        elif fault=='camera':program['camera']['existing']=False
        assert not validator.is_valid(invalid),(kind,fault)
print("PASS ten schemas, fifteen profile/example documents, forty-eight negative mutations; no network resolution")

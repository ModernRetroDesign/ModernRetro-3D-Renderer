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
print("PASS six schemas, six examples, twelve negative mutations; no network resolution")

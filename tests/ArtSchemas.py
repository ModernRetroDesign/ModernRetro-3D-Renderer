# SPDX-License-Identifier: MIT
"""Owned art policies, strict schema failures, provenance and public data boundaries."""
import copy
import json
from pathlib import Path
from jsonschema import Draft202012Validator

ROOT = Path(__file__).resolve().parents[1]
schema = json.loads((ROOT / "profiles/schemas/art-direction.schema.json").read_text())
Draft202012Validator.check_schema(schema)
validator = Draft202012Validator(schema)
styles = sorted((ROOT / "profiles/art").glob("*.json"))
assert len(styles) == 6
for path in styles:
    document = json.loads(path.read_text())
    validator.validate(document)
    for key, value in (("version", 2), ("preset", "cloud-ai"), ("saveState", True)):
        invalid = copy.deepcopy(document)
        invalid[key] = value
        assert not validator.is_valid(invalid), (path, key)
    for value in (-1, 1.5, 9):
        invalid = copy.deepcopy(document)
        invalid["game"] = {"texture": {"scale": value}}
        assert not validator.is_valid(invalid)
    invalid = copy.deepcopy(document)
    invalid["assets"] = {"image": {"override": {"grade": {"exposure": 2}}}}
    assert not validator.is_valid(invalid), "Per-asset scene post effects are explicitly unavailable"
    invalid["assets"] = {"image": {"override": {"maps": {"metallic": 2}}}}
    assert not validator.is_valid(invalid)

visual_schema = json.loads((ROOT / "profiles/schemas/visual-profile.schema.json").read_text())
visual_validator = Draft202012Validator(visual_schema)
for name in ("interface-art", "n64-art", "ps1-art"):
    visual = json.loads((ROOT / "profiles/visuals" / (name + ".json")).read_text())
    visual_validator.validate(visual)
    assert visual["version"] == 2
    assert not any("save" in k.lower() for k in visual["artDirection"])

provenance = json.loads((ROOT / "profiles/assets/art/PROVENANCE.json").read_text())
assert provenance["license"] == "MIT" and provenance["redistributionAllowed"]
job = json.loads((ROOT / "profiles/assets/art/job.json").read_text())
for asset in job["assets"]:
    assert asset["width"] == asset["height"] == 16
    assert len((ROOT / "profiles/assets/art" / asset["file"]).read_bytes()) == 16 * 16 * 4
    assert asset["provenance"]["source"] == "tools/generate_art_fixtures.py"
    assert asset["provenance"]["license"] == "MIT"
    assert asset["maps"]["metallic"] == (1 if asset["id"] == "metal" else 0)
print("Art schemas: six styles, three embedded profiles, invalid controls, six owned material sets and provenance passed")

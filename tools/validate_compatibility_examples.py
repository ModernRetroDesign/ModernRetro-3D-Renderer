"""Validate public metadata only; jsonschema is an optional build-time tool."""
from __future__ import annotations
import copy
import json
from pathlib import Path
import jsonschema

ROOT = Path(__file__).resolve().parents[1] / "compatibility"

def read(path: Path):
    def invalid(value):
        raise ValueError(f"Non-JSON constant: {value}")
    return json.loads(path.read_text(encoding="utf-8"), parse_constant=invalid)

def main():
    validators = {}
    for kind in ("database", "manifest", "suite", "report", "library", "suggestions"):
        schema = read(ROOT / "schemas" / f"{kind}.schema.json")
        jsonschema.Draft202012Validator.check_schema(schema)
        validators[kind] = jsonschema.Draft202012Validator(schema)
    checked = 0
    documents = [(ROOT / "database.json", "database")]
    documents += [(p, "manifest") for p in sorted((ROOT / "scenarios").glob("*.json"))]
    documents += [(p, "manifest") for p in sorted((ROOT / "local/scenarios").glob("*.json"))]
    documents += [(p, "suite") for p in sorted(ROOT.glob("public-*.json"))]
    documents += [(p, "suite") for p in sorted(ROOT.glob("local-*.json"))]
    documents += [(p, "report") for p in sorted((ROOT / "examples").glob("*-report.json"))]
    documents += [(p, "manifest") for p in sorted((ROOT / "examples").glob("*-manifest.json"))]
    documents += [(ROOT / "examples/library-example.json", "library"), (ROOT / "examples/fix-candidates-example.json", "suggestions")]
    for path, kind in documents:
        data = read(path)
        validators[kind].validate(data)
        if kind == "manifest":
            total = data.get("warmup", 0) + sum(s["frames"] for s in data["inputs"])
            assert total <= 4096 and all(c <= total for c in data["checkpoints"]), path
        if kind == "suite":
            for reference in data["tests"]:
                child = (path.parent / reference).resolve()
                assert child.is_relative_to(ROOT.resolve()) and child.is_file(), reference
        checked += 1
    sample = read(ROOT / "scenarios/nes-ntsc-movement.json")
    decoded = copy.deepcopy(sample)
    decoded["references"] = [{"frame": decoded["checkpoints"][0], "decodedObjects": [
        {"id": 1, "type": 0, "position": [1, 2, 0], "visible": True}]}]
    validators["manifest"].validate(decoded)
    bad = []
    def mutate(change):
        item = copy.deepcopy(sample)
        change(item)
        bad.append(("manifest", item))
    mutate(lambda d: d.update(sha256="filename.nes"))
    mutate(lambda d: d.update(unknownField=1))
    mutate(lambda d: d["inputs"][0].update(frames=-1))
    mutate(lambda d: d.update(checkpoints=[81, 81]))
    mutate(lambda d: d.update(comparisonStart=2, comparisonReason=""))
    mutate(lambda d: d.update(required=[True] * 5))
    mutate(lambda d: d.update(repeat=17))
    mutate(lambda d: d["memory"][0].update(bank=-1))
    mutate(lambda d: d["inputs"][0]["input"].update(unknownButton=True))
    for field in ("direction", "animationFrame"):
        invalid=copy.deepcopy(decoded)
        invalid["references"][0]["decodedObjects"][0][field]=1
        bad.append(("manifest",invalid))
    catalog = read(ROOT / "database.json")
    planned = next(g for g in catalog["games"] if not g["sha256"])
    planned["stages"][0].update(status=4, scenarios=["fabricated"], evidence=["not executed"])
    bad.append(("database", catalog))
    library = read(ROOT / "examples/library-example.json")
    library["files"] = 12001
    bad.append(("library", library))
    suggestions = read(ROOT / "examples/fix-candidates-example.json")
    suggestions["suggestions"][0]["status"] = "verified"
    bad.append(("suggestions", suggestions))
    for kind, data in bad:
        assert list(validators[kind].iter_errors(data)), "Negative mutation unexpectedly passed"
    print(f"Compatibility: {len(validators)} schemas, {checked} public documents and {len(bad)} negative mutations passed")

if __name__ == "__main__":
    main()

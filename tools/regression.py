#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Evidence-preserving CTest selection. Does not build, configure or edit tests."""
from __future__ import annotations

import argparse
from contextlib import contextmanager
from datetime import datetime, timezone
import fnmatch
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import time
import uuid
import xml.etree.ElementTree as ET


ROOT = Path(__file__).resolve().parents[1]
POLICY = ROOT / "tools/regression-policy.json"
ACTIVE_RUN = None


def digest(path):
    h = hashlib.sha256()
    with Path(path).open("rb") as stream:
        for block in iter(lambda: stream.read(1024 * 1024), b""):
            h.update(block)
    return h.hexdigest()


def write_json(path, value):
    # Every report is new, never a replacement for a previous result.
    with Path(path).open("x", encoding="utf-8", newline="\n") as stream:
        json.dump(value, stream, indent=2)
        stream.write("\n")


def checked_path(root, path):
    root = Path(root).absolute()
    path = Path(path).absolute()
    relative = path.relative_to(root)
    at = root
    for part in ("", *relative.parts):
        if part:
            at /= part
        if at.exists() or at.is_symlink():
            st = at.lstat()
            if at.is_symlink() or getattr(st, "st_file_attributes", 0) & 0x400:
                raise ValueError(f"Reparse/symbolic path refused: {at}")
            if at.is_file() and st.st_nlink != 1:
                raise ValueError(f"Hardlink alias refused: {at}")
    if not path.resolve().is_relative_to(root.resolve()):
        raise ValueError(f"Path outside repository: {path}")
    return path


def owned_directory(root, path, marker):
    path = checked_path(root, path)
    if not path.exists():
        path.mkdir(parents=True, exist_ok=False)
        with (path / ".owner").open("x", encoding="utf-8") as f:
            f.write(marker)
    owner = checked_path(root, path / ".owner")
    if not owner.is_file() or owner.read_text(encoding="utf-8") != marker:
        raise ValueError(f"Unowned workflow directory; preserve and inspect: {path}")
    return path


@contextmanager
def repository_lock(root):
    """One wrapper owns all configurations and shared legacy output paths."""
    base = owned_directory(root, root / "out/regression-workflow", "MRR regression coordinator v1\n")
    lock = checked_path(root, base / "coordinator.lock")
    try:
        with lock.open("xb") as f:
            f.write(b"MRR regression lock v1\n")
    except FileExistsError:
        pass
    with lock.open("r+b") as f:
        if os.name == "nt":
            import msvcrt
            try:
                msvcrt.locking(f.fileno(), msvcrt.LK_NBLCK, 1)
            except OSError as e:
                raise RuntimeError("Another workflow owns the repository test lock") from e
        else:
            import fcntl
            try:
                fcntl.flock(f.fileno(), fcntl.LOCK_EX | fcntl.LOCK_NB)
            except OSError as e:
                raise RuntimeError("Another workflow owns the repository test lock") from e
        try:
            f.seek(0)
            if f.read() != b"MRR regression lock v1\n":
                raise ValueError("Unrecognized coordinator lock; no automatic removal")
            yield base
        finally:
            f.seek(0)
            if os.name == "nt":
                msvcrt.locking(f.fileno(), msvcrt.LK_UNLCK, 1)
            else:
                fcntl.flock(f.fileno(), fcntl.LOCK_UN)


def copy_evidence(root, source, destination, records):
    source = checked_path(root, source)
    if not source.exists():
        return
    if source.is_dir():
        destination.mkdir(parents=True, exist_ok=False)
        for child in source.iterdir():
            copy_evidence(root, child, destination / child.name, records)
    elif source.is_file():
        before = digest(source)
        destination.parent.mkdir(parents=True, exist_ok=True)
        with source.open("rb") as src, destination.open("xb") as dst:
            shutil.copyfileobj(src, dst)
        if digest(destination) != before or digest(source) != before:
            raise RuntimeError(f"Evidence changed during preservation: {source}")
        records.append({"original": str(source), "copy": str(destination), "sha256": before})


def preserve(root, build, run, label, tests=()):
    destination = run / label
    destination.mkdir()
    records = []
    copy_evidence(root, build / "Testing", destination / "Testing", records)
    # Registered fixed summary outputs, and legacy fixed CPU export fixtures.
    paths = set(build.glob("*.private.json"))
    for test in tests:
        cmd = test.get("command", [])
        for i, arg in enumerate(cmd[:-1]):
            if arg == "--report":
                paths.add(Path(cmd[i + 1]))
        if test["name"] == "reconstruction":
            cwd = Path(properties(test).get("WORKING_DIRECTORY", build))
            paths.add(cwd / "out/reconstruction-bake-tests")
        if test["name"] == "vulkan_enhanced2d":
            cwd = Path(properties(test).get("WORKING_DIRECTORY", build))
            # This legacy fixture writes fixed paths rather than unique run
            # directories. Preserve old images/reports before it can rewrite them.
            paths.add(cwd / "test-results/milestone20/gpu-release")
            paths.add(cwd / "test-results/milestone20/gpu-validation")
    if (build / "performance").exists():
        paths.add(build / "performance")
    for index, path in enumerate(sorted(paths)):
        if path.exists():
            copy_evidence(root, path, destination / f"fixed-{index:03d}" / path.name, records)
    write_json(destination / "preserved.private.json", records)


def properties(test):
    return {x["name"]: x["value"] for x in test.get("properties", [])}


def values(value):
    return value if isinstance(value, list) else str(value).split(";") if value else []


def discover(ctest, build, config, env, root, run):
    preserve(root, build, run, "before-discovery")
    command = [ctest, "--test-dir", str(build), "-C", config, "--show-only=json-v1"]
    answer = subprocess.run(command, env=env, capture_output=True, text=True, encoding="utf-8")
    (run / "discovery.stderr.log").write_text(answer.stderr, encoding="utf-8")
    if answer.returncode:
        raise RuntimeError(f"CTest discovery failed ({answer.returncode}): {answer.stderr}")
    result = json.loads(answer.stdout)
    if not result.get("tests"):
        raise ValueError("No applicable tests discovered; this is not a passing suite")
    names = [t["name"] for t in result["tests"]]
    if len(names) != len(set(names)):
        raise ValueError("Duplicate CTest names")
    write_json(run / "inventory.private.json", result)
    return result["tests"]


def changed_path(path):
    p = Path(path)
    if p.is_absolute():
        p = p.relative_to(ROOT)
    if ".." in p.parts:
        raise ValueError("Change paths must be repository-relative without traversal")
    return p.as_posix()


def test_groups(test, policy):
    name = test["name"]
    labels = set(values(properties(test).get("LABELS")))
    return {g for g, rule in policy["subsystems"].items()
            if any(re.fullmatch(pattern, name) for pattern in rule["patterns"])
            or labels.intersection(rule.get("labels", []))}


def dependency_closure(names, catalog):
    selected = set(names)
    while True:
        before = selected.copy()
        fixtures = set()
        for name in selected.copy():
            props = properties(catalog[name])
            for dep in values(props.get("DEPENDS")):
                if dep not in catalog:
                    raise ValueError(f"Missing declared test dependency {dep}")
                selected.add(dep)
            fixtures.update(values(props.get("FIXTURES_REQUIRED")))
            fixtures.update(values(props.get("FIXTURES_SETUP")))
        for name, test in catalog.items():
            props = properties(test)
            if fixtures.intersection(values(props.get("FIXTURES_SETUP")) + values(props.get("FIXTURES_CLEANUP"))):
                selected.add(name)
        if selected == before:
            return selected


def definition_hash(test, root, build):
    def normal(value):
        if isinstance(value, str):
            for path, replacement in [(Path(build), "${BUILD}"), (Path(root), "${SOURCE}")]:
                for spelling in [str(path), path.as_posix()]:
                    value = value.replace(spelling, replacement)
            return value
        if isinstance(value, list):
            return [normal(v) for v in value]
        if isinstance(value, dict):
            return {k: normal(v) for k, v in value.items()}
        return value
    # COST is measured scheduling history, not a change in test semantics.
    props = {k: v for k, v in properties(test).items() if k != "COST"}
    return hashlib.sha256(json.dumps(normal([test["name"], test.get("command", []), props]), sort_keys=True).encode()).hexdigest()


def definition_drift(tests, policy, config, root, build):
    baseline = policy.get("reviewedDefinitions", {}).get(config, {})
    return [t["name"] for t in tests if baseline.get(t["name"]) != definition_hash(t, root, build)]


def select_tests(tests, policy, level, changes=(), subsystems=(), explicit=(), failed=(), definition_changes=(), change_scope="normal"):
    catalog = {t["name"]: t for t in tests}
    groups = {n: test_groups(t, policy) for n, t in catalog.items()}
    unknown = sorted(set(catalog) - set(policy["reviewedTests"]))
    reasons = []
    effective = level
    impacted = set(subsystems)
    if impacted - set(policy["subsystems"]):
        raise ValueError("Unknown subsystem: " + ", ".join(sorted(impacted - set(policy["subsystems"]))))
    if explicit and (changes or subsystems):
        raise ValueError("Do not combine explicit diagnostic tests with automatic changed-path/subsystem selection")
    if level == "failed" and (changes or subsystems or explicit or change_scope != "normal"):
        raise ValueError("Failed-only reruns use the preserved result, not a new change-impact selection")
    scoped = None
    if change_scope != "normal":
        scoped = policy.get("reviewedChangeScopes", {}).get(change_scope)
        if scoped is None:
            raise ValueError("Unknown reviewed change scope: " + change_scope)
        if not changes or subsystems or explicit or level not in {"quick", "full"}:
            raise ValueError("Reviewed UI scope requires changed paths and quick (or explicit full) level only")
    broad = level == "full"
    if definition_changes:
        reasons.append("Changed/unreviewed configured test definitions: include directly except in failed-only diagnostics: " + ", ".join(definition_changes))
    if unknown:
        reasons.append("Unreviewed live tests: include directly except in failed-only diagnostics: " + ", ".join(unknown))
    for path in changes:
        if scoped:
            if (any(fnmatch.fnmatchcase(path, p) for p in policy["broadChanges"])
                    or not any(fnmatch.fnmatchcase(path, p) for p in scoped["paths"])):
                raise ValueError(f"Path is not eligible for reviewed {change_scope} scope: {path}; use normal impact selection")
            reasons.append(f"{path}: reviewed {change_scope}; {scoped['limit']}")
            continue
        if any(fnmatch.fnmatchcase(path, pattern) for pattern in policy["broadChanges"]):
            broad = True
            reasons.append(f"Cross-cutting change: {path}")
        else:
            matches = [r for r in policy["changes"] if any(fnmatch.fnmatchcase(path, p) for p in r["paths"])]
            if not matches:
                broad = True
                reasons.append(f"Unknown change: {path}; complete selection")
            for rule in matches:
                impacted.update(rule["subsystems"])
                reasons.append(f"{path}: " + ", ".join(rule["subsystems"]))
    if broad:
        selected = set(catalog)
        effective = "full"
    elif level == "failed":
        selected = set(failed)
        reasons.append("Exact failed/skipped/missing cases from preserved result; not --rerun-failed mutable state")
    elif explicit:
        selected = set(explicit)
        reasons.append("Explicit targeted test names; not complete project qualification")
    elif scoped:
        selected = set(scoped["tests"])
    elif level == "quick":
        selected = {n for group in impacted for n in policy["subsystems"][group]["quick"] if n in catalog}
        reasons.append("Direct quick obligations; feature completion still requires subsystem/full gates")
    else:
        while True:
            extra = {dep for group in impacted for dep in policy["subsystems"][group].get("integration", [])}
            if extra.issubset(impacted):
                break
            impacted.update(extra)
        selected = {n for n in catalog if groups[n].intersection(impacted)}
        reasons.append("Subsystem plus transitive integration groups: " + ", ".join(sorted(impacted)))
    if level != "failed":
        selected.update(unknown)
        selected.update(definition_changes)
    elif unknown or definition_changes:
        reasons.append("Unrelated new/changed definitions are not qualified by this exact failed-only rerun")
    absent = selected - set(catalog)
    if absent:
        raise ValueError("Required named tests absent from this configuration: " + ", ".join(sorted(absent)))
    if not selected and level != "failed":
        raise ValueError("Empty selection; supply changed paths, subsystem or explicit test names")
    selected = dependency_closure(selected, catalog)
    return {"requestedLevel": level, "effectiveLevel": effective, "changeScope": change_scope,
            "changeScopeLimit": scoped["limit"] if scoped else None,
            "selected": [t["name"] for t in tests if t["name"] in selected],
            "excluded": [{"test": n, "reason": "Outside this targeted selection; not qualified by this run"}
                         for n in catalog if n not in selected],
            "reasons": reasons, "unknownTests": unknown,
            "subsystems": sorted(impacted),
            "coverageLimits": {g: policy["subsystems"][g].get("limit", "Configured tests only") for g in impacted}}


def parallel_guard(root, policy):
    return all((root / n).is_file() and digest(root / n) == h
               for n, h in policy["parallelReviewSourceHashes"].items())


def schedule(tests, selected, policy, jobs, guard):
    catalog = {t["name"]: t for t in tests}
    linked = any(any(k == "DEPENDS" or k.startswith("FIXTURES_") for k in properties(catalog[n])) for n in selected)
    safe = []
    for name in selected:
        props = properties(catalog[name])
        unsafe = bool(set(values(props.get("LABELS"))).intersection({"gpu", "native", "performance", "sdl"}))
        unsafe |= bool(props.get("RUN_SERIAL") or props.get("RESOURCE_LOCK") or props.get("RESOURCE_GROUPS"))
        if jobs > 1 and guard and not linked and not unsafe and name in policy["parallelReviewedTests"]:
            safe.append(name)
    result = []
    if safe:
        result.append({"kind": "reviewed-cpu", "jobs": min(jobs, 2), "tests": safe})
    remaining = [n for n in selected if n not in safe]
    if remaining:
        result.append({"kind": "exclusive", "jobs": 1, "tests": remaining})
    return result


def timings(path):
    if not path:
        return {}
    return {t.attrib["name"]: float(t.attrib.get("time", 0)) for t in ET.parse(path).getroot().iter("testcase")}


def parse_junit(path, expected):
    result = {}
    if Path(path).is_file():
        for t in ET.parse(path).getroot().iter("testcase"):
            name = t.attrib["name"]
            if name in result:
                raise ValueError("Duplicate JUnit case: " + name)
            status = "failed" if t.find("failure") is not None or t.find("error") is not None else "skipped" if t.find("skipped") is not None or t.attrib.get("status") in ["notrun", "disabled"] else "passed"
            result[name] = {"status": status, "seconds": float(t.attrib.get("time", 0))}
    for name in expected:
        result.setdefault(name, {"status": "missing", "seconds": 0})
    if set(result) - set(expected):
        raise ValueError("CTest executed unexpected cases outside dependency-closed plan")
    return result


def failed_names(path, config, build):
    path = Path(path)
    if path.suffix.lower() == ".xml":
        # JUnit has no reliable build-path/config identity: require wrapper JSON.
        raise ValueError("Use a preserved wrapper result.json with configuration identity, not anonymous XML")
    data = json.loads(path.read_text(encoding="utf-8"))
    if data["configuration"] != config or Path(data["buildDirectory"]).resolve() != build.resolve():
        raise ValueError("Failed-result configuration/build differs; choose the original configuration")
    return sorted({n for stage in data["stages"] for n, r in stage["results"].items() if r["status"] != "passed"})


def input_identity(root, policy, tests):
    files = set(policy["parallelReviewSourceHashes"])
    for folder in policy.get("sourceRoots", []):
        for directory, children, names in os.walk(checked_path(root, root / folder), followlinks=False):
            children[:] = [n for n in children if n != "__pycache__"]
            for child in children:
                checked_path(root, Path(directory) / child)
            for name in names:
                path = Path(directory) / name
                if path.suffix not in [".pyc", ".pyo"]:
                    checked_path(root, path)
                    files.add(path.relative_to(root).as_posix())
    files.update(["tools/regression.py", "tools/regression-policy.json", "tests/RegressionWorkflow.py"])
    source = {n: digest(root / n) if (root / n).is_file() else "MISSING" for n in sorted(files)}
    artifacts = set()
    for test in tests:
        for arg in test.get("command", []):
            p = Path(arg)
            if p.is_absolute() and p.is_file() and p.suffix.lower() in [".exe", ".py"] and p.is_relative_to(root):
                artifacts.add(p)
        cmd = test.get("command", [])
        if cmd:
            parent = Path(cmd[0]).parent
            if parent.is_relative_to(root) and parent.is_dir():
                artifacts.update(parent.glob("*.dll"))
    return {"sources": source, "executedArtifactHashes": {str(p): digest(p) for p in sorted(artifacts)}}


def resolve_ctest(requested, build, env):
    found = shutil.which(requested, path=env.get("PATH", env.get("Path")))
    if found:
        return found
    if Path(requested).is_file():
        return str(Path(requested).absolute())
    if requested == "ctest":
        for line in (build / "CMakeCache.txt").read_text(encoding="utf-8").splitlines():
            if line.startswith("CMAKE_CTEST_COMMAND:"):
                candidate = line.split("=", 1)[1]
                if Path(candidate).is_file():
                    return candidate
    raise ValueError("CTest not found in the supplied environment or existing CMake cache")


def execute(ctest, build, config, env, root, run, stages, tests, repeat):
    catalog = {t["name"]: t for t in tests}
    results = []
    for repetition in range(repeat):
        for index, stage in enumerate(stages):
            tag = f"{repetition + 1:02d}-{index + 1:02d}-{stage['kind']}"
            selected = [catalog[n] for n in stage["tests"]]
            preserve(root, build, run, tag + "-before", selected)
            junit = run / (tag + ".private.xml")
            pattern = "^(" + "|".join(re.escape(n) for n in stage["tests"]) + ")$"
            command = [ctest, "--test-dir", str(build), "-C", config, "-j", str(stage["jobs"]),
                       "--no-tests=error", "--output-on-failure", "-R", pattern, "--output-junit", str(junit)]
            start = time.perf_counter()
            with (run / (tag + ".log")).open("x", encoding="utf-8") as log:
                exit_code = subprocess.call(command, env=env, stdout=log, stderr=subprocess.STDOUT)
            elapsed = time.perf_counter() - start
            preserve(root, build, run, tag + "-after", selected)
            actual = parse_junit(junit, stage["tests"])
            row = {**stage, "repetition": repetition + 1, "command": command, "exitCode": exit_code,
                   "seconds": elapsed, "junit": str(junit), "results": actual}
            results.append(row)
            # Keep completed stage evidence even if a later phase/interruption fails.
            write_json(run / (tag + ".result.json"), row)
            print(f"Completed {tag}: {sum(r['status'] == 'passed' for r in actual.values())}/{len(actual)} passed; {elapsed:.3f}s", flush=True)
    return results


def main(argv=None):
    global ACTIVE_RUN
    overall_start = time.perf_counter()
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--build-dir", required=True)
    parser.add_argument("--config", choices=["Release", "Debug"], required=True)
    parser.add_argument("--level", choices=["quick", "subsystem", "failed", "full", "extended"], required=True)
    parser.add_argument("--changed", action="append", default=[])
    parser.add_argument("--change-scope", choices=["normal", "ui-text", "ui-layout"], default="normal",
                        help="Reviewed cosmetic diff only; requires --changed and a specific --reason")
    parser.add_argument("--subsystem", action="append", default=[])
    parser.add_argument("--tests", nargs="*", default=[])
    parser.add_argument("--from-result")
    parser.add_argument("--timings", help="Preserved JUnit for this configuration; estimates only")
    parser.add_argument("--env-file", help="Private JSON environment object; values are never printed/copied")
    parser.add_argument("--ctest", default="ctest")
    parser.add_argument("--jobs", type=int, choices=[1, 2], default=1)
    parser.add_argument("--repeat", type=int, default=1)
    parser.add_argument("--reason", default="")
    parser.add_argument("--repeat-reason", default="", help="Specific justification for repeating an identical successful full suite")
    parser.add_argument("--run", action="store_true", help="Without this flag only discover, preserve and print the plan")
    args = parser.parse_args(argv)
    if args.repeat < 1 or args.repeat > 20 or args.repeat != 1 and args.level != "extended":
        parser.error("Repetition1..20 is explicit extended qualification only")
    if args.level == "failed" and not args.from_result:
        parser.error("failed requires --from-result")
    if args.level == "extended" and len(args.reason.strip()) < 12:
        parser.error("extended requires a specific --reason")
    if args.change_scope != "normal" and len(args.reason.strip()) < 12:
        parser.error("Reviewed UI scope requires a specific --reason describing the inspected cosmetic diff")
    root = ROOT
    build = checked_path(root, Path(args.build_dir).absolute())
    if not (build / "CTestTestfile.cmake").is_file():
        parser.error("Existing configured build with CTestTestfile.cmake required; no implicit build/configure")
    policy = json.loads(POLICY.read_text(encoding="utf-8"))
    env = dict(os.environ)
    if args.env_file:
        env = json.loads(Path(args.env_file).read_text(encoding="utf-8"))
        if not isinstance(env, dict) or not all(isinstance(k, str) and isinstance(v, str) for k, v in env.items()):
            parser.error("Environment must be a private string-to-string JSON object")
    ctest = resolve_ctest(args.ctest, build, env)
    with repository_lock(root) as coordinator:
        base = owned_directory(root, root / "test-results/regression-workflow", "MRR private regression evidence v1\n")
        run = base / (datetime.now(timezone.utc).strftime("%Y%m%dT%H%M%SZ") + "-" + args.config + "-" + uuid.uuid4().hex[:12])
        run.mkdir()
        ACTIVE_RUN = run
        print("Evidence: " + str(run), flush=True)
        tests = discover(ctest, build, args.config, env, root, run)
        failed = failed_names(args.from_result, args.config, build) if args.from_result else []
        drift = definition_drift(tests, policy, args.config, root, build)
        plan = select_tests(tests, policy, args.level, [changed_path(n) for n in args.changed], args.subsystem, args.tests, failed, drift, args.change_scope)
        guard = not drift and parallel_guard(root, policy)
        stages = schedule(tests, plan["selected"], policy, args.jobs, guard)
        estimate = timings(args.timings)
        plan.update(configuration=args.config, buildDirectory=str(build), runRequested=args.run,
                    changedPaths=args.changed, stages=stages, parallelReviewInputsMatch=guard,
                    timingSource=str(Path(args.timings).absolute()) if args.timings else None,
                    historicalSerialEstimateSeconds=sum(estimate[n] for n in plan["selected"]) if all(n in estimate for n in plan["selected"]) else None,
                    repeat=args.repeat, reason=args.reason, repeatReason=args.repeat_reason,
                    environmentFingerprint=hashlib.sha256(json.dumps(env, sort_keys=True).encode()).hexdigest(),
                    ctestVersion=subprocess.check_output([ctest, "--version"], env=env, text=True).strip())
        write_json(run / "plan.json", plan)
        print(f"{args.config}: {args.level} -> {plan['effectiveLevel']}; {len(plan['selected'])}/{len(tests)} selected", flush=True)
        for reason in plan["reasons"]:
            print("Reason: " + reason, flush=True)
        for name in plan["selected"]:
            print("SELECT " + name, flush=True)
        for row in plan["excluded"]:
            print("EXCLUDE " + row["test"] + ": " + row["reason"], flush=True)
        print("Schedule: " + json.dumps(stages), flush=True)
        print("Historical serial estimate (not a time limit): " + str(plan["historicalSerialEstimateSeconds"]), flush=True)
        if not args.run:
            return 0
        if plan["effectiveLevel"] == "full" and len(args.reason.strip()) < 12:
            raise ValueError("Complete execution requires a specific --reason, including conservative escalation")
        if drift and len(args.reason.strip()) < 12:
            raise ValueError("Executing changed/unreviewed definitions requires a specific --reason recording the definition review")
        identity = input_identity(root, policy, tests)
        write_json(run / "input-identity.private.json", identity)
        definitions = [definition_hash(t, root, build) for t in tests]
        full_key = hashlib.sha256(json.dumps([str(build), args.config, definitions, identity, plan["environmentFingerprint"], plan["ctestVersion"]], sort_keys=True).encode()).hexdigest()
        if plan["effectiveLevel"] == "full":
            previous = [p for p in coordinator.glob("full-pass-*.json") if json.loads(p.read_text(encoding="utf-8"))["key"] == full_key]
            if previous and len(args.repeat_reason.strip()) < 12:
                raise ValueError("An identical complete suite already passed. Use targeted tests or state the actual --repeat-reason")
        started = time.perf_counter()
        if any(s["jobs"] > 1 for s in stages) and not parallel_guard(root, policy):
            raise RuntimeError("Reviewed parallel inputs changed after planning; replan serially")
        actual = execute(ctest, build, args.config, env, root, run, stages, tests, args.repeat)
        stable = identity == input_identity(root, policy, tests)
        ok = stable and all(s["exitCode"] == 0 and all(r["status"] == "passed" for r in s["results"].values()) for s in actual)
        result = {"configuration": args.config, "buildDirectory": str(build), "requestedLevel": args.level,
                  "effectiveLevel": plan["effectiveLevel"], "selected": plan["selected"], "excluded": plan["excluded"],
                  "stages": actual, "seconds": time.perf_counter() - started, "inputsStable": stable,
                  "elapsedTotalSeconds": time.perf_counter() - overall_start,
                  "reason": args.reason, "selectionReasons": plan["reasons"],
                  "passed": ok if actual else None,
                  "outcome": ("PASS" if ok else "FAIL_OR_INCOMPLETE") if actual else "NO_CASES_TO_RERUN",
                  "scope": "FULL_CONFIGURED_SUITE" if plan["effectiveLevel"] == "full" else "TARGETED_ONLY",
                  "evidence": str(run), "buildFreshness": "Existing binaries identified; wrapper does not build or assert source-to-binary freshness"}
        write_json(run / "result.json", result)
        if ok and plan["effectiveLevel"] == "full":
            write_json(coordinator / ("full-pass-" + run.name + ".json"), {"key": full_key, "result": str(run / "result.json")})
        print(f"Result: {result['outcome']} ({result['scope']}); {result['seconds']:.3f}s; {run / 'result.json'}", flush=True)
        return 0 if ok else 1


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except (ValueError, OSError, RuntimeError, KeyError, json.JSONDecodeError) as error:
        if ACTIVE_RUN is not None:
            write_json(ACTIVE_RUN / "incomplete.json", {"outcome": "REFUSED_OR_INCOMPLETE", "error": str(error),
                                                       "stagesPreserved": [p.name for p in ACTIVE_RUN.glob("*.result.json")]})
        print("Regression workflow refused/incomplete: " + str(error), file=sys.stderr)
        raise SystemExit(2)
    except KeyboardInterrupt:
        if ACTIVE_RUN is not None:
            write_json(ACTIVE_RUN / "incomplete.json", {"outcome": "INTERRUPTED", "passed": False,
                                                       "stagesPreserved": [p.name for p in ACTIVE_RUN.glob("*.result.json")]})
        raise SystemExit(130)

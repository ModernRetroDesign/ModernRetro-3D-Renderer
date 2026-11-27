#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Owned Home-to-library lifecycle check; no media, saves, or external project data."""
import argparse
from datetime import datetime, timezone
import hashlib
import json
from pathlib import Path
import subprocess
import uuid


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--app", type=Path, required=True)
    parser.add_argument("--work", type=Path, required=True)
    args = parser.parse_args()
    root = args.work.resolve() / (datetime.now(timezone.utc).strftime("%Y%m%dT%H%M%SZ-") + uuid.uuid4().hex[:8])
    preferences = root / "interface"
    preferences.mkdir(parents=True, exist_ok=False)
    (preferences / "ui.json").write_text(json.dumps(dict(format="mrr-ui-preferences", version=1, scale=1.0,
        theme=0, locale="en", largeTargets=False, reducedMotion=True, setupComplete=True, setupStep=0,
        localDiagnostics=False, gamepadMenu=False, libraryDirectory="", projectDirectory="")), encoding="utf-8")
    command = [str(args.app.resolve()), "--experience-library-transition", str(root)]
    result = {"format": "mrr-private-startup-report", "version": 1, "command": command,
              "appSha256": hashlib.sha256(args.app.read_bytes()).hexdigest(), "commercialMedia": False}
    try:
        result["invalidRootCases"] = []
        rejected_project = root / "rejected-project"
        rejected_saves = root / "rejected-saves"
        for index, options in enumerate([
            ["--project-root", str(rejected_project), "--project-root", str(rejected_project)],
            ["--no-saves", "--save-root", str(rejected_saves)],
            ["--save-root", str(rejected_saves), "--no-saves"],
            ["--project-root", str(rejected_project), "--smoke", "--smoke"],
            ["--project-root", str(rejected_project), "--smoke", "--nes-demo"],
            ["--project-root", str(rejected_project), "--nes-demo", "--smoke"],
        ]):
            with (root / f"invalid-roots-{index}.log").open("x", encoding="utf-8") as log:
                rejected = subprocess.run([str(args.app.resolve()), *options], stdout=log, stderr=subprocess.STDOUT, timeout=15)
            result["invalidRootCases"].append({"options": options, "exitCode": rejected.returncode})
            if rejected.returncode != 2 or rejected_project.exists() or rejected_saves.exists():
                raise RuntimeError("Conflicting/duplicate roots were not rejected before private storage creation")
        with (root / "application.log").open("x", encoding="utf-8") as log:
            child = subprocess.run(command, stdout=log, stderr=subprocess.STDOUT, timeout=100)
        result["exitCode"] = child.returncode
        report = root / "transition.private.json"
        if report.exists():
            result["observation"] = json.loads(report.read_text(encoding="utf-8"))
        if child.returncode or not report.exists() or result["observation"]["status"] != "PASS":
            raise RuntimeError("Home-to-library ownership check failed; original log and observation retained")
        observation = result["observation"]
        if not observation["projectStorageReady"] or observation["gameLoaded"] or not observation["validation"]:
            raise RuntimeError("Library entry/storage/validation scope differs")
        if "Vulkan validation error" in (root / "application.log").read_text(encoding="utf-8"):
            raise RuntimeError("Vulkan validation error; original log retained")
        result["status"] = "PASS"
    except Exception as error:
        result["status"] = "FAIL"
        result["error"] = str(error)
        raise
    finally:
        (root / "result.private.json").write_text(json.dumps(result, indent=2) + "\n", encoding="utf-8")
        print(root / "result.private.json")


if __name__ == "__main__":
    main()

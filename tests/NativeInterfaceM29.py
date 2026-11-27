#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Original owned NES fixture through production UI/input/update; no retail media or emulator state API."""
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
    root.mkdir(parents=True, exist_ok=False)
    preferences = root / "interface"
    preferences.mkdir(exist_ok=False)
    (preferences / "ui.json").write_text(json.dumps(dict(format="mrr-ui-preferences", version=1, scale=1.0,
        theme=0, locale="en", largeTargets=False, reducedMotion=True, setupComplete=True, setupStep=0,
        localDiagnostics=False, gamepadMenu=False, libraryDirectory="", projectDirectory="")), encoding="utf-8")
    report = root / "native-ui.private.json"
    # Exercise ordinary explicit roots before media selection. Other existing
    # launch/progress tests retain media-first option order.
    command = [str(args.app.resolve()), "--no-saves",
               "--controller-root", str(root / "controllers"), "--project-root", str(root / "projects"),
               "--state-root", str(root / "states"), "--nes-demo", "--experience-ui-acceptance", str(report),
               "--ui-preferences", str(preferences), "--display-output", "sdr"]
    result = {"format": "mrr-private-startup-report", "version": 1, "command": command,
              "appSha256": hashlib.sha256(args.app.read_bytes()).hexdigest(), "commercialMedia": False}
    try:
        with (root / "application.log").open("x", encoding="utf-8") as log:
            child = subprocess.run(command, stdout=log, stderr=subprocess.STDOUT, timeout=100)
        result["exitCode"] = child.returncode
        if report.exists():
            result["observation"] = json.loads(report.read_text(encoding="utf-8"))
        if child.returncode or not report.exists() or result["observation"]["status"] != "PASS":
            raise RuntimeError("Native menu/input fixture failed; original application log and observations retained")
        if "Vulkan validation error" in (root / "application.log").read_text(encoding="utf-8"):
            raise RuntimeError("Vulkan validation error; original log retained")
        observation = result["observation"]
        if observation["stateApisRequestedByTest"] != 0 or not observation["rightObservedInGame"]:
            raise RuntimeError("Original native input/state scope observation differs")
        if observation["finalObservedSourceFrame"] <= observation["initialObservedSourceFrame"]:
            raise RuntimeError("Original source did not continue")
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

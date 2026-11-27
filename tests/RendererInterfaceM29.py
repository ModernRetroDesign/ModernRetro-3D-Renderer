#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Actual owned Vulkan UI/readback and fresh-process preference checks; no emulator or private game media."""
import argparse
from datetime import datetime, timezone
import hashlib
import json
import os
from pathlib import Path
import subprocess
import uuid


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--viewer", type=Path, required=True)
    parser.add_argument("--work", type=Path, required=True)
    args = parser.parse_args()
    root = args.work.resolve() / (datetime.now(timezone.utc).strftime("%Y%m%dT%H%M%SZ-") + uuid.uuid4().hex[:8])
    root.mkdir(parents=True, exist_ok=False)
    env = dict(os.environ)
    env["VK_LOADER_LAYERS_DISABLE"] = "~implicit~"
    env["VK_LAYER_VALIDATE_SYNC"] = "1"
    result = {"format": "mrr-private-startup-report", "version": 1,
              "scope": "M29 actual primary UI/palette readback with owned SDL events; not physical keys/gamepad, every widget, screen reader or physical-display contrast",
              "viewerSha256": hashlib.sha256(args.viewer.read_bytes()).hexdigest(), "nativeCalls": 0, "cases": []}
    try:
        for theme in (1, 2):
            for scale in (1.0, 1.25, 1.5, 2.0):
                case = root / f"theme-{theme}-scale-{scale}"
                prefs = case / "preferences"
                prefs.mkdir(parents=True, exist_ok=False)
                locale = "es" if scale >= 1.5 else "en"
                values = dict(format="mrr-ui-preferences", version=1, scale=scale, theme=theme, locale=locale,
                              largeTargets=True, reducedMotion=True, gamepadMenu=False, setupComplete=True,
                              setupStep=0, localDiagnostics=False, libraryDirectory="", projectDirectory="")
                (prefs / "ui.json").write_text(json.dumps(values), encoding="utf-8")
                expected = 1.5 if scale == 1.25 else 1.25
                for restart in (False, True):
                    label = "restart" if restart else "edit"
                    report = case / (label + ".private.json")
                    command = [str(args.viewer.resolve()), "--renderer-interface-probe", str(report), str(prefs),
                               "--validation", "--no-cache", "--display-output", "sdr"]
                    if restart:
                        command.insert(-2, "--read-only-ui")
                    with (case / (label + ".log")).open("x", encoding="utf-8") as log:
                        child = subprocess.run(command, env=env, stdout=log, stderr=subprocess.STDOUT, timeout=60)
                    row = {"theme": theme, "requestedScale": scale, "locale": locale, "restart": restart,
                           "exitCode": child.returncode, "report": str(report.relative_to(root))}
                    result["cases"].append(row)
                    if report.exists():
                        notes = json.loads(report.read_text(encoding="utf-8"))["notes"]
                        if "M29 actual interface GPU qualification" not in notes:
                            row["inputEnvironment"] = notes.get("M29 input environment")
                            raise RuntimeError(f"Owned interface input environment unavailable; original report retained: {report}")
                        observation = notes["M29 actual interface GPU qualification"]
                        row["observation"] = observation
                    else:
                        raise RuntimeError("Interface report absent; original child log retained")
                    if child.returncode or not observation["passed"]:
                        raise RuntimeError(f"Rendered UI case failed: {report}")
                    log_text = (case / (label + ".log")).read_text(encoding="utf-8")
                    if "Vulkan validation error" in log_text:
                        raise RuntimeError("Vulkan validation error; original log retained")
                    if observation["nativeCalls"] != 0 or observation["locale"] != locale or observation["theme"] != theme:
                        raise RuntimeError("Interface configuration/authority observation mismatch")
                    actual_requested = expected if restart else scale
                    dpi = observation["windowDisplayScale"]
                    effective = min(12.0, max(0.75, actual_requested * dpi))
                    if abs(observation["effectiveUiScale"] - effective) > 0.0001:
                        raise RuntimeError("Actual common high-DPI preference was not applied proportionally")
                    if abs(observation["fontPixelSize"] - 13.0 * effective) > 0.001 or observation["fontCount"] != 1:
                        raise RuntimeError("Actual ImGui text scale or single bounded atlas differs")
                    if any(n <= 0 or n > 4096 for n in observation["fontAtlasSize"]):
                        raise RuntimeError("Actual font atlas exceeds the qualified bound")
                    if restart and observation["scale"] != expected:
                        raise RuntimeError("Fresh process did not restore the applied scale")
                    stored = json.loads((prefs / "ui.json").read_text(encoding="utf-8"))
                    if stored["scale"] != expected or stored["locale"] != locale or stored["theme"] != theme:
                        raise RuntimeError("Applied settings file differs from reviewed fixture values")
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

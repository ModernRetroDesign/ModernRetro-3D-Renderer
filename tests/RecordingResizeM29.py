# SPDX-License-Identifier: MIT
"""Actual Vulkan resize while recording; preserves every owned result."""
import argparse
from datetime import datetime, timezone
import hashlib
import json
import os
from pathlib import Path
import subprocess
import uuid
from RendererM28 import avi, png_rgb


def need(value, message):
    if not value:
        raise RuntimeError(message)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--viewer", type=Path, required=True)
    parser.add_argument("--work", type=Path, required=True)
    args = parser.parse_args()
    root = args.work.resolve() / (datetime.now(timezone.utc).strftime("%Y%m%dT%H%M%SZ-") + uuid.uuid4().hex[:8])
    root.mkdir(parents=True, exist_ok=False)
    report = root / "resize.private.json"
    command = [str(args.viewer.resolve()), "--renderer-recording-resize-probe", str(report), str(root / "cache"),
               "--validation", "--no-cache", "--display-output", "sdr"]
    env = dict(os.environ)
    env["VK_LOADER_LAYERS_DISABLE"] = "~implicit~"
    env["VK_LAYER_VALIDATE_SYNC"] = "1"
    result = dict(format="mrr-private-startup-report", version=1, case="M29 active GPU recording resize",
                  command=command, viewerSha256=hashlib.sha256(args.viewer.read_bytes()).hexdigest(), status="FAIL")
    try:
        with (root / "viewer.log").open("x", encoding="utf-8") as log:
            child = subprocess.run(command, env=env, stdout=log, stderr=subprocess.STDOUT, timeout=90)
        result["exitCode"] = child.returncode
        need(child.returncode == 0 and report.exists(), "Actual recording-resize child failed; original evidence retained")
        observed = json.loads(report.read_text(encoding="utf-8"))["notes"]["M29 actual recording resize"]
        result["observation"] = observed
        need(observed["validation"] and observed["newExtent"] == [800, 600] and observed["framesBeforeResize"] >= 3,
             "Actual validated resize/lifecycle observation differs")
        width, height, rate, frames, pcm = avi(root / "resize.avi")
        rw, rh, reference = png_rgb(root / "reference.png")
        need((width, height, rw, rh) == (640, 480, 640, 480) and rate == 30 and not pcm,
             "Previous-size clip dimensions/clock/audio differ")
        need(len(frames) == observed["frames"] and all(frame == reference for frame in frames),
             "Actual encoded old-size pixels differ from the original reference")
        need(hashlib.sha256((root / "resize.avi").read_bytes()).hexdigest() == observed["sha256"], "Final clip integrity differs")
        text = (root / "viewer.log").read_text(encoding="utf-8")
        need(not any(s in text for s in ["Validation Error", "VUID-", "SYNC-HAZARD"]), "Vulkan validation finding")
        result["status"] = "PASS"
    except Exception as error:
        result["error"] = str(error)
        raise
    finally:
        with (root / "result.private.json").open("x", encoding="utf-8") as output:
            json.dump(result, output, indent=2)
            output.write("\n")
        print(root / "result.private.json")


if __name__ == "__main__":
    main()

#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Owned app-journal lifecycle only; no emulator, debugger, OS protection or dump capture."""
import argparse
import datetime
import hashlib
import json
from pathlib import Path
import subprocess
import uuid


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--helper", type=Path, required=True)
    parser.add_argument("--work", type=Path, required=True)
    args = parser.parse_args()
    root = args.work.resolve() / (datetime.datetime.now(datetime.timezone.utc).strftime("%Y%m%dT%H%M%SZ-") + uuid.uuid4().hex[:8])
    root.mkdir(parents=True, exist_ok=False)
    report = {"format": "mrr-diagnostic-process-evidence", "version": 1,
              "helperSha256": hashlib.sha256(args.helper.read_bytes()).hexdigest(), "emulatorExecution": False, "results": []}
    try:
        for index, (operation, previous, expected) in enumerate([
                ("clean", 4, 0), ("interrupt", 1, 23), ("clean", 2, 0), ("clean", 1, 0)]):
            command = [str(args.helper.resolve()), "--owned-session-process", str(root / "journal"), operation, str(previous)]
            result = subprocess.run(command, capture_output=True, text=True, timeout=30)
            (root / f"{index}-stdout.private.txt").write_text(result.stdout, encoding="utf-8")
            (root / f"{index}-stderr.private.txt").write_text(result.stderr, encoding="utf-8")
            report["results"].append({"operation": operation, "expectedExit": expected, "actualExit": result.returncode,
                                      "expectedPrevious": previous, "stdout": result.stdout, "stderr": result.stderr})
            if result.returncode != expected:
                raise RuntimeError(f"Owned child {index}: expected exit {expected}, got {result.returncode}")
            if json.loads(result.stdout)["previous"] != previous:
                raise RuntimeError("Prior session outcome mismatch")
        journal = root / "journal"
        if not (journal / "session-2-start.json").is_file() or (journal / "session-2-clean.json").exists():
            raise RuntimeError("Interrupted session evidence was lost or falsely marked clean")
        if len(list(journal.glob("session-*-start.json"))) != 4 or len(list(journal.glob("session-*-clean.json"))) != 3:
            raise RuntimeError("Unexpected preserved journal history")
        report["status"] = "PASS"
    except Exception as error:
        report["status"] = "FAIL"
        report["error"] = str(error)
        raise
    finally:
        (root / "result.private.json").write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
        print(root / "result.private.json")


if __name__ == "__main__":
    main()

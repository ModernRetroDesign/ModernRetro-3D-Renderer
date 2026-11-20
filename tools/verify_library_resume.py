#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Opt-in local-content integration check; never acquires or copies game data."""
import argparse
import json
from pathlib import Path
import subprocess
import uuid


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("runner", "catalog", "profiles", "output"):
        parser.add_argument("--" + name, type=Path, required=True)
    parser.add_argument("--hash", action="append", required=True)
    parser.add_argument("--firmware-root", type=Path)
    options = parser.parse_args()
    results = []
    for digest in options.hash:
        if len(digest) != 64 or any(c not in "0123456789abcdef" for c in digest):
            parser.error("Each hash must be a lowercase SHA-256")
        # Leave room for the runner's content hash and staged report directory on Windows.
        output = options.output.resolve() / uuid.uuid4().hex[:8]
        output.mkdir(parents=True)
        seed = json.loads(options.catalog.read_text())
        selected = next(e for e in seed["entries"] if e["sha256"] == digest)
        selected["status"] = "not-tested"  # Model a fresh discovery, independently of prior batches.
        seed_path = output / "input-catalog.private.json"
        seed_path.write_text(json.dumps(seed), encoding="utf-8")
        command = [str(options.runner.resolve()), "--catalog", str(seed_path),
                   "--profiles", str(options.profiles.resolve()), "--output", str(output),
                   "--run", "--hashes", digest, "--max-games-per-system", "1",
                   "--timeout", "90", "--warmup", "180", "--repeat", "1"]
        if options.firmware_root:
            command += ["--firmware-root", str(options.firmware_root.resolve())]

        def execute(label, resume=False):
            process = subprocess.run(command + (["--resume"] if resume else []),
                                     capture_output=True, text=True, timeout=180)
            (output / (label + ".log")).write_text(process.stdout + process.stderr, encoding="utf-8")
            if process.returncode:
                raise RuntimeError(f"{label} failed ({process.returncode}); inspect {output}")
            summary = json.loads((output / "batch-summary.json").read_text())
            assert summary["completed"] == 1 and len(summary["runs"]) == 1, summary
            row = summary["runs"][0]
            assert row["outcome"] == 1 and row["executed"] > 0, row
            return row

        first = execute("initial")
        resumed = execute("resume", True)
        assert first["run"] == resumed["run"], "Matching evidence should be reused"
        catalog = json.loads((output / "catalog.private.json").read_text())
        entry = next(e for e in catalog["entries"] if e["sha256"] == digest)
        assert entry["status"] == "passed", "Resume must restore the catalog status"
        report = (output / "runs" / first["system"] / digest / "reports" /
                  first["run"] / "report.json").resolve()
        report.relative_to(output)  # Only move a report generated in this check's directory.
        backup = report.with_name("report.saved.json")
        report.rename(backup)
        try:
            rerun = execute("missing-report", True)
            assert rerun["run"] != first["run"], "Missing evidence must execute again"
        finally:
            backup.rename(report)
        results.append({"sha256": digest, "reusedRun": resumed["run"],
                        "restoredStatus": entry["status"], "missingReportRerun": rerun["run"],
                        "passed": True})
    options.output.mkdir(parents=True, exist_ok=True)
    (options.output / "verification.json").write_text(json.dumps(results, indent=2))
    print(f"Resume evidence: {len(results)} real-game checks passed")


if __name__ == "__main__":
    main()

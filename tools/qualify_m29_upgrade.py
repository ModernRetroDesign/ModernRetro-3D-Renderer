# SPDX-License-Identifier: MIT
"""Reopen explicitly identified historical offline projects using independent copies.

The default creates a plan only. --run is an exclusive GPU qualification campaign,
to be registered with the regression wrapper before execution. Sources are never
opened by the viewer. No native emulator, game data or state conversion is involved.
"""
from __future__ import annotations

import argparse
from datetime import datetime, timezone
import hashlib
import json
import os
from pathlib import Path, PurePosixPath
import re
import stat
import struct
import subprocess
import uuid
import zlib

MAX_FILES = 4096
MAX_BYTES = 512 * 1024 * 1024


def need(value, message):
    if not value:
        raise ValueError(message)


def digest(path):
    result = hashlib.sha256()
    with path.open("rb") as stream:
        for block in iter(lambda: stream.read(1024 * 1024), b""):
            result.update(block)
    return result.hexdigest()


def regular(path, directory=False):
    info = path.lstat()
    need(not stat.S_ISLNK(info.st_mode) and not getattr(info, "st_file_attributes", 0) & stat.FILE_ATTRIBUTE_REPARSE_POINT,
         "Linked/reparse source or output is not supported")
    need(stat.S_ISDIR(info.st_mode) if directory else stat.S_ISREG(info.st_mode), "Unexpected filesystem object")
    if not directory:
        need(info.st_nlink == 1, "Aliased source/output is not supported")
    return info


def safe_root(path):
    path = Path(os.path.abspath(path))
    for parent in [*reversed(path.parents), path]:
        regular(parent, True)
    return path


def signature(info):
    return [info.st_dev, info.st_ino, info.st_size, info.st_mtime_ns]


def inventory(root):
    root = safe_root(root)
    files = {}
    directories = {".": signature(regular(root, True))}
    count = 0
    total = 0
    pending = [root]
    while pending:
        directory = pending.pop()
        for path in sorted(directory.iterdir()):
            info = path.lstat()
            relative = path.relative_to(root).as_posix()
            if stat.S_ISDIR(info.st_mode):
                info = regular(path, True)
                directories[relative] = signature(info)
                pending.append(path)
                need(len(directories) <= MAX_FILES, "Directory bound exceeded")
            else:
                info = regular(path)
                count += 1
                total += info.st_size
                need(count <= MAX_FILES and total <= MAX_BYTES, "Historical input bounds exceeded")
                identity = signature(info)
                sha = digest(path)
                need(identity == signature(regular(path)), "Source changed while hashing")
                files[relative] = {"identity": identity, "sha256": sha}
    return {"root": str(root), "directories": directories, "files": files, "bytes": total}


def relative_file(name):
    need(isinstance(name, str) and name and "\\" not in name and ":" not in name, "Invalid inventory path")
    path = PurePosixPath(name)
    need(not path.is_absolute() and path.as_posix() == name and all(p not in {".", ".."} for p in path.parts),
         "Escaping inventory path")
    return path


def copy_verified(source, destination):
    need(not destination.exists(), "Destination must be new")
    root = safe_root(source["root"])
    need(inventory(root) == source, "Historical baseline changed; preserve it and reject this case")
    destination.mkdir()
    for name in sorted(source["directories"], key=lambda n: (len(PurePosixPath(n).parts), n)):
        if name != ".":
            (destination / relative_file(name)).mkdir()
    for name, record in source["files"].items():
        target = destination / relative_file(name)
        original = root / name
        with original.open("rb") as incoming, target.open("xb") as outgoing:
            for block in iter(lambda: incoming.read(1024 * 1024), b""):
                outgoing.write(block)
        regular(target)
        need(digest(target) == record["sha256"], "Independent copy integrity mismatch")
        need(signature(regular(original)) == record["identity"], "Historical identity changed during copy")
    need(inventory(root) == source, "Historical source changed during copy")


def document(root, revision=None):
    if revision is None:
        revision = json.loads((root / "head.json").read_text(encoding="utf-8"))["revision"]
    need(bool(re.fullmatch(r"[a-f0-9]{64}", revision)), "Unexpected historical revision identity")
    path = root / "revisions" / (revision + ".json")
    value = json.loads(path.read_text(encoding="utf-8"))
    need(value.get("schema") == 1 and value.get("authoring", {}).get("offlineScene", {}).get("version") == 1,
         "This campaign only qualifies existing schema-1/offline-v1 projects")
    return value


def preserved_state(before, after):
    old = before["authoring"]["offlineScene"]
    new = after["authoring"]["offlineScene"]
    # The existing --smoke path deliberately appends a rendered screenshot and
    # a revision in the COPY. All old authoring and screenshot metadata survives.
    need(set(old) == set(new), "Offline authoring fields changed unexpectedly")
    for key, value in old.items():
        if key == "screenshots":
            need(new[key][:len(value)] == value and len(new[key]) > len(value),
                 "Old screenshot metadata changed or actual reopened screenshot is absent")
        else:
            need(new[key] == value, "Historical authoring field changed: " + key)
    for key, value in before["files"].items():
        need(after["files"].get(key) == value, "Historical project dependency changed: " + key)
    need({k: v for k, v in before["authoring"].items() if k != "offlineScene"}
         == {k: v for k, v in after["authoring"].items() if k != "offlineScene"}, "Other authoring data changed")


def png_reference(path):
    need(path.stat().st_size <= 16 * 1024 * 1024, "Historical PNG exceeds bound")
    data = path.read_bytes()
    need(data.startswith(b"\x89PNG\r\n\x1a\n"), "Historical screenshot is not PNG")
    at = 8
    compressed = bytearray()
    dimensions = None
    ended = False
    while at < len(data):
        need(at + 12 <= len(data), "Historical PNG chunk is truncated")
        length = struct.unpack_from(">I", data, at)[0]
        finish = at + 12 + length
        need(finish <= len(data), "Historical PNG chunk exceeds file")
        kind = data[at + 4:at + 8]
        body = data[at + 8:at + 8 + length]
        need(zlib.crc32(kind + body) & 0xffffffff == struct.unpack_from(">I", data, at + 8 + length)[0], "Historical PNG CRC mismatch")
        if kind == b"IHDR":
            need(dimensions is None and length == 13, "Historical PNG header differs")
            width, height, depth, color, compression, filtering, interlace = struct.unpack(">IIBBBBB", body)
            need(0 < width <= 4096 and 0 < height <= 4096 and depth == 8 and color == 6
                 and compression == filtering == interlace == 0, "Historical PNG output subset differs")
            dimensions = width, height
        elif kind == b"IDAT":
            compressed.extend(body)
        elif kind == b"IEND":
            need(length == 0 and finish == len(data), "Historical PNG ending differs")
            ended = True
        at = finish
    need(dimensions and ended, "Historical PNG header/end missing")
    width, height = dimensions
    extent = height * (width * 4 + 1)
    decoder = zlib.decompressobj()
    raw = decoder.decompress(compressed, extent + 1)
    need(len(raw) == extent and decoder.eof and not decoder.unused_data and not decoder.unconsumed_tail,
         "Historical PNG decoded extent differs")
    stride = width * 4 + 1
    need(all(raw[y * stride] == 0 for y in range(height)), "Historical PNG uses an unqualified row filter")
    pixels = b"".join(raw[y * stride + 1:(y + 1) * stride] for y in range(height))
    return {"width": width, "height": height, "readbackSha256": hashlib.sha256(pixels).hexdigest()}


def reference(root, value):
    state = value["authoring"]["offlineScene"]
    draft = hashlib.sha256(json.dumps(state["scene"], sort_keys=True, separators=(",", ":"), ensure_ascii=False).encode()).hexdigest()
    candidates = [s for s in state["screenshots"] if s.get("draft") == draft
                  and s.get("view") in {"fresh-process offline scene", "owned offline replacement"}]
    need(candidates, "No historical source-bound owned screenshot for this draft")
    shot = candidates[-1]
    file = value["files"][shot["file"]]
    blob = root / "blobs" / file["sha256"]
    need(digest(blob) == file["sha256"] and blob.stat().st_size == file["bytes"], "Historical screenshot dependency mismatch")
    pixels = png_reference(blob)
    need((pixels["width"], pixels["height"]) == (shot["width"], shot["height"]), "Historical screenshot dimensions differ")
    return {**pixels, "draftSha256": draft, "pngSha256": file["sha256"], "capture": shot["capture"]}


def validate_baseline(value):
    need(value.get("format") == "mrr-private-startup-report" and value.get("version") == 1
         and value.get("case") == "M29 historical owned offline upgrade baseline", "Unexpected private baseline")
    cases = value.get("cases")
    need(isinstance(cases, list) and 1 <= len(cases) <= 8, "Bounded explicit cases required")
    labels = set()
    total = 0
    for case in cases:
        label = case.get("label", "")
        need(bool(re.fullmatch(r"[a-z0-9-]{1,48}", label)) and label not in labels, "Invalid/duplicate case label")
        labels.add(label)
        need(case.get("ownedFixture") is True, "Commercial and user-data sources are outside this campaign")
        source = case["inventory"]
        for name in source["files"]:
            relative_file(name)
        total += source["bytes"]
        need(total <= MAX_BYTES, "Aggregate historical input bound exceeded")
    return cases


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--baseline", type=Path, required=True)
    parser.add_argument("--viewer", type=Path, required=True)
    parser.add_argument("--work", type=Path, required=True)
    parser.add_argument("--config", choices=["Release", "Debug"], required=True)
    parser.add_argument("--run", action="store_true")
    args = parser.parse_args()
    baseline = json.loads(args.baseline.read_text(encoding="utf-8"))
    cases = validate_baseline(baseline)
    viewer = args.viewer.absolute()
    regular(viewer)
    originals = []
    references = []
    for case in cases:
        source = case["inventory"]
        need(inventory(source["root"]) == source, "Historical file/identity baseline changed")
        original = document(Path(source["root"]), case.get("restoreRevision"))
        originals.append(original)
        references.append(reference(Path(source["root"]), original))
    if not args.run:
        print(json.dumps({"scope": "PLAN_ONLY; no viewer process or data copies", "cases": [c["label"] for c in cases],
                          "bytes": sum(c["inventory"]["bytes"] for c in cases), "viewerSha256": digest(viewer),
                          "references": references, "configuration": args.config,
                          "limits": "Owned historical offline schema1/v1 only; other migration families remain separate"}, indent=2))
        return 0
    args.work.mkdir(parents=True, exist_ok=True)
    work = safe_root(args.work)
    for case in cases:
        original = Path(case["inventory"]["root"])
        need(not work.is_relative_to(original) and not original.is_relative_to(work), "Output must be separate from historical sources")
    run = work / (datetime.now(timezone.utc).strftime("%Y%m%dT%H%M%SZ-") + uuid.uuid4().hex[:8])
    run.mkdir()
    result = {"format": "mrr-private-startup-report", "version": 1, "case": "M29 historical offline upgrade",
              "baselineSha256": digest(args.baseline), "viewerSha256": digest(viewer), "configuration": args.config,
              "cases": [], "status": "FAIL"}
    try:
        for index, (case, before, expected) in enumerate(zip(cases, originals, references)):
            source = case["inventory"]
            folder = run / case["label"]
            folder.mkdir()
            project = folder / "project"
            copy_verified(source, project)
            preferences = run / ("u" + str(index))
            preferences.mkdir()
            reports = set(project.glob("offline-verification*.json"))
            # Ordinary viewer options, not the separate renderer-probe grammar.
            # Debug requests validation through its existing build configuration.
            # Release records its actual validation state rather than claiming it.
            command = [str(viewer), "--project", str(project), "--smoke",
                       "--ui-preferences", str(preferences), "--display-output", "sdr"]
            if case.get("restoreRevision"):
                command.extend(["--restore-revision", case["restoreRevision"]])
            with (folder / "viewer.log").open("x", encoding="utf-8") as log:
                child = subprocess.run(command, cwd=folder, stdout=log, stderr=subprocess.STDOUT, timeout=120)
            item = {"label": case["label"], "command": command, "exitCode": child.returncode}
            result["cases"].append(item)
            need(child.returncode == 0, "Copied historical project failed to open; original log retained")
            new_reports = set(project.glob("offline-verification*.json")) - reports
            need(len(new_reports) == 1, "Expected one actual new offline render report")
            report = json.loads(new_reports.pop().read_text(encoding="utf-8"))
            need(report["status"] == "passed" and report["nativeExecutionCalls"] == report["nativeStateCalls"] == 0,
                 "Actual renderer-only output is required")
            need(args.config != "Debug" or report["validation"], "Available Debug validation must be active")
            need(report["readbackSha256"] == expected["readbackSha256"]
                 and (report["width"], report["height"]) == (expected["width"], expected["height"])
                 and report["capture"] == expected["capture"], "Historical source-bound PNG pixels differ")
            log = (folder / "viewer.log").read_text(encoding="utf-8")
            need(not any(s in log for s in ["Validation Error", "VUID-", "SYNC-HAZARD"]), "Vulkan validation finding")
            preserved_state(before, document(project))
            for name, record in source["files"].items():
                if PurePosixPath(name).parts[0] in {"blobs", "revisions", "manual", "autosaves"}:
                    need(digest(project / name) == record["sha256"], "Old immutable history/blob changed in copy")
            item.update(status="PASS", originalAuthoringPreserved=True, immutableHistoryPreserved=True,
                        readback=report, historicalPngReference=expected,
                        oldScreenshotCount=len(before["authoring"]["offlineScene"]["screenshots"]))
        result["status"] = "PASS"
    except Exception as error:
        result["error"] = str(error)
        raise
    finally:
        result["sourceRevalidation"] = []
        for case in cases:
            check = {"label": case["label"], "unchanged": False}
            try:
                check["unchanged"] = inventory(case["inventory"]["root"]) == case["inventory"]
            except Exception as error:
                check["error"] = str(error)
            result["sourceRevalidation"].append(check)
        result["historicalSourcesUnchanged"] = all(c["unchanged"] for c in result["sourceRevalidation"])
        if not result["historicalSourcesUnchanged"]:
            result["status"] = "FAIL"
        with (run / "result.private.json").open("x", encoding="utf-8") as output:
            json.dump(result, output, indent=2)
            output.write("\n")
        print(run / "result.private.json")
    need(result["status"] == "PASS", "Historical preservation or open check failed")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

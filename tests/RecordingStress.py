#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Exclusive owned recorder campaigns with streaming independent AVI validation."""
import argparse
import array
from datetime import datetime, timezone
import hashlib
import json
from pathlib import Path
import struct
import subprocess
import sys
import time
import uuid


def need(value, message):
    if not value:
        raise RuntimeError(message)


def sha(path):
    with path.open("rb") as stream:
        return hashlib.file_digest(stream, "sha256").hexdigest()


def chunks(stream, begin, end):
    at = begin
    while at < end:
        need(at + 8 <= end, "Truncated AVI chunk header")
        stream.seek(at)
        header = stream.read(8)
        need(len(header) == 8, "Missing AVI chunk header")
        kind, count = struct.unpack("<4sI", header)
        first, last = at + 8, at + 8 + count
        need(last <= end, "AVI chunk escapes parent")
        yield kind, at, first, last
        at = last + (count & 1)
    need(at == end, "AVI padding/trailing extent differs")


def payload(stream, begin, end, maximum=1024 * 1024):
    need(end - begin <= maximum, "AVI bounded payload exceeds its qualified size")
    stream.seek(begin)
    data = stream.read(end - begin)
    need(len(data) == end - begin, "Truncated AVI payload")
    return data


def image_sha(width, height, marker):
    pitch = (width * 3 + 3) & ~3
    result = hashlib.sha256()
    for y in reversed(range(height)):
        row = bytearray(pitch)
        for x in range(width):
            row[x * 3:x * 3 + 3] = bytes([203 if marker else 29, y % 251, x % 251])
        result.update(row)
    return result.hexdigest()


def avi(path, observation, mode):
    size = path.stat().st_size
    need(size <= observation["maximumBytes"], "Actual recording exceeds configured maximum bytes")
    width, height, rate = (observation[k] for k in ["width", "height", "rate"])
    need(rate in {30, 60} and 0 < width <= 1920 and 0 < height <= 1080, "Qualified recording configuration differs")
    expected_images = {image_sha(width, height, False): False, image_sha(width, height, True): True}
    main = None
    streams = []
    positions = []
    index = []
    frames = audio_frames = silence = 0
    video_marker = audio_marker = None
    with path.open("rb") as source:
        header = source.read(12)
        need(len(header) == 12 and header[:4] == b"RIFF" and header[8:12] == b"AVI "
             and struct.unpack_from("<I", header, 4)[0] + 8 == size, "Final RIFF/AVI extent differs")
        need(b"MRR_PRIVATE_RECORDING" in source.read(65536), "Recording privacy marker is missing")
        for kind, _, begin, end in chunks(source, 12, size):
            if kind == b"LIST":
                source.seek(begin)
                category = source.read(4)
                if category == b"hdrl":
                    for key, _, first, last in chunks(source, begin + 4, end):
                        if key == b"avih":
                            main = payload(source, first, last)
                        elif key == b"LIST":
                            source.seek(first)
                            need(source.read(4) == b"strl", "Unexpected AVI stream list")
                            streams.append({tag: payload(source, a, b) for tag, _, a, b in chunks(source, first + 4, last)})
                elif category == b"movi":
                    for tag, position, first, last in chunks(source, begin + 4, end):
                        positions.append((tag, position - begin, last - first))
                        if tag == b"00db":
                            body = payload(source, first, last, 1920 * 1080 * 3 + 1080 * 3)
                            need(len(body) == ((width * 3 + 3) & ~3) * height, "Actual BGR24 frame extent differs")
                            checksum = hashlib.sha256(body).hexdigest()
                            need(checksum in expected_images, "Recorded pixels differ from exact owned source image")
                            changed = expected_images[checksum]
                            need(changed or video_marker is None, "Video marker reverted unexpectedly")
                            if changed and video_marker is None:
                                video_marker = frames / rate
                            frames += 1
                        elif tag == b"01wb":
                            body = payload(source, first, last, 6400)
                            samples = array.array("h")
                            samples.frombytes(body)
                            if sys.byteorder != "little":
                                samples.byteswap()
                            need(len(samples) == (48000 // rate) * 2, "PCM block extent differs")
                            for left, right in zip(samples[::2], samples[1::2]):
                                need(left == right and left in {0, 8192, -8192}, "Recorded PCM differs from owned source/explicit silence")
                                if left < 0 and audio_marker is None:
                                    audio_marker = audio_frames / 48000
                                if left > 0:
                                    need(audio_marker is None, "PCM marker reverted unexpectedly")
                                silence += left == 0
                                audio_frames += 1
                        else:
                            raise RuntimeError("Unexpected recorded media chunk")
                else:
                    need(category == b"INFO", "Unexpected AVI top-level list")
            elif kind == b"idx1":
                raw = payload(source, begin, end)
                need(len(raw) % 16 == 0, "AVI index extent differs")
                for tag, flags, offset, count in struct.iter_unpack("<4sIII", raw):
                    need(flags == (0x10 if tag == b"00db" else 0), "AVI keyframe flags differ")
                    index.append((tag, offset, count))
            else:
                raise RuntimeError("Unexpected AVI top-level chunk")
    need(index == positions and main is not None and streams, "AVI index/required headers differ")
    vh, vf = streams[0][b"strh"], streams[0][b"strf"]
    need(vh[:4] == b"vids" and struct.unpack_from("<ii", vf, 4) == (width, height)
         and struct.unpack_from("<H", vf, 14)[0] == 24 and struct.unpack_from("<I", vf, 16)[0] == 0,
         "Video stream dimensions/codec differ")
    scale, actual_rate = struct.unpack_from("<II", vh, 20)
    need(actual_rate == rate * scale and rate in {30, 60}, "Actual video clock differs")
    need(frames == observation["statistics"]["frames"] == struct.unpack_from("<I", vh, 32)[0]
         == struct.unpack_from("<I", main, 16)[0], "Actual frame counts disagree")
    need(struct.unpack_from("<II", main, 32) == (width, height), "Main AVI dimensions differ")
    audio_expected = mode.startswith(("logical", "duration")) or mode == "epoch"
    need(len(streams) == (2 if audio_expected else 1), "Actual stream count differs")
    if audio_expected:
        ah, af = streams[1][b"strh"], streams[1][b"strf"]
        need(ah[:4] == b"auds" and struct.unpack_from("<HHI", af) == (1, 2, 48000)
             and struct.unpack_from("<HH", af, 12) == (4, 16), "PCM stream format differs")
        need(audio_frames == struct.unpack_from("<I", ah, 32)[0] and audio_frames * rate == frames * 48000,
             "Actual audio/video extents differ")
        need(silence == observation["statistics"]["silenceFrames"], "Explicit silence accounting differs from actual PCM")
    drift = None
    if mode.startswith(("logical", "duration")):
        need(video_marker is not None and audio_marker is not None, "Actual source markers are missing")
        drift = abs(video_marker - audio_marker)
        need(drift <= 0.050, "Decoded owned A/V marker drift exceeds the unchanged 50-ms limit")
        if mode.startswith("logical"):
            need(video_marker == audio_marker == 60.0, "Controlled-clock marker boundary differs")
    need(sha(path) == observation["statistics"]["sha256"], "Finalized file integrity digest differs")
    return dict(frames=frames, audioFrames=audio_frames, silenceFrames=silence, bytes=size,
                videoMarkerSeconds=video_marker, audioMarkerSeconds=audio_marker, driftSeconds=drift,
                strictAvLimitSeconds=0.050 if drift is not None else None, indexEntries=len(index))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--child", type=Path, required=True)
    parser.add_argument("--work", type=Path, required=True)
    parser.add_argument("--mode", choices=["bounded", "duration30", "duration60", "maxsize"], required=True)
    args = parser.parse_args()
    root = args.work.absolute() / ("campaign-" + datetime.now(timezone.utc).strftime("%Y%m%dT%H%M%SZ-") + uuid.uuid4().hex[:8])
    root.mkdir(parents=True, exist_ok=False)
    modes = ["logical30", "logical60", "pressure", "epoch", "abrupt"] if args.mode == "bounded" else [args.mode]
    result = {"format": "mrr-private-startup-report", "version": 1, "case": "M29 independently decoded owned recording",
              "mode": args.mode, "childSha256": sha(args.child), "status": "FAIL", "cases": []}
    try:
        for mode in modes:
            started = time.perf_counter()
            try:
                child = subprocess.run([str(args.child.absolute()), mode, str(root)], capture_output=True, text=True,
                                       timeout=90 if args.mode == "bounded" else 300)
            except subprocess.TimeoutExpired as error:
                for label, data in [("stdout", error.stdout), ("stderr", error.stderr)]:
                    (root / (mode + "." + label + ".log")).write_bytes(data.encode() if isinstance(data, str) else data or b"")
                result["cases"].append(dict(mode=mode, exitCode="TIMEOUT", wallSeconds=time.perf_counter() - started))
                raise
            (root / (mode + ".stdout.log")).write_text(child.stdout, encoding="utf-8")
            (root / (mode + ".stderr.log")).write_text(child.stderr, encoding="utf-8")
            item = dict(mode=mode, exitCode=child.returncode, wallSeconds=time.perf_counter() - started)
            result["cases"].append(item)
            paths = [Path(s.strip()) for s in child.stdout.splitlines() if s.strip().endswith(".private.json")]
            need(len(paths) == 1 and paths[0].resolve().is_relative_to(root.resolve()), "Expected one confined child-specific recording report")
            report = json.loads(paths[0].read_text(encoding="utf-8"))
            item["childReport"] = report
            if mode == "abrupt":
                folder = paths[0].parent
                need(child.returncode == 23 and report["status"] == "EXPECTED_INTERRUPTION", "Owned safe-boundary interruption differs")
                need(not (folder / "clip.avi").exists() and not (folder / "clip.avi.session.json").exists(),
                     "Interrupted process published a final clip or success metadata")
                stages = list(folder.glob("*.partial"))
                need(stages and all(p.stat().st_size > 0 for p in stages), "Closed interrupted-stage evidence is absent")
                item["retainedPartials"] = [{"file": p.name, "bytes": p.stat().st_size, "sha256": sha(p)} for p in stages]
            else:
                need(child.returncode == 0 and report["status"] == "PASS", "Owned recorder child failed; original evidence retained")
                item["independentDecode"] = avi(paths[0].parent / "clip.avi", report["observation"], mode)
                metadata = json.loads((paths[0].parent / "clip.avi.session.json").read_text(encoding="utf-8"))
                need(metadata["format"] == "mrr-private-recording-session" and metadata["frames"] == item["independentDecode"]["frames"]
                     and not metadata["nativeStatesUsed"] and not metadata["upstreamChanges"], "Recorded session metadata/scope differs")
            item["status"] = "PASS"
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

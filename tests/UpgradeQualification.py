# SPDX-License-Identifier: MIT
"""Owned filesystem/metadata contracts for the historical upgrade driver; no GPU or emulator."""
import copy
import importlib.util
import json
import hashlib
from pathlib import Path
import tempfile
import struct
import unittest
import zlib

spec = importlib.util.spec_from_file_location("upgrade", Path(__file__).resolve().parents[1] / "tools/qualify_m29_upgrade.py")
upgrade = importlib.util.module_from_spec(spec)
spec.loader.exec_module(upgrade)


class HistoricalUpgrade(unittest.TestCase):
    def setUp(self):
        # Retain owned fixtures, including failed cases, for inspection.
        self.root = Path(tempfile.mkdtemp(prefix="mrr-owned-upgrade-contract-"))
        self.source = self.root / "old-project"
        self.source.mkdir()
        (self.source / "blobs").mkdir()
        (self.source / "blobs" / "original").write_bytes(b"original owned authoring bytes")
        self.baseline = upgrade.inventory(self.source)

    def test_copy_is_new_independent_and_source_is_unchanged(self):
        target = self.root / "new-copy"
        upgrade.copy_verified(self.baseline, target)
        self.assertEqual(upgrade.inventory(self.source), self.baseline)
        self.assertNotEqual((self.source / "blobs/original").stat().st_ino, (target / "blobs/original").stat().st_ino)
        self.assertEqual((target / "blobs/original").read_bytes(), b"original owned authoring bytes")
        with self.assertRaisesRegex(ValueError, "Destination must be new"):
            upgrade.copy_verified(self.baseline, target)

    def test_changed_baseline_is_rejected_before_any_copy(self):
        (self.source / "blobs/original").write_bytes(b"changed owned bytes")
        target = self.root / "rejected"
        with self.assertRaisesRegex(ValueError, "baseline changed"):
            upgrade.copy_verified(self.baseline, target)
        self.assertFalse(target.exists())

    def test_traversal_is_rejected(self):
        for name in ["../escape", "/absolute", "C:/absolute", "a/../b", "a\\b", "a//b", "./a"]:
            with self.subTest(name=name), self.assertRaises(ValueError):
                upgrade.relative_file(name)

    def test_new_screenshot_preserves_all_old_state_and_dependencies(self):
        before = {"files": {"private/original": {"sha256": "a" * 64}}, "authoring": {
            "other": {"preserve": True}, "offlineScene": {"version": 1, "scene": {"camera": "original"},
                "reviews": [{"note": "owned review"}], "screenshots": [{"sha256": "b" * 64}]}}}
        after = copy.deepcopy(before)
        after["authoring"]["offlineScene"]["screenshots"].append({"sha256": "c" * 64})
        upgrade.preserved_state(before, after)
        for category in ["reviews", "scene", "screenshots"]:
            changed = copy.deepcopy(after)
            changed["authoring"]["offlineScene"][category] = []
            with self.subTest(category=category), self.assertRaises(ValueError):
                upgrade.preserved_state(before, changed)
        changed = copy.deepcopy(after)
        changed["files"].clear()
        with self.assertRaisesRegex(ValueError, "dependency changed"):
            upgrade.preserved_state(before, changed)

    def test_no_owned_marker_or_duplicate_label_is_not_accepted(self):
        case = {"label": "original", "ownedFixture": True, "inventory": self.baseline}
        baseline = {"format": "mrr-private-startup-report", "version": 1,
                    "case": "M29 historical owned offline upgrade baseline", "cases": [case]}
        self.assertEqual(upgrade.validate_baseline(baseline), [case])
        changed = copy.deepcopy(baseline)
        changed["cases"][0]["ownedFixture"] = False
        with self.assertRaises(ValueError):
            upgrade.validate_baseline(changed)
        changed = copy.deepcopy(baseline)
        changed["cases"].append(copy.deepcopy(case))
        with self.assertRaisesRegex(ValueError, "duplicate case"):
            upgrade.validate_baseline(changed)

    def test_historical_png_reference_checks_exact_rgba_crc_and_extent(self):
        def chunk(kind, body):
            return struct.pack(">I", len(body)) + kind + body + struct.pack(">I", zlib.crc32(kind + body) & 0xffffffff)
        rgba = bytes([23, 41, 79, 255, 89, 101, 111, 255])
        data = b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", 2, 1, 8, 6, 0, 0, 0))
        data += chunk(b"IDAT", zlib.compress(b"\0" + rgba)) + chunk(b"IEND", b"")
        target = self.root / "owned.png"
        target.write_bytes(data)
        self.assertEqual(upgrade.png_reference(target), {"width": 2, "height": 1,
                         "readbackSha256": hashlib.sha256(rgba).hexdigest()})
        broken = bytearray(data)
        broken[29] ^= 1
        target.write_bytes(broken)
        with self.assertRaisesRegex(ValueError, "CRC"):
            upgrade.png_reference(target)
        target.write_bytes(data[:-1])
        with self.assertRaisesRegex(ValueError, "truncated|exceeds"):
            upgrade.png_reference(target)


if __name__ == "__main__":
    unittest.main()

#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Contracts for the test orchestrator; never substitutes for native regression."""
from contextlib import redirect_stdout
import copy
import importlib.util
import io
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile
from types import SimpleNamespace
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
import regression as r


def test(name, **props):
    return {"name": name, "command": ["owned-test"],
            "properties": [{"name": k, "value": v} for k, v in props.items()]}


class Selection(unittest.TestCase):
    def setUp(self):
        self.policy = json.loads(r.POLICY.read_text(encoding="utf-8"))
        self.tests = [test(n) for n in self.policy["reviewedTests"]]

    def choose(self, level="quick", **kwargs):
        return r.select_tests(self.tests, self.policy, level, **kwargs)

    def test_cache_change_selects_cpu_and_actual_gpu_contract(self):
        p = self.choose(changes=["src/presentation/PipelineCache.cpp"])
        self.assertEqual(set(p["selected"]), {"renderer_pipeline_cache", "renderer_startup", "renderer_m28_cache"})
        self.assertEqual(p["effectiveLevel"], "quick")

    def test_audio_includes_original_and_recorded_audio_not_just_units(self):
        p = self.choose(changes=["src/audio/AudioEngine.cpp"])
        self.assertTrue({"audio", "audio_output", "audio_native", "vulkan_audio", "renderer_m28_recording_hdr", "vulkan_cinematic"}.issubset(p["selected"]))
        self.assertNotIn("remaster_project_performance", p["selected"])

    def test_project_benchmark_is_not_omitted_for_speed(self):
        p = self.choose(changes=["src/project/RemasterProject.cpp"])
        self.assertIn("remaster_project_performance", p["selected"])
        self.assertIn("vulkan_project_native", p["selected"])

    def test_storage_boundary_and_native_change_escalate(self):
        for path in ["src/project/ProjectIo.cpp", "adapters/ares/NativePs1.cpp", "CMakeLists.txt", "tools/release_package.py"]:
            with self.subTest(path=path):
                p = self.choose(changes=[path])
                self.assertEqual(len(p["selected"]), len(self.tests))
                self.assertEqual(p["effectiveLevel"], "full")

    def test_unknown_change_fails_conservatively(self):
        p = self.choose(changes=["new-area/new-implementation.cpp"])
        self.assertEqual(set(p["selected"]), {t["name"] for t in self.tests})

    def test_changed_definition_is_included_without_automatic_full_run(self):
        p = self.choose(changes=["src/presentation/PipelineCache.cpp"], definition_changes=["character"])
        self.assertEqual(p["effectiveLevel"], "quick")
        self.assertIn("character", p["selected"])
        self.assertNotIn("remaster_project_performance", p["selected"])
        before = test("character", TIMEOUT=30, COST=1)
        after = test("character", TIMEOUT=31, COST=1)
        self.assertNotEqual(r.definition_hash(before, ROOT, ROOT), r.definition_hash(after, ROOT, ROOT))
        cost_only = test("character", TIMEOUT=30, COST=100)
        self.assertEqual(r.definition_hash(before, ROOT, ROOT), r.definition_hash(cost_only, ROOT, ROOT))

    def test_new_live_test_is_not_silently_missed_even_if_name_matches(self):
        self.tests.append(test("vulkan_new_future_test", LABELS=["gpu"]))
        p = self.choose(changes=["src/presentation/PipelineCache.cpp"])
        self.assertEqual(p["effectiveLevel"], "quick")
        self.assertIn("vulkan_new_future_test", p["selected"])
        self.assertIn("renderer_m28_cache", p["selected"])
        self.assertNotIn("remaster_project_performance", p["selected"])
        self.assertEqual(r.schedule(self.tests, p["selected"], self.policy, 2, True)[-1]["jobs"], 1)

    def test_reviewed_text_in_shared_application_source_stays_targeted(self):
        p = self.choose(changes=["src/application/Main.cpp", "assets/ui/locales/es.json"], change_scope="ui-text")
        self.assertEqual(p["effectiveLevel"], "quick")
        self.assertEqual(set(p["selected"]), {"ui_experience", "local_only_policy"})
        self.assertEqual(p["changeScope"], "ui-text")
        self.assertIn("human translation", p["changeScopeLimit"])

    def test_reviewed_layout_includes_actual_navigation_and_gpu_ui(self):
        p = self.choose(changes=["src/application/ApplicationUi.cpp"], change_scope="ui-layout")
        self.assertEqual(set(p["selected"]), {"ui_experience", "ui_navigation", "renderer_m29_interface", "local_only_policy"})
        self.assertEqual(p["effectiveLevel"], "quick")
        self.assertNotIn("renderer_m29_native_input", p["selected"])

    def test_missing_required_cosmetic_check_refuses_reduced_coverage(self):
        self.tests = [t for t in self.tests if t["name"] != "local_only_policy"]
        with self.assertRaisesRegex(ValueError, "Required named tests absent"):
            self.choose(changes=["src/application/Main.cpp"], change_scope="ui-text")

    def test_ui_scope_does_not_hide_new_tests_or_definition_dependencies(self):
        self.tests.extend([test("new_ui_check", DEPENDS=["ui_navigation"]), test("new_setup", FIXTURES_SETUP=["owned"])])
        self.tests.append(test("new_consumer", FIXTURES_REQUIRED=["owned"]))
        p = self.choose(changes=["src/application/Main.cpp"], change_scope="ui-text", definition_changes=["character"])
        self.assertTrue({"new_ui_check", "ui_navigation", "new_setup", "new_consumer", "character"}.issubset(p["selected"]))
        self.assertEqual(p["effectiveLevel"], "quick")

    def test_cosmetic_scope_rejects_protected_or_unknown_changes(self):
        for scope in ("ui-text", "ui-layout"):
            for path in ("adapters/ares/NativePs1.cpp", "src/io/FilePublication.cpp", "CMakeLists.txt",
                         "tools/regression.py", "src/cinematic/MediaDecoder.cpp", "new-area/unknown.cpp"):
                with self.subTest(scope=scope, path=path), self.assertRaisesRegex(ValueError, "not eligible"):
                    self.choose(changes=[path], change_scope=scope)

    def test_ui_scope_requires_paths_and_rejects_ambiguous_diagnostic_requests(self):
        for kwargs in ({"change_scope": "ui-text"},
                       {"changes": ["src/application/Main.cpp"], "explicit": ["character"]},
                       {"changes": ["src/application/Main.cpp"], "change_scope": "unknown"},
                       {"changes": ["src/application/Main.cpp"], "subsystems": ["ui"], "change_scope": "ui-text"}):
            with self.subTest(kwargs=kwargs), self.assertRaises(ValueError):
                self.choose(**kwargs)

    def test_explicit_full_gate_is_never_reduced_by_ui_scope(self):
        self.tests.append(test("new_full_case"))
        p = self.choose("full", changes=["src/application/Main.cpp"], change_scope="ui-text")
        self.assertEqual(p["effectiveLevel"], "full")
        self.assertEqual(p["selected"], [t["name"] for t in self.tests])
        self.assertEqual(p["excluded"], [])

    def test_failed_only_diagnostics_stay_exact_with_unrelated_registration_drift(self):
        self.tests.append(test("unrelated_new_case"))
        p = self.choose("failed", failed=["ui_experience"], definition_changes=["character"])
        self.assertEqual(p["selected"], ["ui_experience"])
        self.assertEqual(p["effectiveLevel"], "failed")
        self.assertIn("unrelated_new_case", p["unknownTests"])
        self.assertTrue(any("not qualified" in row for row in p["reasons"]))
        with self.assertRaises(ValueError):
            self.choose("failed", failed=["ui_experience"], changes=["src/io/FilePublication.cpp"])

    def test_cli_refuses_unreviewed_cosmetic_scope_before_discovery(self):
        with patch.object(r, "discover") as discovery, redirect_stdout(io.StringIO()), patch("sys.stderr", new=io.StringIO()):
            with self.assertRaises(SystemExit) as failure:
                r.main(["--build-dir", "unused", "--config", "Release", "--level", "quick",
                        "--change-scope", "ui-text", "--changed", "src/application/Main.cpp"])
            self.assertEqual(failure.exception.code, 2)
            discovery.assert_not_called()

    def test_subsystem_transitive_integration(self):
        p = self.choose("subsystem", subsystems=["recording"])
        self.assertTrue({"audio", "cinematic", "audio_output", "renderer_m28_recording_hdr", "renderer_m28_photo"}.issubset(p["selected"]))
        self.assertTrue({"recording_io_failure", "recording_m29_boundaries", "recording_m29_duration30",
                         "recording_m29_duration60", "recording_m29_maxsize", "renderer_m29_recording_resize"}.issubset(p["selected"]))
        self.assertIn("cinematics", p["subsystems"])

    def test_localization_does_not_invent_catalog_or_accessibility_coverage(self):
        for group in ["localization", "accessibility"]:
            p = self.choose("subsystem", subsystems=[group])
            self.assertIn("enhanced2d", p["selected"])
            self.assertRegex(p["coverageLimits"][group], r"\b(?:not|No)\b")

    def test_m29_diagnostics_keep_privacy_publication_and_project_obligations(self):
        p = self.choose(changes=["src/experience/LocalDiagnostics.cpp"])
        self.assertTrue({"ui_experience", "ui_navigation", "diagnostics_process", "file_publication",
                         "file_publication_processes", "release_packaging", "emulator_scope",
                         "remaster_project_performance"}.issubset(p["selected"]))

    def test_m29_catalog_changes_select_real_catalog_and_navigation_tests(self):
        p = self.choose(changes=["assets/ui/locales/es.json"])
        self.assertTrue({"ui_experience", "ui_navigation", "diagnostics_process", "renderer_m29_interface",
                         "renderer_m29_native_input", "renderer_m29_library_transition", "upgrade_workflow",
                         "renderer_m29_upgrade"}.issubset(p["selected"]))
        self.assertIn("No human", self.choose("subsystem", subsystems=["localization"])["coverageLimits"]["localization"])

    def test_m29_new_ui_and_journal_cases_never_get_parallel_permission(self):
        names = ["ui_experience", "ui_navigation", "diagnostics_process", "renderer_m29_interface",
                 "renderer_m29_native_input", "renderer_m29_library_transition", "upgrade_workflow", "renderer_m29_upgrade",
                 "recording_io_failure", "recording_m29_boundaries", "recording_m29_duration30", "recording_m29_duration60",
                 "recording_m29_maxsize", "renderer_m29_recording_resize"]
        self.assertFalse(set(names).intersection(self.policy["parallelReviewedTests"]))
        selected = [test(n) for n in names]
        stages = r.schedule(selected, names, self.policy, 2, True)
        self.assertTrue(all(stage["jobs"] == 1 for stage in stages))

    def test_unknown_subsystem_and_empty_selection_are_errors(self):
        with self.assertRaises(ValueError):
            self.choose(subsystems=["typo"])
        with self.assertRaises(ValueError):
            self.choose()

    def test_full_includes_every_live_test(self):
        p = self.choose("full")
        self.assertEqual(len(p["selected"]), len(self.tests))
        self.assertEqual(p["excluded"], [])

    def test_no_expensive_performance_in_unrelated_quick_selection(self):
        p = self.choose(changes=["src/scene/Display.cpp"])
        self.assertNotIn("remaster_project_performance", p["selected"])
        self.assertIn("renderer_m28_hdr", p["selected"])

    def test_fixture_and_declared_dependency_closure(self):
        tests = [test("setup", FIXTURES_SETUP=["asset"]), test("prepare"),
                 test("consumer", FIXTURES_REQUIRED=["asset"], DEPENDS=["prepare"]),
                 test("cleanup", FIXTURES_CLEANUP=["asset"])]
        self.assertEqual(r.dependency_closure({"consumer"}, {t["name"]: t for t in tests}), {"setup", "prepare", "consumer", "cleanup"})
        self.assertEqual(r.schedule(tests, [t["name"] for t in tests], self.policy, 2, True)[0]["jobs"], 1)

    def test_missing_dependency_refuses_execution(self):
        with self.assertRaises(ValueError):
            r.dependency_closure({"consumer"}, {"consumer": test("consumer", DEPENDS=["missing"])})

    def test_only_guarded_cpu_tests_overlap(self):
        policy = copy.deepcopy(self.policy)
        policy["parallelReviewedTests"] += ["gpu", "native", "benchmark", "locked"]
        tests = [test("audio"), test("character"), test("gpu", LABELS=["gpu"]),
                 test("native", LABELS=["native"]), test("benchmark", LABELS=["performance"]),
                 test("locked", RESOURCE_LOCK=["shared"])]
        stages = r.schedule(tests, [t["name"] for t in tests], policy, 2, True)
        self.assertEqual(set(stages[0]["tests"]), {"audio", "character"})
        self.assertEqual(stages[0]["jobs"], 2)
        self.assertEqual(set(stages[1]["tests"]), {"gpu", "native", "benchmark", "locked"})
        self.assertEqual(stages[1]["jobs"], 1)

    def test_changed_source_guard_and_requested_serial_mode(self):
        for jobs, guard in [(2, False), (1, True)]:
            s = r.schedule([test("audio"), test("character")], ["audio", "character"], self.policy, jobs, guard)
            self.assertEqual(len(s), 1)
            self.assertEqual(s[0]["jobs"], 1)

    def test_reviewed_policy_obligations_are_real(self):
        names = set(self.policy["reviewedTests"])
        for group in self.policy["subsystems"].values():
            self.assertTrue(set(group["quick"]).issubset(names))
        self.assertTrue(set(self.policy["parallelReviewedTests"]).issubset(names))
        for t in self.tests:
            self.assertTrue(r.test_groups(t, self.policy), t["name"])


class Evidence(unittest.TestCase):
    def test_fixed_enhanced2d_images_survive_the_next_capture(self):
        with tempfile.TemporaryDirectory(prefix="mrr-workflow-gpu-evidence-") as temporary:
            root = Path(temporary)
            build = root / "build"
            build.mkdir()
            run = root / "run"
            run.mkdir()
            folder = root / "test-results/milestone20/gpu-release"
            folder.mkdir(parents=True)
            original = b"original failed pixel evidence\x00\xff"
            image = folder / "oversized.rgba"
            image.write_bytes(original)
            t = test("vulkan_enhanced2d")
            t["properties"].append({"name": "WORKING_DIRECTORY", "value": str(root)})
            r.preserve(root, build, run, "before", [t])
            image.write_bytes(b"later successful output")
            copies = list((run / "before").rglob("oversized.rgba"))
            self.assertEqual(len(copies), 1)
            self.assertEqual(copies[0].read_bytes(), original)

    def test_fixed_report_and_ctest_history_survive_later_overwrite(self):
        with tempfile.TemporaryDirectory(prefix="mrr-workflow-fixed-") as temporary:
            root = Path(temporary)
            build = root / "build"
            (build / "Testing/Temporary").mkdir(parents=True)
            previous = build / "Testing/Temporary/LastTest.log"
            previous.write_text("original failure", encoding="utf-8")
            report = build / "fixed.private.json"
            report.write_text('{"failed":true}', encoding="utf-8")
            run = root / "run"
            run.mkdir()
            t = test("owned")
            t["command"] = ["owned", "--report", str(report)]
            r.preserve(root, build, run, "before", [t])
            previous.write_text("new result", encoding="utf-8")
            report.write_text('{"passed":true}', encoding="utf-8")
            self.assertEqual((run / "before/Testing/Temporary/LastTest.log").read_text(encoding="utf-8"), "original failure")
            copies = list((run / "before").rglob("fixed.private.json"))
            self.assertEqual(len(copies), 1)
            self.assertEqual(copies[0].read_text(encoding="utf-8"), '{"failed":true}')

    def test_old_bytes_are_preserved_and_never_overwritten(self):
        with tempfile.TemporaryDirectory(prefix="mrr-workflow-evidence-") as temporary:
            root = Path(temporary)
            source = root / "LastTest.log"
            source.write_bytes(b"original failed result\x00\xff")
            destination = root / "archive/LastTest.log"
            records = []
            r.copy_evidence(root, source, destination, records)
            self.assertEqual(destination.read_bytes(), source.read_bytes())
            self.assertEqual(records[0]["sha256"], r.digest(source))
            with self.assertRaises(FileExistsError):
                r.copy_evidence(root, source, destination, [])

    def test_outside_root_and_alias_are_refused(self):
        with tempfile.TemporaryDirectory(prefix="mrr-workflow-alias-") as temporary:
            root = Path(temporary)
            with self.assertRaises(ValueError):
                r.checked_path(root, root.parent / "outside")
            item = root / "alias"
            item.write_text("owned fixture", encoding="utf-8")
            original = Path.lstat
            def stat(path):
                return SimpleNamespace(st_file_attributes=0, st_nlink=2, st_mode=original(path).st_mode) if path == item else original(path)
            with patch.object(Path, "lstat", stat):
                with self.assertRaises(ValueError):
                    r.checked_path(root, item)

    def test_missing_skipped_and_failed_results_do_not_pass(self):
        with tempfile.TemporaryDirectory(prefix="mrr-workflow-junit-") as temporary:
            p = Path(temporary) / "result.xml"
            p.write_text('<testsuite><testcase name="pass"/><testcase name="skip"><skipped/></testcase><testcase name="fail"><failure>original</failure></testcase></testsuite>', encoding="utf-8")
            before = r.digest(p)
            result = r.parse_junit(p, ["pass", "skip", "fail", "missing"])
            self.assertEqual([result[n]["status"] for n in ["pass", "skip", "fail", "missing"]], ["passed", "skipped", "failed", "missing"])
            self.assertEqual(r.digest(p), before)
            with self.assertRaises(ValueError):
                r.parse_junit(p, ["pass"])

    def test_failed_rerun_uses_preserved_identity_not_mutable_ctest_state(self):
        with tempfile.TemporaryDirectory(prefix="mrr-workflow-failed-") as temporary:
            root = Path(temporary)
            p = root / "result.json"
            data = {"configuration": "Debug", "buildDirectory": str(root),
                    "stages": [{"results": {"bad": {"status": "failed"}, "ok": {"status": "passed"}}}]}
            p.write_text(json.dumps(data), encoding="utf-8")
            self.assertEqual(r.failed_names(p, "Debug", root), ["bad"])
            with self.assertRaises(ValueError):
                r.failed_names(p, "Release", root)

    def test_parallel_guard_detects_source_drift(self):
        with tempfile.TemporaryDirectory(prefix="mrr-workflow-guard-") as temporary:
            root = Path(temporary)
            f = root / "owned.cpp"
            f.write_text("before", encoding="utf-8")
            policy = {"parallelReviewSourceHashes": {"owned.cpp": r.digest(f)}}
            self.assertTrue(r.parallel_guard(root, policy))
            f.write_text("changed", encoding="utf-8")
            self.assertFalse(r.parallel_guard(root, policy))

    def test_repository_lock_excludes_second_process_and_releases(self):
        with tempfile.TemporaryDirectory(prefix="mrr-workflow-lock-") as temporary:
            root = Path(temporary)
            script = 'import sys;from pathlib import Path;sys.path.insert(0,sys.argv[1]);from regression import repository_lock\nwith repository_lock(Path(sys.argv[2])):pass\n'
            command = [sys.executable, "-c", script, str(ROOT / "tools"), str(root)]
            with r.repository_lock(root):
                child = subprocess.run(command, capture_output=True, timeout=15)
                self.assertNotEqual(child.returncode, 0)
                self.assertIn(b"test lock", child.stderr)
            self.assertEqual(subprocess.run(command, capture_output=True, timeout=15).returncode, 0)


class ActualCTest(unittest.TestCase):
    def test_new_live_registration_executes_targeted_without_running_unrelated_case(self):
        ctest = r.resolve_ctest("ctest", ROOT / "out/build/m236-verified", dict(os.environ))
        with tempfile.TemporaryDirectory(prefix="mrr-workflow-registration-") as temporary:
            root = Path(temporary)
            build = root / "build"
            build.mkdir()
            child = root / "child.py"
            child.write_text('import sys\nraise SystemExit(1 if sys.argv[1]=="unrelated" else 0)\n', encoding="utf-8")
            names = ["owned_text", "new_registration", "unrelated"]
            (build / "CTestTestfile.cmake").write_text(''.join(f'add_test({n} "{Path(sys.executable).as_posix()}" "{child.as_posix()}" "{n}")\n' for n in names), encoding="utf-8")
            policy = {"reviewedTests": ["owned_text", "unrelated"], "subsystems": {}, "changes": [], "broadChanges": [],
                      "parallelReviewedTests": [], "parallelReviewSourceHashes": {}, "sourceRoots": [],
                      "reviewedChangeScopes": {"ui-text": {"paths": ["src/application/Main.cpp"], "tests": ["owned_text"], "limit": "Owned fixture only"}}}
            configured = json.loads(subprocess.check_output(
                [ctest, "--test-dir", str(build), "-C", "Debug", "--show-only=json-v1"], text=True))
            policy["reviewedDefinitions"] = {"Debug": {
                t["name"]: r.definition_hash(t, root, build) for t in configured["tests"] if t["name"] != "new_registration"}}
            policy_file = root / "policy.json"
            policy_file.write_text(json.dumps(policy), encoding="utf-8")
            command = ["--build-dir", str(build), "--config", "Debug", "--ctest", ctest, "--run",
                       "--level", "quick", "--change-scope", "ui-text", "--changed", "src/application/Main.cpp",
                       "--reason", "Owned text-scope and added-registration execution contract"]
            with patch.object(r, "ROOT", root), patch.object(r, "POLICY", policy_file), redirect_stdout(io.StringIO()):
                self.assertEqual(r.main(command), 0)
                result = json.loads(next((root / "test-results/regression-workflow").glob("*/result.json")).read_text())
                self.assertEqual(result["selected"], ["owned_text", "new_registration"])
                self.assertEqual(result["scope"], "TARGETED_ONLY")
                self.assertTrue(result["passed"])
                plan = json.loads(next((root / "test-results/regression-workflow").glob("*/plan.json")).read_text())
                self.assertEqual([x["test"] for x in plan["excluded"]], ["unrelated"])
                self.assertTrue(all(stage["jobs"] == 1 for stage in plan["stages"]))

    def test_real_child_failure_preservation_and_corrected_failed_only_rerun(self):
        ctest = r.resolve_ctest("ctest", ROOT / "out/build/m236-verified", dict(os.environ))
        with tempfile.TemporaryDirectory(prefix="mrr-workflow-ctest-") as temporary:
            root = Path(temporary)
            build = root / "build"
            build.mkdir()
            child = root / "child.py"
            child.write_text('import sys\nraise SystemExit(1 if sys.argv[1]=="bad" else 0)\n', encoding="utf-8")
            (build / "CTestTestfile.cmake").write_text(''.join(f'add_test({n} "{Path(sys.executable).as_posix()}" "{child.as_posix()}" "{arg}")\n' for n, arg in [("owned_bad", "bad"), ("owned_ok", "ok")]), encoding="utf-8")
            tools = root / "tools"
            tools.mkdir()
            policy = {"reviewedTests": ["owned_bad", "owned_ok"], "subsystems": {}, "changes": [], "broadChanges": [], "parallelReviewedTests": [], "parallelReviewSourceHashes": {}, "sourceRoots": []}
            policy_file = tools / "policy.json"
            policy_file.write_text(json.dumps(policy), encoding="utf-8")
            common = ["--build-dir", str(build), "--config", "Debug", "--ctest", ctest, "--run"]
            with patch.object(r, "ROOT", root), patch.object(r, "POLICY", policy_file), patch.object(r, "definition_drift", return_value=[]), redirect_stdout(io.StringIO()):
                self.assertEqual(r.main(common + ["--level", "quick", "--tests", "owned_bad", "owned_ok"]), 1)
                first = next((root / "test-results/regression-workflow").glob("*/result.json"))
                before = r.digest(first)
                old = json.loads(first.read_text(encoding="utf-8"))
                self.assertFalse(old["passed"])
                child.write_text('raise SystemExit(0)\n', encoding="utf-8")
                self.assertEqual(r.main(common + ["--level", "failed", "--from-result", str(first)]), 0)
                results = [json.loads(f.read_text(encoding="utf-8")) for f in (root / "test-results/regression-workflow").glob("*/result.json")]
                second = next(x for x in results if x["requestedLevel"] == "failed")
                self.assertEqual(second["selected"], ["owned_bad"])
                self.assertEqual(second["scope"], "TARGETED_ONLY")
                self.assertEqual(r.digest(first), before)
                self.assertEqual(r.main(common + ["--level", "full", "--reason", "Owned orchestrator full-gate contract"]), 0)
                with self.assertRaisesRegex(ValueError, "already passed"):
                    r.main(common + ["--level", "full", "--reason", "Owned orchestrator full-gate contract"])


if __name__ == "__main__":
    unittest.main()

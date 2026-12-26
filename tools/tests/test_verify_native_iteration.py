"""Focused verifier fixtures. No Unreal process, game profile or real source mutation."""
import importlib.util
import json
import tempfile
import unittest
from pathlib import Path

SCRIPT = Path(__file__).resolve().parents[2] / "scripts/verify_native_iteration.py"
SPEC = importlib.util.spec_from_file_location("native_iteration_verifier", SCRIPT)
verifier = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(verifier)


def native_log(selected, paths, result="Success", discovered=None, queued=None, include_queue=True):
    discovered = len(paths) if discovered is None else discovered
    queued = len(paths) if queued is None else queued
    text = "Found %d automation tests based on '%s'\n" % (discovered, selected["nativeFilter"])
    text += "\n".join("Test Completed. Result={%s} Name={fixture} Path={%s}" % (result, path) for path in paths)
    if include_queue:
        text += "\nAutomation Test Queue Empty %d tests performed." % queued
    return text


class NativeIterationSemanticTests(unittest.TestCase):
    def setUp(self):
        self.paths = ["AAOriginal.WAD.Campaign.One", "AAOriginal.WAD.Campaign.Two"]
        self.selected = verifier.selection(self.paths, expected=2)

    def test_exact_union_is_anchored_and_complete(self):
        self.assertEqual(self.selected["nativeFilter"], "^AAOriginal.WAD.Campaign.One$+^AAOriginal.WAD.Campaign.Two$")
        rows, errors = verifier.check_log(native_log(self.selected, self.paths), self.selected)
        self.assertEqual(errors, [])
        self.assertEqual([row["path"] for row in rows], self.paths)

    def test_namespace_prefix_selects_named_results(self):
        selected = verifier.selection(["AAOriginal.WAD.Campaign.*"], expected=2)
        self.assertEqual(selected["nativeFilter"], "StartsWith:AAOriginal.WAD.Campaign")
        self.assertEqual(verifier.check_log(native_log(selected, self.paths), selected)[1], [])

    def test_partial_name_prefix_is_explicit(self):
        selected = verifier.selection(["AAOriginal.WAD.Campaign.L12*"], expected=1)
        self.assertEqual(selected["nativeFilter"], "^AAOriginal.WAD.Campaign.L12")
        self.assertEqual(verifier.check_log(native_log(selected, ["AAOriginal.WAD.Campaign.L12ActualCase"]), selected)[1], [])

    def test_full_suite_requires_explicit_mode_and_count(self):
        with self.assertRaises(ValueError):
            verifier.selection(["AAOriginal.WAD.*"])
        with self.assertRaises(ValueError):
            verifier.selection([], full=True)
        with self.assertRaises(ValueError):
            verifier.selection(self.paths, full=True, expected=449)
        self.assertEqual(verifier.selection([], full=True, expected=449)["nativeFilter"], "StartsWith:AAOriginal.WAD")

    def test_empty_or_command_injection_selection_refused(self):
        for paths in ([], ["AAOriginal.WAD.X;Quit"], ["AAOriginal.WAD.X+Other"], ["AAOriginal.WAD"]):
            with self.subTest(paths=paths), self.assertRaises(ValueError):
                verifier.selection(paths)

    def test_missing_requested_test_refused_even_with_consistent_queue(self):
        errors = verifier.check_log(native_log(self.selected, self.paths[:1]), self.selected)[1]
        self.assertTrue(any("Requested selection" in error for error in errors))

    def test_unexpected_extra_test_refused(self):
        errors = verifier.check_log(native_log(self.selected, self.paths + ["AAOriginal.WAD.Other"]), self.selected)[1]
        self.assertTrue(any("unrequested" in error for error in errors))

    def test_duplicate_completion_refused(self):
        errors = verifier.check_log(native_log(self.selected, self.paths + self.paths[:1]), self.selected)[1]
        self.assertTrue(any("Duplicate" in error for error in errors))

    def test_failed_named_result_refused(self):
        self.assertTrue(verifier.check_log(native_log(self.selected, self.paths, result="Fail"), self.selected)[1])

    def test_partial_discovered_queue_refused(self):
        errors = verifier.check_log(native_log(self.selected, self.paths[:1], discovered=2), self.selected)[1]
        self.assertTrue(any("discovered" in error for error in errors))

    def test_missing_queue_end_or_empty_selection_refused(self):
        self.assertTrue(verifier.check_log(native_log(self.selected, self.paths, include_queue=False), self.selected)[1])
        self.assertTrue(verifier.check_log(native_log(self.selected, []), self.selected)[1])

    def test_expected_prefix_count_is_enforced(self):
        selected = verifier.selection(["AAOriginal.WAD.Campaign.*"], expected=3)
        errors = verifier.check_log(native_log(selected, self.paths), selected)[1]
        self.assertTrue(any("ExpectedTests" in error for error in errors))


class NativeIterationInputTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.root = Path(self.temp.name)
        self.source = self.root / verifier.SOURCE
        self.source.mkdir(parents=True)
        for name in ("fixture.cpp", "required.cc", "required.inl"):
            (self.source / name).write_text(name, encoding="utf-8")
        for name in verifier.MODULES:
            (self.root / name).parent.mkdir(parents=True, exist_ok=True)
            (self.root / name).write_bytes(name.encode())
        self.build = self.root / "Build.log"
        self.build.write_text("Result: Succeeded", encoding="utf-8")
        self.snapshot = dict(files={path.relative_to(self.root).as_posix(): verifier.sha(path) for path in self.source.iterdir()},
                             modules={name: verifier.sha(self.root / name) for name in verifier.MODULES},
                             buildLog=dict(path=str(self.build), sha256=verifier.sha(self.build)))
        self.snapshot_path = self.root / "Snapshot.json"
        self.save_snapshot()

    def save_snapshot(self):
        self.snapshot_path.write_text(json.dumps(self.snapshot), encoding="utf-8")

    def capture(self):
        return verifier.capture_inputs(self.root, self.snapshot_path)

    def test_all_extensions_and_two_exact_modules_pass(self):
        value = self.capture()
        self.assertTrue(value["passed"])
        self.assertEqual(value["sourceFiles"], 3)
        self.assertEqual(value["modulesChecked"], 2)

    def test_changed_source_hash_refused(self):
        (self.source / "required.cc").write_text("changed", encoding="utf-8")
        self.assertFalse(self.capture()["passed"])

    def test_omitted_cc_or_inl_snapshot_refused(self):
        for extension in (".cc", ".inl"):
            with self.subTest(extension=extension):
                key = next(name for name in self.snapshot["files"] if name.endswith(extension))
                pin = self.snapshot["files"].pop(key)
                self.save_snapshot()
                value = self.capture()
                self.assertFalse(value["passed"])
                self.assertTrue(any("census" in error for error in value["errors"]))
                self.snapshot["files"][key] = pin

    def test_unpinned_actual_source_file_refused(self):
        (self.source / "new.h").write_text("new", encoding="utf-8")
        self.assertFalse(self.capture()["passed"])

    def test_nonexistent_snapshot_source_refused(self):
        self.snapshot["files"][verifier.SOURCE + "/missing.h"] = "0" * 64
        self.save_snapshot()
        self.assertFalse(self.capture()["passed"])

    def test_changed_compiled_dll_refused(self):
        (self.root / verifier.MODULES[0]).write_bytes(b"changed")
        self.assertFalse(self.capture()["passed"])

    def test_missing_module_pin_refused(self):
        del self.snapshot["modules"][verifier.MODULES[0]]
        self.save_snapshot()
        self.assertFalse(self.capture()["passed"])

    def test_changed_or_unsuccessful_build_log_refused(self):
        self.build.write_text("Result: Failed", encoding="utf-8")
        self.assertFalse(self.capture()["passed"])
        self.snapshot["buildLog"]["sha256"] = verifier.sha(self.build)
        self.save_snapshot()
        self.assertFalse(self.capture()["passed"])

    def test_exit_zero_does_not_accept_partial_or_failed_results(self):
        selected = verifier.selection(["AAOriginal.WAD.Campaign.One", "AAOriginal.WAD.Campaign.Two"], expected=2)
        paths = selected["requested"]
        inputs = self.capture()
        process = dict(nativeLaunched=True, nativeExitCode=0, nativeExited=True, timedOut=False, forcedStop=False,
                       historicalClassMatrixRestored=True, errors=[], wallClockSeconds=1.25)
        log = self.root / "Native.log"
        for text in (native_log(selected, paths, result="Fail"), native_log(selected, paths[:1], discovered=2)):
            with self.subTest(text=text):
                log.write_text(text, encoding="utf-8")
                self.assertFalse(verifier.results(log, selected, process, inputs, inputs)["passed"])
        log.write_text(native_log(selected, paths), encoding="utf-8")
        good = verifier.results(log, selected, process, inputs, inputs)
        self.assertTrue(good["passed"])
        self.assertEqual(good["wallClockSeconds"], 1.25)
        self.assertIsNone(good["simulatedSeconds"])

    def test_changed_after_run_inputs_and_failed_protection_refused(self):
        selected = verifier.selection(["AAOriginal.WAD.One"])
        log = self.root / "Native.log"
        log.write_text(native_log(selected, selected["requested"]), encoding="utf-8")
        process = dict(nativeLaunched=True, nativeExitCode=0, nativeExited=True, timedOut=False, forcedStop=False,
                       historicalClassMatrixRestored=True, errors=[])
        before = self.capture()
        (self.root / verifier.MODULES[1]).write_bytes(b"different")
        changed = verifier.results(log, selected, process, before, self.capture())
        self.assertFalse(changed["passed"])
        self.assertEqual(changed["module_hashes"], {})
        self.assertEqual(changed["source_files_verified"], 0)
        process["historicalClassMatrixRestored"] = False
        self.assertFalse(verifier.results(log, selected, process, before, before)["passed"])

    def test_full_receipt_binds_actual_journal_compatible_aliases(self):
        selected = verifier.selection([], full=True, expected=2)
        paths = ["AAOriginal.WAD.One", "AAOriginal.WAD.Two"]
        log = self.root / "Native.log"
        log.write_text(native_log(selected, paths), encoding="utf-8")
        inputs = self.capture()
        process = dict(nativeLaunched=True, nativeExitCode=0, nativeExited=True, timedOut=False, forcedStop=False,
                       historicalClassMatrixRestored=True, errors=[], wallClockSeconds=1.25)
        receipt = verifier.results(log, selected, process, inputs, inputs)
        self.assertTrue(receipt["passed"] and receipt["complete"] and receipt["fullMilestone"])
        self.assertEqual(receipt["native_exit_code"], 0)
        self.assertIs(receipt["native_crash"], False)
        self.assertEqual(receipt["tests_passed"], 2)
        self.assertEqual(receipt["source_files_verified"], 3)
        self.assertEqual(receipt["source_snapshot_sha256"], verifier.sha(self.snapshot_path))
        self.assertEqual(receipt["module_hashes"], inputs["modules"])
        # A targeted success retains honest aliases but never becomes a full milestone.
        targeted = verifier.selection(paths, expected=2)
        log.write_text(native_log(targeted, paths), encoding="utf-8")
        self.assertFalse(verifier.results(log, targeted, process, inputs, inputs)["fullMilestone"])
        log.write_text(native_log(selected, paths) + "\nFatal error: fixture crash", encoding="utf-8")
        crashed = verifier.results(log, selected, process, inputs, inputs)
        self.assertFalse(crashed["passed"])
        self.assertTrue(crashed["native_crash"])

    def test_output_receipt_cannot_overwrite_a_previous_attempt(self):
        receipt = self.root / "Receipt.json"
        verifier.write(receipt, {"fixture": True})
        with self.assertRaises(FileExistsError):
            verifier.write(receipt, {"fixture": False})

    def test_earned_chapter_consumer_finds_one_actual_native_log_pin(self):
        selected = verifier.selection([], full=True, expected=2)
        log = self.root / "Native.log"
        log.write_text(native_log(selected, ["AAOriginal.WAD.One", "AAOriginal.WAD.Two"]), encoding="utf-8")
        inputs = self.capture()
        process = dict(nativeLaunched=True, nativeExitCode=0, nativeExited=True, timedOut=False,
                       forcedStop=False, historicalClassMatrixRestored=True, errors=[])
        receipt = verifier.results(log, selected, process, inputs, inputs)
        # Exact log lookup/pin contract consumed by the earned chapter v03 verifier.
        rows = [row for row in receipt["files"] if Path(row["path"]).name == "Native.log"]
        self.assertEqual(len(rows), 1)
        self.assertEqual(rows[0]["path"], str(log.resolve()))
        self.assertTrue(Path(rows[0]["path"]).is_absolute())
        self.assertEqual(verifier.sha(Path(rows[0]["path"])), rows[0]["sha256"])
        self.assertEqual(rows[0]["sha256"], receipt["log_sha256"])
        self.assertEqual(receipt["log_sha256"], receipt["logSha256"])
        self.assertTrue(receipt["passed"] and receipt["complete"])
        self.assertIn("no earned/fresh campaign or rendered acceptance", receipt["scope"])


if __name__ == "__main__":
    unittest.main()

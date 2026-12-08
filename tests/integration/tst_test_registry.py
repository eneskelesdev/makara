#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# QA (T-002): every registered CTest test follows the makara_add_test() contract (ctest --show-only=json-v1):
# allowed labels, isolated launcher, offscreen environment (not for gpu), media fixture wiring, default preset
# excludes gpu/live, and makara_add_test() rejects bad arguments at configure time.
# Usage: tst_test_registry.py <source-dir> <build-dir>
import json
import os
import shutil
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

SOURCE_DIR = Path(sys.argv[1]).resolve() if len(sys.argv) > 1 else Path(__file__).resolve().parents[2]
BUILD_DIR = Path(sys.argv[2]).resolve() if len(sys.argv) > 2 else SOURCE_DIR / "build" / "dev"
ALLOWED_LABELS = {"unit", "integration", "qml", "perf", "gpu", "live"}


def ctest(*args):
    return subprocess.run(["ctest", *args], cwd=SOURCE_DIR, capture_output=True, text=True, check=False)


def properties(test):
    return {p["name"]: p["value"] for p in test.get("properties", [])}


class Registry(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        result = ctest("--test-dir", str(BUILD_DIR), "--show-only=json-v1")
        assert result.returncode == 0, result.stderr
        cls.tests = {t["name"]: t for t in json.loads(result.stdout)["tests"]}

    def test_examples_registered(self):
        for name in ["fixtures_media", "tst_smoke", "tst_temp_data_dir", "tst_log_capture", "tst_Theme",
                     "tst_media_fixtures", "tst_gpu_opengl_context", "tst_live_example"]:
            self.assertIn(name, self.tests)

    def test_labels_are_allowed_and_present(self):
        for name, test in self.tests.items():
            labels = set(properties(test).get("LABELS", []))
            if name == "fixtures_media":
                self.assertEqual(labels, {"fixtures"})
                continue
            self.assertTrue(labels, f"{name}: no label")
            self.assertTrue(labels <= ALLOWED_LABELS, f"{name}: {labels}")

    def test_expected_labels(self):
        expected = {"tst_smoke": "unit", "tst_temp_data_dir": "unit", "tst_log_capture": "unit", "tst_Theme": "qml",
                    "tst_media_fixtures": "integration", "tst_gpu_opengl_context": "gpu",
                    "tst_live_example": "live"}
        for name, label in expected.items():
            self.assertIn(label, properties(self.tests[name])["LABELS"], name)

    def test_every_test_runs_isolated(self):
        launcher = str(SOURCE_DIR / "tests" / "support" / "run_isolated.sh")
        for name, test in self.tests.items():
            if name == "fixtures_media":
                continue
            command = test["command"]
            self.assertIn(launcher, command, f"{name}: not started through run_isolated.sh: {command}")
            self.assertEqual(command[command.index(launcher) + 1], name, f"{name}: launcher name argument")

    def test_offscreen_environment_except_gpu(self):
        for name, test in self.tests.items():
            if name == "fixtures_media":
                continue
            props = properties(test)
            env = props.get("ENVIRONMENT", [])
            if "gpu" in props["LABELS"]:
                self.assertNotIn("QT_QPA_PLATFORM=offscreen", env, name)
            else:
                self.assertIn("QT_QPA_PLATFORM=offscreen", env, name)
            # The per-test data/config directories come from the launcher, never from a fixed path.
            self.assertFalse([e for e in env if e.startswith(("MAKARA_DATA_DIR=", "MAKARA_CONFIG_DIR="))], name)

    def test_timeout_sends_sigterm_first(self):
        # Review T-002: CTest's default SIGKILL would skip run_isolated.sh's cleanup and orphan the test's children.
        for name, test in self.tests.items():
            if name == "fixtures_media":
                continue
            props = properties(test)
            self.assertEqual(props.get("TIMEOUT_SIGNAL_NAME"), "SIGTERM", name)
            self.assertGreater(props.get("TIMEOUT_SIGNAL_GRACE_PERIOD", 0), 0, name)

    def test_media_fixture_setup(self):
        setup = self.tests["fixtures_media"]
        props = properties(setup)
        self.assertEqual(props.get("FIXTURES_SETUP"), ["fixtures_media"])
        command = " ".join(setup["command"])
        self.assertIn(str(SOURCE_DIR / "tools" / "make_fixtures.sh"), command)
        self.assertTrue(command.endswith(str(BUILD_DIR / "fixtures")), command)
        self.assertEqual(properties(self.tests["tst_media_fixtures"]).get("FIXTURES_REQUIRED"), ["fixtures_media"])

    def test_initTestCase_skip_is_reported_as_skipped(self):
        for name, test in self.tests.items():
            if name == "fixtures_media":
                continue
            regex = properties(test).get("SKIP_REGULAR_EXPRESSION", [])
            self.assertTrue(any("initTestCase" in r for r in regex), f"{name}: {regex}")

    def test_default_preset_excludes_gpu_and_live(self):
        result = ctest("--preset", "dev", "--show-only=json-v1")
        self.assertEqual(result.returncode, 0, result.stderr)
        names = {t["name"] for t in json.loads(result.stdout)["tests"]}
        self.assertNotIn("tst_gpu_opengl_context", names)
        self.assertNotIn("tst_live_example", names)
        self.assertIn("tst_smoke", names)
        self.assertIn("tst_Theme", names)


class HelperValidation(unittest.TestCase):
    """makara_add_test() fails the configure step for bad names, labels and argument combinations."""

    CASES = {
        "bad_label": 'makara_add_test(NAME tst_qa_bad SOURCES unit/tst_smoke.cpp LABELS slow)',
        "no_label": 'makara_add_test(NAME tst_qa_bad SOURCES unit/tst_smoke.cpp)',
        "bad_name": 'makara_add_test(NAME qa_bad SOURCES unit/tst_smoke.cpp LABELS unit)',
        "both": 'makara_add_test(NAME tst_qa_bad SOURCES unit/tst_smoke.cpp COMMAND true LABELS unit)',
        "neither": 'makara_add_test(NAME tst_qa_bad LABELS unit)',
        "unknown_arg": 'makara_add_test(NAME tst_qa_bad SOURCES unit/tst_smoke.cpp LABELS unit BOGUS x)',
    }

    @classmethod
    def setUpClass(cls):
        cls.work = Path(tempfile.mkdtemp())
        cls.src = cls.work / "src"
        shutil.copytree(SOURCE_DIR, cls.src, ignore=shutil.ignore_patterns("build", ".git", ".claude", "docs"))
        # Reuse the configured cache so only the bad call differs (and configure stays fast).
        cls.cmakelists = cls.src / "tests" / "CMakeLists.txt"
        cls.original = cls.cmakelists.read_text()

    @classmethod
    def tearDownClass(cls):
        shutil.rmtree(cls.work, ignore_errors=True)

    def configure(self, extra):
        self.cmakelists.write_text(self.original + "\n" + extra + "\n")
        build = self.work / "build"
        shutil.rmtree(build, ignore_errors=True)
        return subprocess.run(["cmake", "-S", str(self.src), "-B", str(build), "-G", "Ninja",
                               "-DCMAKE_BUILD_TYPE=Debug"], capture_output=True, text=True, check=False)

    def test_baseline_configures(self):
        result = self.configure("")
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)

    def test_bad_calls_fail(self):
        for case, call in self.CASES.items():
            with self.subTest(case=case):
                result = self.configure(call)
                self.assertNotEqual(result.returncode, 0, f"{case}: configure accepted {call}")
                self.assertIn("makara_add_test", result.stderr, case)


if __name__ == "__main__":
    unittest.main(argv=[sys.argv[0], "-v"])

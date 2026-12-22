#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# QA (T-001): static checks of the project skeleton against the acceptance criteria.
# Usage: tst_project_config.py <source-dir> <build-dir>
import json
import re
import subprocess
import sys
import unittest
from pathlib import Path

SOURCE_DIR = Path(sys.argv[1]).resolve() if len(sys.argv) > 1 else Path(__file__).resolve().parents[2]
BUILD_DIR = Path(sys.argv[2]).resolve() if len(sys.argv) > 2 else SOURCE_DIR / "build" / "dev"
SPDX = "SPDX-License-Identifier: GPL-3.0-or-later"


class Presets(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.presets = json.loads((SOURCE_DIR / "CMakePresets.json").read_text())

    def _resolved(self, kind, name):
        """Preset with inherited fields merged (child wins), cacheVariables merged."""
        by_name = {p["name"]: p for p in self.presets.get(kind, [])}
        self.assertIn(name, by_name, f"{kind}: preset '{name}' missing")

        def merge(preset):
            result, cache = {}, {}
            parents = preset.get("inherits", [])
            for parent in [parents] if isinstance(parents, str) else parents:
                inherited = merge(by_name[parent])
                cache.update(inherited.pop("cacheVariables", {}))
                inherited.pop("hidden", None)  # "hidden" is not inherited by CMake presets
                result.update(inherited)
            cache.update(preset.get("cacheVariables", {}))
            result.update({k: v for k, v in preset.items() if k != "cacheVariables"})
            result["cacheVariables"] = cache
            return result

        return merge(by_name[name])

    def test_configure_presets(self):
        for name in ("dev", "asan", "release"):
            preset = self._resolved("configurePresets", name)
            self.assertFalse(preset.get("hidden", False), name)
            self.assertEqual(preset.get("generator"), "Ninja", name)
            self.assertEqual(preset["binaryDir"].replace("${presetName}", name), f"${{sourceDir}}/build/{name}")

    def test_dev_is_debug_with_werror(self):
        cache = self._resolved("configurePresets", "dev")["cacheVariables"]
        self.assertEqual(cache.get("CMAKE_BUILD_TYPE"), "Debug")
        self.assertEqual(str(cache.get("MAKARA_WERROR")).upper(), "ON")

    def test_asan_enables_sanitizers(self):
        cache = self._resolved("configurePresets", "asan")["cacheVariables"]
        self.assertEqual(str(cache.get("MAKARA_SANITIZE")).upper(), "ON")
        cmake = (SOURCE_DIR / "CMakeLists.txt").read_text()
        self.assertRegex(cmake, r"-fsanitize=address,undefined")

    def test_release_is_release(self):
        cache = self._resolved("configurePresets", "release")["cacheVariables"]
        self.assertEqual(cache.get("CMAKE_BUILD_TYPE"), "Release")

    def test_build_and_test_presets(self):
        for name in ("dev", "asan", "release"):
            build = self._resolved("buildPresets", name)
            self.assertEqual(build.get("configurePreset"), name)
            test = self._resolved("testPresets", name)
            self.assertEqual(test.get("configurePreset"), name)
            self.assertTrue(test.get("output", {}).get("outputOnFailure"), f"{name}: outputOnFailure")
            self.assertEqual(test.get("filter", {}).get("exclude", {}).get("label"), "gpu|live", name)


class BuildStructure(unittest.TestCase):
    def test_core_only_depends_on_qt_core(self):
        commands = json.loads((BUILD_DIR / "compile_commands.json").read_text())
        core = [c for c in commands if "/src/core/" in c["file"]]
        self.assertTrue(core, "no makara_core sources in compile_commands.json")
        for entry in core:
            modules = set(re.findall(r"/(Qt[A-Za-z]+)(?=[\s/]|$)", entry["command"]))
            self.assertEqual(modules - {"QtCore"}, set(), f"{entry['file']} sees {sorted(modules)}")

    def test_layered_libraries_and_executable_exist(self):
        ninja = (BUILD_DIR / "build.ninja").read_text()
        for lib in ("libmakara_core.a", "libmakara_data.a", "libmakara_services.a"):
            self.assertIn(lib, ninja)
        self.assertTrue((BUILD_DIR / "makara").is_file(), "build/dev/makara missing")

    def test_qml_module_uri(self):
        qmldir = (BUILD_DIR / "qml" / "Makara" / "qmldir").read_text()
        self.assertRegex(qmldir, r"(?m)^module Makara$")
        self.assertRegex(qmldir, r"(?m)^singleton Theme ")
        self.assertIn("qt_add_qml_module", (SOURCE_DIR / "qml" / "CMakeLists.txt").read_text())

    def test_qml_module_holds_only_registration_structs(self):
        # T-046 (ADR-010 update): C++ sources of the QML module are QML_FOREIGN registration headers only; the classes
        # themselves (LanguageManager, Fmt, ...) are makara_services sources.
        qml_cmake = (SOURCE_DIR / "qml" / "CMakeLists.txt").read_text()
        sources = re.search(r"\n\s*SOURCES\n(.*?)\n\s*\)", qml_cmake, re.S)
        self.assertIsNotNone(sources)
        entries = sources.group(1).split()
        self.assertTrue(entries)
        for entry in entries:
            self.assertRegex(entry, r"^registration/\w+Registration\.h$")
        services = (SOURCE_DIR / "src" / "CMakeLists.txt").read_text()
        for source in ("platform/LanguageManager.cpp", "platform/Fmt.cpp"):
            self.assertIn(source, services)
        for header in SOURCE_DIR.joinpath("src", "platform").glob("*.h"):
            self.assertNotRegex(header.read_text(), r"\bQML_(ELEMENT|NAMED_ELEMENT|SINGLETON)\b", header.name)

    def test_version_single_source(self):
        cmake = (SOURCE_DIR / "CMakeLists.txt").read_text()
        self.assertRegex(cmake, r"project\(makara\s+VERSION 0\.1\.1")
        app_info = (SOURCE_DIR / "src" / "app" / "AppInfo.h").read_text()
        self.assertNotRegex(app_info, r"\d+\.\d+\.\d+", "version literal hard-coded in AppInfo.h")


class MainCpp(unittest.TestCase):
    def test_opengl_before_qml_and_identity(self):
        main = (SOURCE_DIR / "src" / "app" / "main.cpp").read_text()
        api = main.find("QQuickWindow::setGraphicsApi(QSGRendererInterface::OpenGL)")
        self.assertGreaterEqual(api, 0)
        self.assertLess(api, main.find("QGuiApplication app("))
        self.assertLess(api, main.find("loadFromModule"))
        self.assertIn("setOrganizationDomain(AppInfo::kOrganizationDomain", main)
        self.assertIn("setApplicationName(AppInfo::kExecutableName", main)


class RepoFiles(unittest.TestCase):
    def test_license_is_full_gpl3(self):
        text = (SOURCE_DIR / "LICENSE").read_text()
        self.assertIn("GNU GENERAL PUBLIC LICENSE", text)
        self.assertIn("Version 3, 29 June 2007", text)
        self.assertIn("END OF TERMS AND CONDITIONS", text)
        self.assertGreater(len(text), 30000)

    def test_third_party_lists_adr009_components(self):
        text = (SOURCE_DIR / "THIRD_PARTY.md").read_text()
        for component, license_ in [
            ("libmpv", "GPL-2.0-or-later"),
            ("MpvQt", "LGPL-2.1-only"),
            ("Qt", "LGPL-3.0"),
            ("QtKeychain", "BSD-3-Clause"),
            ("libudev", "LGPL-2.1-or-later"),
            ("SQLite", "Public domain"),
            ("Lucide", "ISC"),
            ("Ubuntu Sans", "Ubuntu Font Licence"),
            ("TMDB", "TMDB"),
        ]:
            self.assertIn(component, text)
            self.assertIn(license_, text)

    def test_gitignore_entries(self):
        lines = {l.strip() for l in (SOURCE_DIR / ".gitignore").read_text().splitlines()}
        for entry in ("build/", "*.user", "secrets.ini", ".env*", "tests/fixtures/generated/", "compile_commands.json"):
            self.assertIn(entry, lines)

    def test_gitignore_effective(self):
        if subprocess.run(["git", "-C", str(SOURCE_DIR), "rev-parse"], capture_output=True).returncode != 0:
            self.skipTest("not a git checkout")
        probes = ["build/x", "a.user", "secrets.ini", ".env", ".env.local", "tests/fixtures/generated/a.mkv",
                  "compile_commands.json"]
        result = subprocess.run(["git", "-C", str(SOURCE_DIR), "check-ignore", "--no-index", *probes],
                                capture_output=True, text=True)
        self.assertEqual(sorted(result.stdout.split()), sorted(probes))

    def test_spdx_headers(self):
        patterns = ("*.cpp", "*.h", "*.qml", "*.sh", "*.py", "*.cmake", "CMakeLists.txt")
        missing = []
        for pattern in patterns:
            for path in SOURCE_DIR.rglob(pattern):
                rel = path.relative_to(SOURCE_DIR)
                if rel.parts[0] in ("build", ".git", "docs", ".claude"):
                    continue
                if SPDX not in "".join(path.read_text().splitlines(keepends=True)[:3]):
                    missing.append(str(rel))
        self.assertEqual(missing, [])


if __name__ == "__main__":
    unittest.main(argv=[sys.argv[0], "-v"])

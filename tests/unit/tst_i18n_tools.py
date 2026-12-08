#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# T-003: tools/i18n_import.py, tools/i18n_check.py and tools/i18n_catalog.py (+ lupdate) on scratch copies.
# Usage: tst_i18n_tools.py <source-dir>
import hashlib
import re
import shutil
import subprocess
import sys
import tempfile
import unittest
import xml.etree.ElementTree as ET
from pathlib import Path

SOURCE_DIR = Path(sys.argv[1]).resolve() if len(sys.argv) > 1 else Path(__file__).resolve().parents[2]
TOOLS = SOURCE_DIR / "tools"
I18N_JS = SOURCE_DIR / "docs" / "design" / "prototype" / "assets" / "i18n.js"
PYTHON = sys.executable


def run(*args, cwd=None):
    return subprocess.run([str(a) for a in args], capture_output=True, text=True, cwd=cwd)


def sha(path):
    return hashlib.sha256(Path(path).read_bytes()).hexdigest()


def messages(ts):
    """{id: (numerus, [forms], type)} of a .ts file."""
    result = {}
    for m in ET.parse(ts).getroot().iter("message"):
        tr = m.find("translation")
        numerus = m.get("numerus") == "yes"
        forms = [f.text or "" for f in tr.findall("numerusform")] if numerus else [tr.text or ""]
        result[m.get("id")] = (numerus, forms, tr.get("type"))
    return result


def find_lupdate():
    for query in (["qtpaths6", "--query", "QT_HOST_BINS"], ["qmake6", "-query", "QT_HOST_BINS"]):
        try:
            out = subprocess.run(query, capture_output=True, text=True).stdout.strip()
        except FileNotFoundError:
            continue
        if out and (Path(out) / "lupdate").exists():
            return Path(out) / "lupdate"
    fallback = Path("/usr/lib/qt6/bin/lupdate")
    return fallback if fallback.exists() else None


def js_keys():
    keys = re.findall(r"\ba\(\s*'([^']+)'", I18N_JS.read_text(encoding="utf-8"))
    merged = set()
    for key in keys:
        base = re.sub(r"_(one|other)$", "", key)
        merged.add(base if base + "_one" in keys and base + "_other" in keys else key)
    return merged


class Import(unittest.TestCase):
    def setUp(self):
        self.tmp = Path(tempfile.mkdtemp())

    def tearDown(self):
        shutil.rmtree(self.tmp)

    def import_(self, js=I18N_JS, ts_dir=None):
        result = run(PYTHON, TOOLS / "i18n_import.py", js, "--ts-dir", ts_dir or self.tmp)
        self.assertEqual(result.returncode, 0, result.stderr)
        return result

    def test_generates_both_files_idempotently(self):
        self.import_()
        tr, en = self.tmp / "makara_tr.ts", self.tmp / "makara_en.ts"
        hashes = (sha(tr), sha(en))
        self.import_()
        self.assertEqual((sha(tr), sha(en)), hashes)

    def test_all_prototype_keys_finished_plus_app_name(self):
        self.import_()
        expected = js_keys() | {"app_name"}
        self.assertGreater(len(expected), 250)
        for lang in ("tr", "en"):
            msgs = messages(self.tmp / f"makara_{lang}.ts")
            self.assertEqual(expected - set(msgs), set(), lang)
            for key in expected:
                numerus, forms, kind = msgs[key]
                self.assertIsNone(kind, f"{lang}:{key} is {kind}")
                self.assertTrue(all(forms), f"{lang}:{key} empty")
            self.assertEqual(msgs["app_name"][1], ["Makara"])
            # plural bodies are merged, never separate IDs
            self.assertFalse([k for k in msgs if k.endswith("_one") or k.endswith("_other")])

    def test_placeholders_and_plurals(self):
        self.import_()
        tr, en = messages(self.tmp / "makara_tr.ts"), messages(self.tmp / "makara_en.ts")
        self.assertEqual(tr["season_ep_title"][1], ["S%1 B%2 · %3"])
        self.assertEqual(en["season_ep_title"][1], ["S%1 E%2 · %3"])
        self.assertEqual(en["scan_progress"][1], ["%1 / %2 files"])
        self.assertEqual(tr["ep_count"], (True, ["%n bölüm"], None))
        self.assertEqual(en["ep_count"], (True, ["%n episode", "%n episodes"], None))
        self.assertEqual(en["unmatched_count"][1], ["%n unmatched file", "%n unmatched files"])
        # Non-plural {n} is an ordinary numbered placeholder.
        self.assertEqual(en["min_left"][1], ["%1 min left"])
        # Typographic apostrophes survive.
        self.assertIn("’", en["banner_nokey"][1][0])

    def test_synthetic_order_escapes_and_plural_with_extra_placeholder(self):
        js = self.tmp / "i18n.js"
        js.write_text(
            "(function (a) {\n"
            "  a('swap', '{b} ve {a}', '{a} and {b}');\n"
            "  a('quote', 'Ali\\'nin', 'Ali\\'s <b>&</b>');\n"
            "  a('x_one', '{disk}: {n} dosya', '{n} file on {disk}'); a('x_other', '{disk}: {n} dosya', '{n} files on {disk}');\n"
            "})(window.I18N_ADD);\n",
            encoding="utf-8",
        )
        out = self.tmp / "out"
        self.import_(js, out)
        tr, en = messages(out / "makara_tr.ts"), messages(out / "makara_en.ts")
        self.assertEqual(en["swap"][1], ["%1 and %2"])
        self.assertEqual(tr["swap"][1], ["%2 ve %1"])
        self.assertEqual(tr["quote"][1], ["Ali'nin"])
        self.assertEqual(en["quote"][1], ["Ali's <b>&</b>"])
        self.assertEqual(en["x"], (True, ["%n file on %1", "%n files on %1"], None))
        self.assertEqual(tr["x"], (True, ["%1: %n dosya"], None))

    def test_keeps_existing_translations_and_adds_missing(self):
        self.import_()
        tr_file = self.tmp / "makara_tr.ts"
        text = tr_file.read_text(encoding="utf-8")
        text = text.replace("<translation>Ana sayfa</translation>", "<translation>Giriş</translation>")
        # drop one message entirely and empty another one as unfinished
        text = re.sub(r'\s*<message id="nav_movies">.*?</message>', "", text, flags=re.S)
        text = text.replace("<translation>Diziler</translation>", '<translation type="unfinished"></translation>')
        tr_file.write_text(text, encoding="utf-8")

        self.import_()
        tr = messages(tr_file)
        self.assertEqual(tr["nav_home"][1], ["Giriş"])  # edited translation kept
        self.assertEqual(tr["nav_movies"][1], ["Filmler"])  # re-added
        self.assertEqual(tr["nav_series"], (False, ["Diziler"], None))  # filled in
        before = sha(tr_file)
        self.import_()
        self.assertEqual(sha(tr_file), before)

    def test_committed_files_are_up_to_date(self):
        ts_dir = self.tmp / "i18n"
        shutil.copytree(SOURCE_DIR / "i18n", ts_dir)
        self.import_(ts_dir=ts_dir)
        for lang in ("tr", "en"):
            self.assertEqual(sha(ts_dir / f"makara_{lang}.ts"), sha(SOURCE_DIR / "i18n" / f"makara_{lang}.ts"), lang)


class Lupdate(unittest.TestCase):
    """update_translations = i18n_catalog.py + lupdate: keeps every existing translation, adds new code IDs."""

    def setUp(self):
        self.lupdate = find_lupdate()
        if self.lupdate is None:
            self.skipTest("lupdate not found")
        self.tmp = Path(tempfile.mkdtemp())
        shutil.copytree(SOURCE_DIR / "i18n", self.tmp / "i18n")

    def tearDown(self):
        shutil.rmtree(self.tmp)

    def lupdate_run(self, *sources):
        catalog = self.tmp / "catalog.js"
        result = run(PYTHON, TOOLS / "i18n_catalog.py", self.tmp / "i18n" / "makara_en.ts", catalog)
        self.assertEqual(result.returncode, 0, result.stderr)
        ts = [self.tmp / "i18n" / "makara_en.ts", self.tmp / "i18n" / "makara_tr.ts"]
        result = run(self.lupdate, "-locations", "none", catalog, *sources, "-ts", *ts)
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)

    def test_existing_translations_survive(self):
        self.lupdate_run(SOURCE_DIR / "qml" / "Main.qml", SOURCE_DIR / "src" / "platform" / "Fmt.cpp")
        for lang in ("tr", "en"):
            self.assertEqual(
                (self.tmp / "i18n" / f"makara_{lang}.ts").read_text(encoding="utf-8"),
                (SOURCE_DIR / "i18n" / f"makara_{lang}.ts").read_text(encoding="utf-8"),
                lang,
            )

    def test_new_code_id_is_added(self):
        qml = self.tmp / "New.qml"
        qml.write_text('import QtQuick\nText {\n    //% "Brand new"\n    text: qsTrId("brand_new_id")\n}\n')
        self.lupdate_run(qml)
        for lang in ("tr", "en"):
            msgs = messages(self.tmp / "i18n" / f"makara_{lang}.ts")
            self.assertIn("brand_new_id", msgs)
            self.assertEqual(msgs["brand_new_id"][2], "unfinished")
            self.assertEqual(messages(SOURCE_DIR / "i18n" / f"makara_{lang}.ts")["nav_home"], msgs["nav_home"])
            self.assertTrue(all(kind is None for key, (_, _, kind) in msgs.items() if key != "brand_new_id"))


class CheckFixture(unittest.TestCase):
    """Scratch root with a copy of the real .ts files and empty qml/ and src/ trees (no tests of its own)."""

    def setUp(self):
        self.root = Path(tempfile.mkdtemp())
        shutil.copytree(SOURCE_DIR / "i18n", self.root / "i18n")
        (self.root / "qml").mkdir()
        (self.root / "src").mkdir()

    def tearDown(self):
        shutil.rmtree(self.root)

    def check(self):
        return run(PYTHON, TOOLS / "i18n_check.py", "--root", self.root)

    def qml(self, body):
        (self.root / "qml" / "Probe.qml").write_text("import QtQuick\nItem {\n" + body + "\n}\n", encoding="utf-8")


class Check(CheckFixture):
    def test_real_repository_passes(self):
        result = run(PYTHON, TOOLS / "i18n_check.py", "--root", SOURCE_DIR)
        self.assertEqual(result.returncode, 0, result.stdout)

    def test_clean_tree_passes(self):
        self.qml('    Text { text: qsTrId("nav_home") }\n    Text { text: "" }\n    Text { text: "…" }\n'
                 '    Text { text: "·" }\n    Text { text: "Data by TMDB" } // i18n-allow: TMDB attribution\n'
                 '    // text: "commented out"\n    Text { objectName: "free"; text: Fmt.count(3) }')
        (self.root / "src" / "A.cpp").write_text('auto s = qtTrId("app_name");\n', encoding="utf-8")
        result = self.check()
        self.assertEqual(result.returncode, 0, result.stdout)

    def test_literal_text_properties_fail(self):
        for prop in ("text", "title", "placeholderText", "ToolTip.text"):
            with self.subTest(prop=prop):
                self.qml(f'    Item {{ {prop}: "Hello" }}')
                result = self.check()
                self.assertEqual(result.returncode, 1, result.stdout)
                self.assertIn("untranslated literal", result.stdout)
                self.assertIn("Probe.qml:3", result.stdout)

    def test_single_quoted_and_concatenated_literals_fail(self):
        self.qml("    Text { text: 'Hello' }\n    Text { text: \"Total: \" + count }")
        result = self.check()
        self.assertEqual(result.returncode, 1)
        self.assertEqual(result.stdout.count("untranslated literal"), 2, result.stdout)

    def test_unknown_id_fails(self):
        self.qml('    Text { text: qsTrId("no_such_id") }')
        result = self.check()
        self.assertEqual(result.returncode, 1)
        self.assertIn("'no_such_id' missing from makara_tr.ts", result.stdout)
        self.assertIn("'no_such_id' missing from makara_en.ts", result.stdout)

    def test_unknown_cpp_id_fails(self):
        (self.root / "src" / "B.cpp").write_text('auto s = qtTrId("cpp_only_id");\n', encoding="utf-8")
        result = self.check()
        self.assertEqual(result.returncode, 1)
        self.assertIn("cpp_only_id", result.stdout)

    def test_id_missing_from_one_file_fails(self):
        en = self.root / "i18n" / "makara_en.ts"
        en.write_text(re.sub(r'\s*<message id="nav_home">.*?</message>', "", en.read_text(encoding="utf-8"),
                             flags=re.S), encoding="utf-8")
        self.qml('    Text { text: qsTrId("nav_home") }')
        result = self.check()
        self.assertEqual(result.returncode, 1)
        self.assertIn("'nav_home' missing from makara_en.ts", result.stdout)
        self.assertNotIn("missing from makara_tr.ts", result.stdout)

    def test_unfinished_or_vanished_fails(self):
        for kind in ("unfinished", "vanished"):
            with self.subTest(kind=kind):
                shutil.rmtree(self.root / "i18n")
                shutil.copytree(SOURCE_DIR / "i18n", self.root / "i18n")
                tr = self.root / "i18n" / "makara_tr.ts"
                tr.write_text(tr.read_text(encoding="utf-8").replace(
                    "<translation>Ana sayfa</translation>", f'<translation type="{kind}">Ana sayfa</translation>'),
                    encoding="utf-8")
                self.qml('    Text { text: qsTrId("nav_home") }')
                result = self.check()
                self.assertEqual(result.returncode, 1)
                self.assertIn("'nav_home' not finished in makara_tr.ts", result.stdout)

    def test_wrong_numerus_form_count_fails(self):
        en = self.root / "i18n" / "makara_en.ts"
        en.write_text(en.read_text(encoding="utf-8").replace(
            "<numerusform>%n episode</numerusform>\n", "", 1), encoding="utf-8")
        result = self.check()
        self.assertEqual(result.returncode, 1)
        self.assertIn("numerus message 'ep_count' has 1 forms, expected 2", result.stdout)


class CheckPatterns(CheckFixture):
    """T-046: patterns the T-003 check missed; every pattern has a failing (red) and a passing (green) case."""

    def assert_fails(self, needle, count=1):
        result = self.check()
        self.assertEqual(result.returncode, 1, result.stdout)
        self.assertEqual(result.stdout.count(needle), count, result.stdout)
        return result

    def assert_passes(self):
        result = self.check()
        self.assertEqual(result.returncode, 0, result.stdout)

    def cpp(self, body):
        (self.root / "src" / "Probe.cpp").write_text(body, encoding="utf-8")

    def test_ternary_literals_fail(self):
        self.qml('    Text { text: busy ? "Loading" : "Done" }\n'
                 '    Text { text: busy ? qsTrId("nav_home") : "Done" }\n'
                 '    Text { text: name || "Unknown" }\n'
                 '    Text { text: name ?? "Unknown" }\n'
                 '    Text { text: count + " files" }')
        result = self.assert_fails("untranslated literal", 6)
        self.assertIn("Probe.qml:3: untranslated literal for text: \"Loading\"", result.stdout)
        self.assertIn("Probe.qml:3: untranslated literal for text: \"Done\"", result.stdout)

    def test_ternary_translated_passes(self):
        self.qml('    Text { text: busy ? qsTrId("nav_home") : qsTrId("nav_movies") }\n'
                 '    Text { text: kind === "movie" ? qsTrId("nav_movies") : "" }\n'
                 '    Text { text: "movie" === kind ? qsTrId("nav_movies") : "…" }\n'
                 '    Text { text: qsTrId("season_ep_title").arg("1").arg(Fmt.count(2)) }\n'
                 '    Text { text: map["key"] }')
        self.assert_passes()

    def test_template_literal_fails(self):
        self.qml("    Text { text: `Hello ${name}` }\n    Text { title: cond ? `A` : qsTrId(\"nav_home\") }")
        result = self.assert_fails("template literal", 2)
        self.assertIn("Probe.qml:3: template literal for text", result.stdout)
        self.assertIn("Probe.qml:4: template literal for title", result.stdout)

    def test_template_literal_outside_text_properties_passes(self):
        self.qml("    property string iconSource: `qrc:/icons/${name}.svg`\n"
                 "    function f() { return `${a}/${b}`; }")
        self.assert_passes()

    def test_text_based_translation_calls_fail(self):
        self.qml('    Text { text: qsTr("Home") }\n    Text { text: qsTranslate("Ctx", "Home") }\n'
                 '    property var t: QT_TR_NOOP("Home")')
        (self.root / "qml" / "helper.js").write_text('function f() { return qsTr("Home"); }\n', encoding="utf-8")
        self.cpp('auto a = tr("Home");\nauto b = QObject::tr("Home");\nauto c = QT_TRANSLATE_NOOP("Ctx", "Home");\n'
                 'auto d = QCoreApplication::translate("Ctx", "Home");\n')
        result = self.check()
        self.assertEqual(result.returncode, 1, result.stdout)
        self.assertEqual(result.stdout.count("text-based translation"), 8, result.stdout)
        for name in ("qsTr()", "qsTranslate()", "QT_TR_NOOP()", "QObject::tr()", "QT_TRANSLATE_NOOP()",
                     "QCoreApplication::translate()"):
            self.assertIn(name, result.stdout)
        self.assertIn("helper.js:1", result.stdout)
        self.assertIn("Probe.cpp:1: text-based translation tr()", result.stdout)

    def test_id_based_calls_and_lookalikes_pass(self):
        self.qml('    Text { text: qsTrId("nav_home") }\n    property string s: str(1) + ctr(2) + attr(3)\n'
                 '    // qsTr("commented out")')
        self.cpp('auto a = qtTrId("app_name");\nauto b = s.str(1);\n// tr("commented out")\n')
        self.assert_passes()

    def test_qt_trid_noop_unknown_or_unfinished_fails(self):
        self.cpp('const char *ids[] = {QT_TRID_NOOP("deferred_missing_id"), QT_TRID_NOOP("nav_home")};\n')
        tr = self.root / "i18n" / "makara_tr.ts"
        tr.write_text(tr.read_text(encoding="utf-8").replace(
            "<translation>Ana sayfa</translation>", '<translation type="unfinished">Ana sayfa</translation>'),
            encoding="utf-8")
        self.qml('    property var ids: [QT_TRID_NOOP("qml_missing_id")]')
        result = self.check()
        self.assertEqual(result.returncode, 1, result.stdout)
        self.assertIn("'deferred_missing_id' missing from makara_tr.ts", result.stdout)
        self.assertIn("'deferred_missing_id' missing from makara_en.ts", result.stdout)
        self.assertIn("'qml_missing_id' missing from makara_en.ts", result.stdout)
        self.assertIn("'nav_home' not finished in makara_tr.ts", result.stdout)

    def test_qt_trid_noop_known_passes(self):
        self.cpp('const char *ids[] = {QT_TRID_NOOP("nav_home"), QT_TRID_N_NOOP("ep_count")};\n')
        self.assert_passes()

    def test_accessible_name_and_label_literals_fail(self):
        for prop in ("Accessible.name", "Accessible.description", "label", "subtitle", "description", "caption"):
            with self.subTest(prop=prop):
                self.qml(f'    Item {{ {prop}: "Play" }}')
                result = self.assert_fails("untranslated literal")
                self.assertIn(f"Probe.qml:3: untranslated literal for {prop}", result.stdout)

    def test_literals_in_any_position_fail(self):
        self.qml('    Button { id: b; Accessible.name: "Play"; width: 10 }\n'
                 '    readonly property string caption: "Movies"\n'
                 '    property var rows: [{ label: "Codec", value: x }, { label: "Size", value: y }]')
        result = self.assert_fails("untranslated literal", 4)
        self.assertIn("Probe.qml:3: untranslated literal for Accessible.name", result.stdout)
        self.assertIn("Probe.qml:4: untranslated literal for caption", result.stdout)
        self.assertEqual(result.stdout.count("Probe.qml:5: untranslated literal for label"), 2, result.stdout)

    def test_accessible_name_and_label_translated_pass(self):
        self.qml('    Button { Accessible.name: qsTrId("nav_home"); label: qsTrId("nav_movies") }\n'
                 '    property var rows: [{ label: qsTrId("nav_series"), value: x }]\n'
                 '    Item { Accessible.name: "Data by TMDB" } // i18n-allow: TMDB attribution\n'
                 '    Item { objectName: "free"; Accessible.ignored: true; icon.name: "play" }')
        self.assert_passes()

    def test_source_comment_contradicting_en_ts_fails(self):
        self.qml('    //% "Homepage"\n    Text { text: qsTrId("nav_home") }')
        self.cpp('//% "%1 h" " %2 minutes"\nauto s = qtTrId("fmt_duration_hm");\n')
        result = self.check()
        self.assertEqual(result.returncode, 1, result.stdout)
        self.assertIn("Probe.qml:4: //% source text for 'nav_home' is \"Homepage\" but makara_en.ts has \"Home\"",
                      result.stdout)
        self.assertIn("Probe.cpp:2: //% source text for 'fmt_duration_hm'", result.stdout)

    def test_source_comment_matching_en_ts_passes(self):
        self.qml('    //% "Home"\n    Text { text: qsTrId("nav_home") }\n    Text { text: qsTrId("nav_movies") }')
        self.cpp('//% "%1 h"\n//% " %2 min"\nauto s = qtTrId("fmt_duration_hm");\n')
        self.assert_passes()


class QaT046Patterns(CheckFixture):
    """QA (T-046): independent red/green cases next to the developer's CheckPatterns."""

    def lines_of(self, result, needle):
        return [line for line in result.stdout.splitlines() if needle in line]

    def test_single_quoted_ternary_and_other_text_properties_fail(self):
        self.qml("    Text { text: busy ? 'Load' : 'Done' }\n"
                 '    Item { ToolTip.text: "Tip" }\n'
                 '    TextField { placeholderText: "Search" }\n'
                 '    Dialog { title: "Settings" }\n'
                 '    Text { text: "A\\"B" }')
        result = self.check()
        self.assertEqual(result.returncode, 1, result.stdout)
        self.assertEqual(len(self.lines_of(result, "untranslated literal")), 6, result.stdout)
        for prop in ("ToolTip.text", "placeholderText", "title"):
            self.assertIn(f"untranslated literal for {prop}", result.stdout)

    def test_literal_concatenated_to_translation_fails(self):
        self.qml('    Text { text: qsTrId("nav_home") + " - " + value }')
        result = self.check()
        self.assertEqual(result.returncode, 1, result.stdout)
        self.assertIn('untranslated literal for text: " - "', result.stdout)

    def test_non_text_literals_pass(self):
        # Comparisons, function/method arguments and non-text properties are not user-visible text.
        self.qml('    Text { text: cond !== "x" ? qsTrId("nav_home") : "" }\n'
                 '    Text { text: value.replace("a", "b") }\n'
                 '    Text { color: "red"; text: model.name; font.family: "Inter" }\n'
                 '    property url source: "qrc:/icons/play.svg"\n'
                 '    property string description: model.overview\n'
                 '    Image { source: `qrc:/icons/${name}.svg` }')
        result = self.check()
        self.assertEqual(result.returncode, 0, result.stdout)

    def test_text_based_calls_in_comments_pass(self):
        self.qml('    // qsTr("old")\n    Text { text: qsTrId("nav_home") } // tr("x")')
        self.cpp_file('// QObject::tr("old")\nauto s = qtTrId("app_name"); // qsTr("x")\n')
        self.assertEqual(self.check().returncode, 0)

    def test_source_comment_does_not_leak_to_later_file(self):
        # A dangling //% at the end of one file must not be compared with an ID of the next file.
        (self.root / "qml" / "A.qml").write_text('import QtQuick\nItem {\n    //% "Dangling"\n}\n', encoding="utf-8")
        (self.root / "qml" / "B.qml").write_text('import QtQuick\nText { text: qsTrId("nav_home") }\n',
                                                  encoding="utf-8")
        result = self.check()
        self.assertEqual(result.returncode, 0, result.stdout)

    def test_qt_trid_noop_source_comment_contradiction_fails(self):
        self.cpp_file('//% "Homepage"\nconst char *id = QT_TRID_NOOP("nav_home");\n')
        result = self.check()
        self.assertEqual(result.returncode, 1, result.stdout)
        self.assertIn("//% source text for 'nav_home' is \"Homepage\"", result.stdout)

    def test_real_qml_tree_is_clean_and_scanned(self):
        # No false positives on the shipped QML, and the QML files really are scanned (IDs are found).
        shutil.rmtree(self.root / "qml")
        shutil.copytree(SOURCE_DIR / "qml", self.root / "qml")
        result = self.check()
        self.assertEqual(result.returncode, 0, result.stdout)
        used = int(re.search(r"ok \((\d+) IDs", result.stdout).group(1))
        self.assertGreater(used, 0)

    @unittest.expectedFailure
    def test_known_gap_multiline_ternary(self):
        # Known limitation (developer note): the check is line based, so a ternary split over lines (as qmlformat may
        # produce for long expressions) is not caught. Remove expectedFailure when the check becomes multi-line.
        self.qml('    Text {\n        text: busy\n              ? "Loading"\n              : "Done"\n    }')
        self.assertEqual(self.check().returncode, 1)

    def cpp_file(self, body):
        (self.root / "src" / "Probe.cpp").write_text(body, encoding="utf-8")


if __name__ == "__main__":
    unittest.main(argv=[sys.argv[0]], verbosity=2)

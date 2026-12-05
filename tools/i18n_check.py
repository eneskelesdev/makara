#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Translation consistency check (ADR-008). Exits 1 and lists every problem found.

    tools/i18n_check.py [--root DIR] [extra files...]

Checks, over <root>/src (C++) and <root>/qml (QML/JS) plus any extra files given:
  1. every qsTrId/qtTrId ID used in the code exists in <root>/i18n/makara_tr.ts and makara_en.ts with a finished
     translation (not unfinished/vanished/obsolete, not empty);
  2. numerus messages have the right number of forms (Turkish 1, English 2) in both files;
  3. QML does not assign a plain string literal to text:, title:, placeholderText: or ToolTip.text:.
     Allowed: "", "…", "·", and lines carrying an `i18n-allow` comment (e.g. the TMDB attribution, US-025).
"""
import argparse
import re
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from i18n_lib import ID_CALL, LANGUAGES, NUMERUS_FORMS, REPO_ROOT, TsFile, ts_path  # noqa: E402

CPP_SUFFIXES = {".cpp", ".h", ".hpp", ".cc"}
QML_SUFFIXES = {".qml", ".js", ".mjs"}
ALLOWED_LITERALS = {"", "…", "·"}
TEXT_PROPERTY = re.compile(
    r"""(?:^|[\s;{])(?:property\s+\w+\s+)?(text|title|placeholderText|ToolTip\.text)\s*:\s*(["'])((?:\\.|(?!\2).)*)\2"""
)


def source_files(root, extra):
    files = []
    for sub, suffixes in (("src", CPP_SUFFIXES), ("qml", QML_SUFFIXES)):
        base = root / sub
        if base.is_dir():
            files.extend(p for p in sorted(base.rglob("*")) if p.is_file() and p.suffix in suffixes)
    files.extend(Path(p) for p in extra)
    return files


def strip_line_comment(line):
    """Removes a // comment that is not inside a string literal."""
    quote = None
    i = 0
    while i < len(line):
        ch = line[i]
        if quote:
            if ch == "\\":
                i += 1
            elif ch == quote:
                quote = None
        elif ch in "\"'`":
            quote = ch
        elif line.startswith("//", i):
            return line[:i]
        i += 1
    return line


def check(root, extra):
    problems = []
    ts_files = {}
    for lang in LANGUAGES:
        path = ts_path(root / "i18n", lang)
        if not path.exists():
            problems.append(f"{path}: missing")
            continue
        ts_files[lang] = TsFile.load(path)

    # 2. numerus forms
    for lang, ts in ts_files.items():
        for message in ts.messages:
            if message.numerus and len(message.forms()) != NUMERUS_FORMS[lang]:
                problems.append(
                    f"{ts_path(root / 'i18n', lang).name}: numerus message '{message.id}' has "
                    f"{len(message.forms())} forms, expected {NUMERUS_FORMS[lang]}"
                )

    used = {}
    for path in source_files(root, extra):
        try:
            text = path.read_text(encoding="utf-8")
        except (OSError, UnicodeDecodeError) as error:
            problems.append(f"{path}: cannot read ({error})")
            continue
        rel = path.relative_to(root) if path.is_relative_to(root) else path
        for lineno, line in enumerate(text.splitlines(), 1):
            for match in ID_CALL.finditer(line):
                used.setdefault(match.group(2), f"{rel}:{lineno}")
            if path.suffix == ".qml" and "i18n-allow" not in line:
                for match in TEXT_PROPERTY.finditer(strip_line_comment(line)):
                    if match.group(3) not in ALLOWED_LITERALS:
                        problems.append(
                            f"{rel}:{lineno}: untranslated literal for {match.group(1)}: "
                            f"{match.group(2)}{match.group(3)}{match.group(2)} (use qsTrId)"
                        )

    # 1. IDs used in code are translated in both files
    for msg_id, where in sorted(used.items()):
        for lang, ts in ts_files.items():
            message = ts.by_id().get(msg_id)
            name = ts_path(root / "i18n", lang).name
            if message is None:
                problems.append(f"{where}: ID '{msg_id}' missing from {name}")
            elif not message.is_finished(lang):
                problems.append(f"{where}: ID '{msg_id}' not finished in {name}")
    return problems, used


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--root", default=str(REPO_ROOT), help="repository root (default: this checkout)")
    parser.add_argument("extra", nargs="*", help="additional source files to check")
    args = parser.parse_args(argv)

    root = Path(args.root).resolve()
    problems, used = check(root, args.extra)
    for problem in problems:
        print(problem)
    if problems:
        print(f"i18n_check: {len(problems)} problem(s)")
        return 1
    print(f"i18n_check: ok ({len(used)} IDs used in code)")
    return 0


if __name__ == "__main__":
    sys.exit(main())

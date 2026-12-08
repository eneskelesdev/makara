#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Translation consistency check (ADR-008). Exits 1 and lists every problem found.

    tools/i18n_check.py [--root DIR] [extra files...]

Checks, over <root>/src (C++) and <root>/qml (QML/JS) plus any extra files given:
  1. every qsTrId/qtTrId/QT_TRID_NOOP ID used in the code exists in <root>/i18n/makara_tr.ts and makara_en.ts with a
     finished translation (not unfinished/vanished/obsolete, not empty);
  2. numerus messages have the right number of forms (Turkish 1, English 2) in both files;
  3. QML does not give a user-visible property (text:, title:, placeholderText:, ToolTip.text:, Accessible.name:,
     Accessible.description:, label:, subtitle:, description:, caption:, also as `property string x:` declarations)
     a plain string literal anywhere in a value position of the line (whole value, ternary branch, `+`, `||`, `??`,
     `&&` operand) nor any template literal. Literals compared with ==/=== are not text.
     Allowed: "", "…", "·", and lines carrying an `i18n-allow` comment (e.g. the TMDB attribution, US-025);
  4. no text-based translation calls: qsTr(), qsTranslate(), qtTr(), tr(), QT_TR_NOOP(), QCoreApplication::translate()
     and friends;
  5. the English source text of a `//% "..."` comment equals the <source> of that ID in makara_en.ts (lupdate only
     warns about "Contradicting source strings" and leaves the message unfinished).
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
TEXT_PROPERTIES = (
    "text",
    "title",
    "placeholderText",
    "ToolTip.text",
    "Accessible.name",
    "Accessible.description",
    "label",
    "subtitle",
    "description",
    "caption",
)
# Property assignment at the start of a segment: `text:`, `readonly property string label:`, `Accessible.name:`.
PROPERTY_START = re.compile(
    r"^\s*(?:(?:readonly|required|default)\s+)*(?:property\s+[\w<>.]+\s+)?("
    + "|".join(re.escape(p) for p in TEXT_PROPERTIES)
    + r")\s*:(?!:)"
)
# Tokens after which a literal is a value (and so user-visible text) rather than, say, a function argument.
VALUE_PREFIXES = ("?", ":", "+", "||", "??", "&&")
COMPARISON = re.compile(r"^\s*(?:===?|!==?)")
# Text-based translation (ADR-008 forbids it): qsTr, qsTranslate, qtTr, QT_TR_NOOP, QT_TRANSLATE_NOOP,
# QCoreApplication::translate, ... and tr().
TEXT_BASED_CALL = re.compile(
    r"\b(qsTr|qsTranslate|qtTr|QT_TR(?:_N)?_NOOP|QT_TRANSLATE(?:_N)?_NOOP3?|Q\w*Application::translate)\s*\("
    r"|(?<![\w.>$])((?:\w+::)?tr)\s*\("
)
SOURCE_COMMENT = re.compile(r"^\s*//%(.*)$")
C_STRING = re.compile(r'"((?:\\.|[^"\\])*)"')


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


def tokenize(code):
    """Splits a line of QML/JS into segments at top-level `;`, `,`, `{` and `}`.

    Returns a list of segments; each segment is (text, literals) where literals are (start, end, quote, body) tuples
    with offsets relative to the segment text. An unterminated literal runs to the end of the line.
    """
    segments = []
    start = 0
    depth = 0
    literals = []
    i = 0
    while i < len(code):
        ch = code[i]
        if ch in "\"'`":
            j = i + 1
            while j < len(code) and code[j] != ch:
                j += 2 if code[j] == "\\" else 1
            end = min(j + 1, len(code))
            literals.append((i - start, end - start, ch, code[i + 1 : min(j, len(code))]))
            i = end
            continue
        if ch in "([":
            depth += 1
        elif ch in ")]":
            depth = max(depth - 1, 0)
        elif ch in ";{}" or (ch == "," and depth == 0):
            segments.append((code[start:i], literals))
            start, literals = i + 1, []
            if ch in "{}":
                depth = 0
        i += 1
    segments.append((code[start:], literals))
    return segments


def literal_problems(code):
    """Yields (property, quote, body) for every untranslated literal of a user-visible property on this line."""
    for segment, literals in tokenize(code):
        match = PROPERTY_START.match(segment)
        if not match:
            continue
        value_start = match.end()
        for start, end, quote, body in literals:
            if start < value_start:
                continue
            if quote == "`":
                yield match.group(1), quote, body
                continue
            if body in ALLOWED_LITERALS:
                continue
            before = segment[value_start:start].rstrip()
            in_value_position = before == "" or before.endswith(VALUE_PREFIXES)
            if in_value_position and not COMPARISON.match(segment[end:]):
                yield match.group(1), quote, body


def parse_source_comment(text):
    """Text of a `//% "a" "b"` comment (concatenated C string literals), or None."""
    parts = C_STRING.findall(text)
    if not parts:
        return None
    escapes = {"n": "\n", "t": "\t"}
    return "".join(re.sub(r"\\(.)", lambda m: escapes.get(m.group(1), m.group(1)), p) for p in parts)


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

    english = ts_files["en"].by_id() if "en" in ts_files else {}
    used = {}
    for path in source_files(root, extra):
        try:
            text = path.read_text(encoding="utf-8")
        except (OSError, UnicodeDecodeError) as error:
            problems.append(f"{path}: cannot read ({error})")
            continue
        rel = path.relative_to(root) if path.is_relative_to(root) else path
        pending_source = None
        for lineno, line in enumerate(text.splitlines(), 1):
            comment = SOURCE_COMMENT.match(line)
            if comment:
                part = parse_source_comment(comment.group(1))
                if part is not None:
                    pending_source = (pending_source or "") + part
                continue
            code = strip_line_comment(line)

            for match in ID_CALL.finditer(code):
                msg_id = match.group(2)
                used.setdefault(msg_id, f"{rel}:{lineno}")
                # 5. //% source text against the English catalog (the comment belongs to the next ID call)
                if pending_source is not None:
                    message = english.get(msg_id)
                    expected = message.element.findtext("source") if message is not None else None
                    if expected is not None and expected != pending_source:
                        problems.append(
                            f"{rel}:{lineno}: //% source text for '{msg_id}' is \"{pending_source}\" but "
                            f"makara_en.ts has \"{expected}\" (fix the comment or the .ts source)"
                        )
                    pending_source = None

            # 4. text-based translation calls
            for match in TEXT_BASED_CALL.finditer(code):
                name = match.group(1) or match.group(2)
                problems.append(f"{rel}:{lineno}: text-based translation {name}() is not allowed (use qsTrId/qtTrId)")

            # 3. untranslated literals of user-visible QML properties
            if path.suffix == ".qml" and "i18n-allow" not in line:
                for prop, quote, body in literal_problems(code):
                    kind = "template literal" if quote == "`" else "untranslated literal"
                    problems.append(f"{rel}:{lineno}: {kind} for {prop}: {quote}{body}{quote} (use qsTrId)")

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

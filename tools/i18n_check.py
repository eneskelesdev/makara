#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Translation consistency check (ADR-008). Exits 1 and lists every problem found.

    tools/i18n_check.py [--root DIR] [extra files...]

Checks, over <root>/src (C++) and <root>/qml (QML/JS) plus any extra files given:
  1. every qsTrId/qtTrId/QT_TRID_NOOP ID used in the code exists in <root>/i18n/makara_tr.ts and makara_en.ts with a
     finished translation (not unfinished/vanished/obsolete, not empty);
  2. numerus messages have the right number of forms (Turkish 1, English 2) in both files;
  3. QML does not give a user-visible property (text:, title:, placeholderText:, ToolTip.text:, Accessible.name:,
     Accessible.description:, label:, subtitle:, description:, caption:, also as `property string x:` declarations and
     as JS object keys) a plain string literal in a value position of its value expression (whole value, ternary
     branch, `+`, `||`, `??`, `&&` operand, parenthesised branch, `return` of a `{ ... }` block binding) nor any
     template literal. The value expression may span several lines (qmlformat wraps long ones); the problem is
     reported on the literal's own line. Literals compared with ==/=== are not text.
     Allowed: "", "…", "·", and literals on a line (or of a property whose name is on a line) carrying an
     `i18n-allow` comment (e.g. the TMDB attribution, US-025);
  4. no text-based translation calls: qsTr(), qsTranslate(), qtTr(), tr() (also obj->tr(), X::tr()), QT_TR_NOOP(),
     QCoreApplication::translate() and friends;
  5. the English source text of a `//% "..."` comment equals the <source> of that ID in makara_en.ts (lupdate only
     warns about "Contradicting source strings" and leaves the message unfinished);
  6. QML does not change the case of a text (font.capitalization): Turkish i/İ and ı/I would come out wrong.

IDs of the .ts files that no source uses are listed as a warning (texts of later tasks, or left over); they do not fail
the check.

Sources are tokenized (comments, strings, template and regex literals skipped as a whole), so text inside a comment or
a string is never taken for code.
"""
import argparse
import re
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from i18n_lib import ID_CALL_NAME, LANGUAGES, NUMERUS_FORMS, REPO_ROOT, TsFile, tokenize_source, ts_path  # noqa: E402

CPP_SUFFIXES = {".cpp", ".h", ".hpp", ".cc"}
QML_SUFFIXES = {".qml", ".js", ".mjs"}
# Language-neutral fillers and separators.
ALLOWED_LITERALS = {"", "…", "·"}
TEXT_PROPERTIES = {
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
}
PROPERTY_MODIFIERS = {"readonly", "required", "default"}
# First identifier of a possible text property head (`property`, a modifier, or the first part of a property name).
HEAD_FIRST = PROPERTY_MODIFIERS | {"property"} | {p.split(".")[0] for p in TEXT_PROPERTIES}
# Tokens after which a property head may start: `{ text: ...`, `; text: ...`, `, label: ...` (and a line start).
HEAD_AFTER = {"{", "}", ";", ","}
# Operators after which a literal is a value (and so user-visible text) rather than, say, a function argument.
# The ternary `:` is a value prefix too; an object-key `:` is not (the key gets its own check if it is a text key).
VALUE_PREFIXES = {"?", "+", "||", "??", "&&"}
COMPARISONS = {"==", "===", "!=", "!=="}
# A line break ends a property value at its top level unless the expression clearly goes on: the previous token is
# one of these, or the next line starts with one (qmlformat puts `?`/`:` at the start of wrapped lines).
CONTINUATION_OPS = {
    "?", ":", "+", "-", "*", "/", "%", "**", "||", "&&", "??", "==", "===", "!=", "!==", "<", ">", "<=", ">=",
    "&", "|", "^", "<<", ">>", ">>>", ".", "?.", "=", "=>", "!", "~",
}
# Text-based translation (ADR-008 forbids it); tr() and X::translate() are handled separately.
TEXT_BASED_NAME = re.compile(r"qsTr|qsTranslate|qtTr|QT_TR(?:_N)?_NOOP|QT_TRANSLATE(?:_N)?_NOOP3?")
APPLICATION_CLASS = re.compile(r"Q\w*Application")
SOURCE_COMMENT = re.compile(r"^//%(.*)$", re.S)
C_STRING = re.compile(r'"((?:\\.|[^"\\])*)"')


def source_files(root, extra):
    files = []
    for sub, suffixes in (("src", CPP_SUFFIXES), ("qml", QML_SUFFIXES)):
        base = root / sub
        if base.is_dir():
            files.extend(p for p in sorted(base.rglob("*")) if p.is_file() and p.suffix in suffixes)
    files.extend(Path(p) for p in extra)
    return files


def property_head(tokens, i):
    """(name, colon index) when a text-property head (`text:`, `readonly property string label:`,
    `Accessible.name:`) starts at tokens[i], else None."""
    n = len(tokens)

    def ident(k):
        return k < n and tokens[k].kind == "id"

    def op(k, text):
        return k < n and tokens[k].is_op(text)

    k = i
    while ident(k) and tokens[k].text in PROPERTY_MODIFIERS:
        k += 1
    if ident(k) and tokens[k].text == "property" and ident(k + 1):
        k += 2  # `property` and the type
        while op(k, ".") and ident(k + 1):
            k += 2
        if op(k, "<"):  # list<string>
            depth = 0
            while k < n:
                if tokens[k].is_op("<"):
                    depth += 1
                elif tokens[k].is_op(">"):
                    depth -= 1
                elif tokens[k].is_op(">>"):
                    depth -= 2
                k += 1
                if depth <= 0:
                    break
    if not ident(k):
        return None
    name = tokens[k].text
    k += 1
    while op(k, ".") and ident(k + 1):
        name += "." + tokens[k + 1].text
        k += 2
    if name in TEXT_PROPERTIES and op(k, ":"):
        return name, k
    return None


def value_literals(tokens, colon):
    """Yields the string/template literal tokens of the value expression after tokens[colon] that are user-visible
    text: template literals anywhere, string literals in a value position and not compared."""
    n = len(tokens)
    groups = []  # per open bracket: [is a value-position '(' group, open '?' count]
    ternaries = 0  # open '?' at the top level
    value_position = True  # a literal right here would be a value
    prev = tokens[colon]
    k = colon + 1
    while k < n:
        tok = tokens[k]
        if k > colon + 1 and tok.nl_before and not groups:
            if not (prev.kind == "op" and prev.text in CONTINUATION_OPS) and not (
                tok.kind == "op" and tok.text in CONTINUATION_OPS
            ):
                return
        next_value_position = False
        if tok.kind == "op":
            text = tok.text
            if text in ("(", "[", "{"):
                groups.append([text == "(" and value_position, 0])
                next_value_position = groups[-1][0]
            elif text in (")", "]", "}"):
                if not groups:
                    return
                groups.pop()
            elif text in (";", ",") and not groups:
                return
            elif text == "?":
                if groups:
                    groups[-1][1] += 1
                else:
                    ternaries += 1
                next_value_position = True
            elif text == ":":
                if groups and groups[-1][1]:
                    groups[-1][1] -= 1
                    next_value_position = True
                elif not groups and ternaries:
                    ternaries -= 1
                    next_value_position = True
            elif text in VALUE_PREFIXES:
                next_value_position = True
        elif tok.kind == "id":
            next_value_position = tok.text == "return"
        elif tok.kind == "tpl":
            yield tok
        elif tok.kind == "str" and value_position and tok.body not in ALLOWED_LITERALS:
            following = tokens[k + 1] if k + 1 < n else None
            if following is None or not (following.kind == "op" and following.text in COMPARISONS):
                yield tok
        value_position = next_value_position
        prev = tok
        k += 1


def literal_problems(tokens, allow_lines):
    """Yields (line, property, quote, body) for every untranslated literal of a user-visible QML property."""
    reported = set()
    for i, tok in enumerate(tokens):
        if tok.kind != "id" or tok.text not in HEAD_FIRST:
            continue
        if i and not tok.nl_before and not tokens[i - 1].is_op(*HEAD_AFTER):
            continue
        head = property_head(tokens, i)
        if head is None:
            continue
        name, colon = head
        head_allowed = tok.line in allow_lines or tokens[colon].line in allow_lines
        for literal in value_literals(tokens, colon):
            if id(literal) in reported or head_allowed or literal.line in allow_lines:
                continue
            reported.add(id(literal))
            yield literal.line, name, literal.quote, literal.body


def text_based_call(tokens, i, cpp):
    """Name of the text-based translation call at tokens[i] (an identifier followed by '('), or None."""
    name = tokens[i].text
    prev = tokens[i - 1] if i else None
    qualifier = tokens[i - 2] if i >= 2 and prev.is_op("::") and tokens[i - 2].kind == "id" else None
    if TEXT_BASED_NAME.fullmatch(name):
        return name
    if name == "translate" and qualifier is not None and APPLICATION_CLASS.fullmatch(qualifier.text):
        return f"{qualifier.text}::translate"
    if name == "tr":
        if qualifier is not None:
            return f"{qualifier.text}::tr"
        if prev is not None and (prev.is_op("?.") or (prev.is_op(".") and not cpp) or prev.text == "function"):
            return None  # JS method or function of its own called tr
        return "tr"
    return None


def parse_source_comment(text):
    """Text of a `//% "a" "b"` comment (concatenated C string literals), or None."""
    parts = C_STRING.findall(text)
    if not parts:
        return None
    escapes = {"n": "\n", "t": "\t"}
    return "".join(re.sub(r"\\(.)", lambda m: escapes.get(m.group(1), m.group(1)), p) for p in parts)


def scan_file(path, text, rel, english, used, problems):
    cpp = path.suffix in CPP_SUFFIXES
    tokens, comments = tokenize_source(text, cpp=cpp)
    pending_source = None
    comment_index = 0
    for i, tok in enumerate(tokens):
        # //% comments belong to the next ID call
        while comment_index < len(comments) and comments[comment_index].index <= i:
            comment = SOURCE_COMMENT.match(comments[comment_index].text)
            if comment:
                part = parse_source_comment(comment.group(1))
                if part is not None:
                    pending_source = (pending_source or "") + part
            comment_index += 1
        if tok.kind != "id" or i + 1 >= len(tokens) or not tokens[i + 1].is_op("("):
            continue
        if ID_CALL_NAME.fullmatch(tok.text):
            argument = tokens[i + 2] if i + 2 < len(tokens) else None
            if argument is None or argument.kind != "str":
                continue
            msg_id = argument.body
            used.setdefault(msg_id, f"{rel}:{tok.line}")
            # 5. //% source text against the English catalog
            if pending_source is not None:
                message = english.get(msg_id)
                expected = message.element.findtext("source") if message is not None else None
                if expected is not None and expected != pending_source:
                    problems.append(
                        f"{rel}:{tok.line}: //% source text for '{msg_id}' is \"{pending_source}\" but "
                        f"makara_en.ts has \"{expected}\" (fix the comment or the .ts source)"
                    )
                pending_source = None
            continue
        # 4. text-based translation calls
        name = text_based_call(tokens, i, cpp)
        if name is not None:
            problems.append(f"{rel}:{tok.line}: text-based translation {name}() is not allowed (use qsTrId/qtTrId)")

    # 6. case conversion; 3. untranslated literals of user-visible QML properties
    if path.suffix == ".qml":
        for tok in tokens:
            if tok.kind == "id" and tok.text == "capitalization":
                problems.append(f"{rel}:{tok.line}: font.capitalization is not allowed")
        allow_lines = set()
        for comment in comments:
            if "i18n-allow" in comment.text:
                allow_lines.add(comment.line)
        for line, prop, quote, body in literal_problems(tokens, allow_lines):
            kind = "template literal" if quote == "`" else "untranslated literal"
            problems.append(f"{rel}:{line}: {kind} for {prop}: {quote}{body}{quote} (use qsTrId)")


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
        scan_file(path, text, rel, english, used, problems)

    # 1. IDs used in code are translated in both files
    for msg_id, where in sorted(used.items()):
        for lang, ts in ts_files.items():
            message = ts.by_id().get(msg_id)
            name = ts_path(root / "i18n", lang).name
            if message is None:
                problems.append(f"{where}: ID '{msg_id}' missing from {name}")
            elif not message.is_finished(lang):
                problems.append(f"{where}: ID '{msg_id}' not finished in {name}")
    unused = sorted({message.id for ts in ts_files.values() for message in ts.messages} - used.keys())
    return problems, used, unused


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--root", default=str(REPO_ROOT), help="repository root (default: this checkout)")
    parser.add_argument("extra", nargs="*", help="additional source files to check")
    args = parser.parse_args(argv)

    root = Path(args.root).resolve()
    problems, used, unused = check(root, args.extra)
    if unused:
        print(f"i18n_check: warning: {len(unused)} IDs not used in code: {', '.join(unused)}")
    for problem in problems:
        print(problem)
    if problems:
        print(f"i18n_check: {len(problems)} problem(s)")
        return 1
    print(f"i18n_check: ok ({len(used)} IDs used in code)")
    return 0


if __name__ == "__main__":
    sys.exit(main())

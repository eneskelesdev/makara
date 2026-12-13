# SPDX-License-Identifier: GPL-3.0-or-later
"""Shared helpers for the i18n tools (ADR-008): reading and writing Qt Linguist .ts files in the same layout as lupdate,
so that tools/i18n_import.py and `cmake --build --preset dev --target update_translations` do not fight over formatting.

Python 3 standard library only.
"""
import re
import xml.etree.ElementTree as ET
from pathlib import Path

REPO_ROOT = Path(__file__).resolve().parent.parent
LANGUAGES = {"en": "en_US", "tr": "tr_TR"}
# Number of plural forms Qt uses per language (Turkish: one form, English: singular + plural).
NUMERUS_FORMS = {"en": 2, "tr": 1}
# Translation types that lrelease does not compile (or compiles as untranslated).
NOT_FINISHED_TYPES = {"unfinished", "vanished", "obsolete"}


def ts_path(directory, lang):
    return Path(directory) / f"makara_{lang}.ts"


def protect(text):
    """XML escaping as done by lupdate's TS writer."""
    out = []
    for ch in text:
        if ch == "&":
            out.append("&amp;")
        elif ch == "<":
            out.append("&lt;")
        elif ch == ">":
            out.append("&gt;")
        elif ch == '"':
            out.append("&quot;")
        elif ch == "'":
            out.append("&apos;")
        elif ord(ch) < 0x20 and ch not in "\n\t":
            out.append(f"&#x{ord(ch):x};")
        else:
            out.append(ch)
    return "".join(out)


class Message:
    """One <message> element. `element` keeps unknown children (comments, extra-*, oldsource) verbatim."""

    def __init__(self, element):
        self.element = element

    @property
    def id(self):
        return self.element.get("id", "")

    @property
    def numerus(self):
        return self.element.get("numerus") == "yes"

    @property
    def translation(self):
        return self.element.find("translation")

    def forms(self):
        tr = self.translation
        if tr is None:
            return []
        if self.numerus:
            return [(f.text or "") for f in tr.findall("numerusform")]
        return [tr.text or ""]

    def is_finished(self, lang=None):
        tr = self.translation
        if tr is None or tr.get("type") in NOT_FINISHED_TYPES:
            return False
        forms = self.forms()
        if not forms or any(f == "" for f in forms):
            return False
        if self.numerus and lang in NUMERUS_FORMS and len(forms) != NUMERUS_FORMS[lang]:
            return False
        return True


class TsFile:
    def __init__(self, language, messages=None, extra_contexts=None):
        self.language = language
        self.messages = messages or []
        # Contexts other than the unnamed ID-based one are preserved verbatim (none are expected).
        self.extra_contexts = extra_contexts or []

    @classmethod
    def load(cls, path):
        root = ET.parse(path).getroot()
        messages, extra = [], []
        for ctx in root.findall("context"):
            name = ctx.findtext("name") or ""
            if name:
                extra.append(ctx)
                continue
            messages.extend(Message(m) for m in ctx.findall("message"))
        return cls(root.get("language", ""), messages, extra)

    def by_id(self):
        return {m.id: m for m in self.messages if m.id}

    def serialize(self):
        lines = [
            '<?xml version="1.0" encoding="utf-8"?>',
            "<!DOCTYPE TS>",
            f'<TS version="2.1" language="{self.language}">',
            "<context>",
            "    <name></name>",
        ]
        for message in self.messages:
            lines.extend(_write_element(message.element, 1))
        lines.append("</context>")
        for ctx in self.extra_contexts:
            lines.extend(_write_element(ctx, 0))
        lines.append("</TS>")
        return "\n".join(lines) + "\n"

    def save(self, path):
        data = self.serialize()
        path = Path(path)
        if path.exists() and path.read_text(encoding="utf-8") == data:
            return False
        path.write_text(data, encoding="utf-8")
        return True


def _attrs(element):
    return "".join(f' {k}="{protect(v)}"' for k, v in element.attrib.items())


def _write_element(element, depth):
    pad = "    " * depth
    children = list(element)
    text = element.text or ""
    if not children:
        return [f"{pad}<{element.tag}{_attrs(element)}>{protect(text)}</{element.tag}>"]
    lines = [f"{pad}<{element.tag}{_attrs(element)}>"]
    for child in children:
        lines.extend(_write_element(child, depth + 1))
    lines.append(f"{pad}</{element.tag}>")
    return lines


def make_message(msg_id, source, forms, numerus, finished=True):
    """Builds a <message> element. `forms` is a list (numerus) or a single string."""
    element = ET.Element("message", {"id": msg_id})
    if numerus:
        element.set("numerus", "yes")
    ET.SubElement(element, "source").text = source
    translation = ET.SubElement(element, "translation")
    if not finished:
        translation.set("type", "unfinished")
    if numerus:
        for form in forms:
            ET.SubElement(translation, "numerusform").text = form
    else:
        translation.text = forms
    return element


# Names of the ID-based calls: qsTrId("id") (QML), qtTrId("id") (C++) and the deferred QT_TRID_NOOP("id") /
# QT_TRID_N_NOOP("id") (both).
ID_CALL_NAME = re.compile(r"q[st]TrId|QT_TRID(?:_N)?_NOOP")


class Token:
    """One significant token of a source file (comments and whitespace are not tokens).

    kind: "id" (identifier/keyword), "num", "str" (quote is ' or "), "tpl" (template literal), "regex", "op".
    For "str" and "tpl", `body` is the text between the delimiters, escapes kept as written.
    `nl_before` is true when a line break (or a comment containing one) separates the token from the previous one.
    """

    __slots__ = ("kind", "text", "line", "nl_before", "quote", "body")

    def __init__(self, kind, text, line, nl_before, quote=None, body=None):
        self.kind = kind
        self.text = text
        self.line = line
        self.nl_before = nl_before
        self.quote = quote
        self.body = body

    def is_op(self, *texts):
        return self.kind == "op" and self.text in texts

    def __repr__(self):
        return f"Token({self.kind}, {self.text!r}, line {self.line})"


class Comment:
    """A // or /* */ comment; `index` is the number of tokens before it (its position in the token stream)."""

    __slots__ = ("text", "line", "index")

    def __init__(self, text, line, index):
        self.text = text
        self.line = line
        self.index = index


_SPACE = re.compile(r"[ \t\r\f\v]+")
_LINE_COMMENT = re.compile(r"//[^\n]*")
_BLOCK_COMMENT = re.compile(r"/\*.*?(?:\*/|\Z)", re.S)
_IDENT = re.compile(r"(?:[^\W\d]|\$)[\w$]*")
_NUMBER_JS = re.compile(r"\d[\w.]*")
_NUMBER_CPP = re.compile(r"\d(?:[\w.]|'(?=\w))*")  # digit separators: 1'000'000
_STRING = {q: re.compile(q + r"(?:\\.|[^" + q + r"\\\n])*" + q + "?", re.S) for q in "\"'"}
_RAW_PREFIXES = {"R", "LR", "uR", "UR", "u8R"}
_RAW_STRING = re.compile(r'"([^()\\\s]{0,16})\(')
_REGEX = re.compile(r"/(?![*/])(?:\\.|\[(?:\\.|[^\]\\\n])*\]|[^/\\\n\[])+/[\w$]*")
_OPERATOR = re.compile(
    r">>>=|===|!==|\*\*=|<<=|>>=|>>>|\.\.\.|->\*|::|->|=>|==|!=|<=|>=|&&|\|\||\?\?|\?\.(?!\d)|\+\+|--"
    r"|[-+*/%&|^]=|\*\*|<<|>>|."
)
# Keywords after which `/` starts a regular expression literal rather than a division (JS).
_REGEX_AFTER_KEYWORDS = {"return", "typeof", "case", "in", "of", "new", "delete", "void", "throw", "else", "do"}


def _skip_template(text, i):
    """End index (exclusive) of the template literal starting at text[i] == '`'; unterminated runs to the end."""
    n = len(text)
    i += 1
    while i < n:
        ch = text[i]
        if ch == "\\":
            i += 2
        elif ch == "`":
            return i + 1
        elif text.startswith("${", i):
            i = _skip_substitution(text, i + 2)
        else:
            i += 1
    return n


def _skip_substitution(text, i):
    """End index (exclusive) of a `${ ... }` substitution whose body starts at text[i]."""
    n = len(text)
    depth = 1
    while i < n:
        ch = text[i]
        if ch in "\"'":
            i = _STRING[ch].match(text, i).end()
            continue
        if ch == "`":
            i = _skip_template(text, i)
            continue
        if text.startswith("//", i):
            i = _LINE_COMMENT.match(text, i).end()
            continue
        if text.startswith("/*", i):
            i = _BLOCK_COMMENT.match(text, i).end()
            continue
        if ch == "{":
            depth += 1
        elif ch == "}":
            depth -= 1
            if depth == 0:
                return i + 1
        i += 1
    return n


def tokenize_source(text, cpp=False):
    """Splits C++ (cpp=True) or QML/JS source into (tokens, comments).

    Comments and string/template/regex literals are recognised as a whole, so text inside them is never mistaken for
    code and vice versa. Not a full lexer: it only has to be right about where literals and comments start and end.
    C++: raw strings (R"x(...)x") and digit separators. JS: template literals (with nested `${}`) and regex literals.
    """
    tokens, comments = [], []
    n = len(text)
    i = 0
    line = 1
    nl_before = True
    number = _NUMBER_CPP if cpp else _NUMBER_JS

    def add(kind, end, **extra):
        nonlocal i, line, nl_before
        tok_text = text[i:end]
        tokens.append(Token(kind, tok_text, line, nl_before, **extra))
        line += tok_text.count("\n")
        nl_before = False
        i = end

    while i < n:
        ch = text[i]
        if ch == "\n":
            line += 1
            nl_before = True
            i += 1
            continue
        match = _SPACE.match(text, i)
        if match:
            i = match.end()
            continue
        if ch == "/" and i + 1 < n and text[i + 1] in "/*":
            match = (_LINE_COMMENT if text[i + 1] == "/" else _BLOCK_COMMENT).match(text, i)
            comment = match.group()
            comments.append(Comment(comment, line, len(tokens)))
            if "\n" in comment:
                line += comment.count("\n")
                nl_before = True
            i = match.end()
            continue
        if ch in "\"'":
            end = _STRING[ch].match(text, i).end()
            closed = end - i >= 2 and text[end - 1] == ch
            add("str", end, quote=ch, body=text[i + 1 : end - 1 if closed else end])
            continue
        if ch == "`" and not cpp:
            end = _skip_template(text, i)
            closed = text[end - 1] == "`" and end - i >= 2
            add("tpl", end, quote=ch, body=text[i + 1 : end - 1 if closed else end])
            continue
        match = _IDENT.match(text, i)
        if match:
            raw = _RAW_STRING.match(text, match.end()) if cpp and match.group() in _RAW_PREFIXES else None
            if raw:
                closing = ")" + raw.group(1) + '"'
                stop = text.find(closing, raw.end())
                end = n if stop < 0 else stop + len(closing)
                add("str", end, quote='"', body=text[raw.end() : stop if stop >= 0 else n])
            else:
                add("id", match.end())
            continue
        match = number.match(text, i)
        if match:
            add("num", match.end())
            continue
        if ch == "/" and not cpp:
            prev = tokens[-1] if tokens else None
            regex_allowed = (
                prev is None
                or (prev.kind == "op" and prev.text not in (")", "]", "}", "++", "--"))
                or (prev.kind == "id" and prev.text in _REGEX_AFTER_KEYWORDS)
            )
            match = _REGEX.match(text, i) if regex_allowed else None
            if match:
                add("regex", match.end())
                continue
        add("op", _OPERATOR.match(text, i).end())
    return tokens, comments

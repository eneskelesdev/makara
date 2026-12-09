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


# qsTrId("id") (QML), qtTrId("id") (C++) and the deferred QT_TRID_NOOP("id") / QT_TRID_N_NOOP("id") (both).
ID_CALL = re.compile(r"""\b(?:q[st]TrId|QT_TRID(?:_N)?_NOOP)\s*\(\s*(["'])((?:\\.|(?!\1).)*)\1""")

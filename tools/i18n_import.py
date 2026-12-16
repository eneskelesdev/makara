#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Imports the prototype UI strings (docs/design/prototype/assets/i18n.js) into i18n/makara_tr.ts and
i18n/makara_en.ts (ADR-008).

    tools/i18n_import.py [path/to/i18n.js] [--ts-dir i18n]

Rules:
  * every a('key', 'tr', 'en') call becomes <message id="key">; the English text is the <source>;
  * {x} placeholders become %1, %2, ... numbered per key in order of first appearance, reading the English text
    left to right and then the Turkish text (for names that only occur there);
  * key_one / key_other pairs merge into one numerus message "key" ({n} -> %Ln): Turkish gets one form (the _other
    text), English two (_one, _other). A plain a('key', ...) next to such a pair is absorbed by the numerus message;
  * application-only IDs that are not in the prototype (APP_MESSAGES, e.g. app_name) are added as well.

Idempotent: existing messages (and their translations) are kept as they are; only missing IDs are appended, and
messages whose translation is still empty and unfinished are filled in. A second run does not change the files.
"""
import argparse
import re
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from i18n_lib import LANGUAGES, REPO_ROOT, Message, TsFile, make_message, ts_path  # noqa: E402

DEFAULT_JS = REPO_ROOT / "docs" / "design" / "prototype" / "assets" / "i18n.js"
DEFAULT_TS_DIR = REPO_ROOT / "i18n"

# IDs used by the application that the prototype does not define: (id, tr, en) in the prototype's {x} syntax.
APP_MESSAGES = [
    ("app_name", "Makara", "Makara"),
    # Fmt.durationMinutes(): "2 sa 4 dk" / "2 h 4 min", "2 sa" / "2 h", "52 dk" / "52 min".
    ("fmt_duration_hm", "{h} sa {m} dk", "{h} h {m} min"),
    ("fmt_duration_h", "{h} sa", "{h} h"),
    ("fmt_duration_m", "{m} dk", "{m} min"),
]

PLACEHOLDER = re.compile(r"\{(\w+)\}")
JS_STRING = r"'((?:\\.|[^'\\])*)'"
CALL = re.compile(r"\ba\(\s*" + JS_STRING + r"\s*,\s*" + JS_STRING + r"\s*,\s*" + JS_STRING + r"\s*\)")
JS_ESCAPES = {"n": "\n", "t": "\t", "r": "\r", "0": "\0", "b": "\b", "f": "\f", "v": "\v"}


def js_unescape(text):
    def repl(match):
        body = match.group(1)
        if body[0] == "u":
            return chr(int(body[1:], 16))
        return JS_ESCAPES.get(body, body)

    return re.sub(r"\\(u[0-9a-fA-F]{4}|.)", repl, text)


def parse_js(path):
    """Returns {key: (tr, en)} in file order (a later duplicate wins, as in the prototype)."""
    entries = {}
    for match in CALL.finditer(Path(path).read_text(encoding="utf-8")):
        key, tr, en = (js_unescape(g) for g in match.groups())
        entries[key] = (tr, en)
    return entries


def placeholder_order(*texts):
    order = []
    for text in texts:
        for name in PLACEHOLDER.findall(text):
            if name not in order:
                order.append(name)
    return order


def convert(text, numbers, plural):
    def repl(match):
        name = match.group(1)
        if plural and name == "n":
            return "%Ln"
        return f"%{numbers[name]}"

    return PLACEHOLDER.sub(repl, text)


def build_catalog(entries):
    """Returns an ordered list of (id, numerus, {lang: forms}, source) ready to be written to .ts files.
    For numerus messages forms is a list, otherwise a string."""
    plural_bases = []
    for key in entries:
        for suffix in ("_one", "_other"):
            if key.endswith(suffix):
                base = key[: -len(suffix)]
                if base + "_one" in entries and base + "_other" in entries and base not in plural_bases:
                    plural_bases.append(base)
    plural_keys = {b + s for b in plural_bases for s in ("_one", "_other")}

    catalog, seen = [], set()
    for key, (tr, en) in entries.items():
        base = key[: key.rindex("_")] if key in plural_keys else key
        if base in seen:
            continue
        seen.add(base)
        if base in plural_bases:
            tr_one, en_one = entries[base + "_one"]
            tr_other, en_other = entries[base + "_other"]
            order = [n for n in placeholder_order(en_other, en_one, tr_other, tr_one) if n != "n"]
            numbers = {name: i + 1 for i, name in enumerate(order)}
            forms = {
                "tr": [convert(tr_other, numbers, True)],
                "en": [convert(en_one, numbers, True), convert(en_other, numbers, True)],
            }
            catalog.append((base, True, forms, forms["en"][-1]))
        else:
            numbers = {name: i + 1 for i, name in enumerate(placeholder_order(en, tr))}
            forms = {"tr": convert(tr, numbers, False), "en": convert(en, numbers, False)}
            catalog.append((base, False, forms, forms["en"]))
    return catalog


def merge_into(ts, catalog, lang):
    existing = ts.by_id()
    changed = False
    for msg_id, numerus, forms, source in catalog:
        message = existing.get(msg_id)
        if message is None:
            ts.messages.append(_new_message(msg_id, numerus, forms[lang], source))
            changed = True
            continue
        translation = message.translation
        if (
            translation is not None
            and translation.get("type") == "unfinished"
            and all(f == "" for f in message.forms())
            and message.numerus == numerus
        ):
            index = ts.messages.index(message)
            ts.messages[index] = _new_message(msg_id, numerus, forms[lang], message.element.findtext("source") or source)
            changed = True
    return changed


def _new_message(msg_id, numerus, forms, source):
    return Message(make_message(msg_id, source, forms, numerus))


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("js", nargs="?", default=str(DEFAULT_JS), help="prototype i18n.js")
    parser.add_argument("--ts-dir", default=str(DEFAULT_TS_DIR), help="directory of makara_<lang>.ts")
    args = parser.parse_args(argv)

    entries = parse_js(args.js)
    if not entries:
        print(f"error: no a('key', 'tr', 'en') calls found in {args.js}", file=sys.stderr)
        return 1
    for msg_id, tr, en in APP_MESSAGES:
        entries.setdefault(msg_id, (tr, en))
    catalog = build_catalog(entries)

    for key, (tr, en) in entries.items():
        if set(PLACEHOLDER.findall(tr)) != set(PLACEHOLDER.findall(en)):
            print(f"warning: {key}: Turkish and English use different placeholders", file=sys.stderr)

    ts_dir = Path(args.ts_dir)
    ts_dir.mkdir(parents=True, exist_ok=True)
    for lang, locale in LANGUAGES.items():
        path = ts_path(ts_dir, lang)
        ts = TsFile.load(path) if path.exists() else TsFile(locale)
        merge_into(ts, catalog, lang)
        written = ts.save(path)
        print(f"{path}: {len(ts.messages)} messages{' (updated)' if written else ' (unchanged)'}")
    return 0


if __name__ == "__main__":
    sys.exit(main())

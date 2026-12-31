#!/usr/bin/python3
# Rewrites src/i18n/en.json, the list of every text the app shows, from the
# sources. Run it after changing one; the tests fail when it is out of step.
import json
import pathlib
import re

root = pathlib.Path(__file__).resolve().parent.parent / "src"
singular = {"places hold": "place holds", "copies": "copy", "folders are": "folder is"}
call = re.compile(r'\b(?:qsTr|tr)\(\s*((?:"(?:[^"\\]|\\.)*"\s*)+)(,\s*""\s*,)?')
texts = {}
for path in sorted([*root.glob("*.qml"), *root.glob("*.cpp"), *root.glob("*.h")]):
    code = re.sub(r"^\s*//.*$", "", path.read_text(encoding="utf-8"), flags=re.M)
    for match in call.finditer(code):
        text = "".join(json.loads(part) for part in re.findall(r'"(?:[^"\\]|\\.)*"', match[1]))
        if match[2]:
            one = text
            for many, single in singular.items():
                one = one.replace(many, single)
            if one == text:
                one = re.sub(r"(%Ln \w+?)s\b", r"\1", text)
            texts[text] = {"one": one, "other": text}
        else:
            texts.setdefault(text, text)
(root / "i18n/en.json").write_text(json.dumps(texts, indent=2, ensure_ascii=False, sort_keys=True) + "\n", encoding="utf-8")

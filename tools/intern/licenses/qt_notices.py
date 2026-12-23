#!/usr/bin/env python3
"""Writes licenses/Qt-THIRD-PARTY-NOTICES.txt: the notices of the code of others inside Qt.

Reads the qt_attribution.json files of Qt source trees. Give the trees of every module that is
delivered (qtbase, qtsvg, qtwayland) and of every Qt version that a package is built with.

Usage: py qt_notices.py --out <file> <version>=<folder of a module> ...
Example: py qt_notices.py --out licenses/Qt-THIRD-PARTY-NOTICES.txt 6.8.1=qtbase-6.8.1 6.8.1=qtsvg-6.8.1
Exit: 0 written, 1 a license text is missing
"""
import argparse
import json
import pathlib
import re
import sys

# Parts that are not in the delivered libraries: build tools, tests, other systems.
SKIPPED = ("cmake/", "tests/", "examples/", "util/", "src/testlib/", "src/testinternal/",
           "src/3rdparty/android", "src/3rdparty/gradle", "src/3rdparty/wasm", "src/3rdparty/sqlite")


def as_list(value):
    return value if isinstance(value, list) else [value] if value else []


def read_text(path):
    text = path.read_text(encoding="utf-8", errors="replace").replace("\r\n", "\n")
    return "\n".join(line.rstrip() for line in text.replace("\f", "").strip("\n").split("\n"))


def license_texts(tree, folder, entry):
    files = [folder / name for name in as_list(entry.get("LicenseFile")) + as_list(entry.get("LicenseFiles"))]
    if not files:
        names = [n for n in re.split(r"\s+(?:AND|OR|WITH)\s+|[()]", entry["LicenseId"]) if n]
        files = [tree / "LICENSES" / (name + ".txt") for name in names]
    return [read_text(file) for file in files]


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--out", required=True)
    parser.add_argument("trees", nargs="+")
    options = parser.parse_args()

    parts, texts, versions = {}, [], []
    for item in options.trees:
        version, _, name = item.partition("=")
        tree = pathlib.Path(name)
        if version not in versions:
            versions.append(version)
        for file in sorted(tree.rglob("qt_attribution.json")):
            if file.relative_to(tree).as_posix().startswith(SKIPPED):
                continue
            # Some of the files have line breaks inside of a string.
            data = json.loads(file.read_text(encoding="utf-8"), strict=False)
            for entry in as_list(data):
                if entry.get("QtParts", ["libs"]) == ["tools"]:
                    continue
                numbers = []
                for text in license_texts(tree, file.parent, entry):
                    if text not in texts:
                        texts.append(text)
                    numbers.append(texts.index(text) + 1)
                copyright_text = "\n".join(as_list(entry.get("Copyright"))).strip()
                key = (entry["Name"], entry.get("Version", ""), copyright_text, tuple(numbers))
                parts.setdefault(key, (entry, []))[1].append(version)

    if not parts:
        sys.exit("no qt_attribution.json was found")

    rule = "=" * 78
    out = ["Code of others inside the Qt libraries",
           "", "This program is delivered with shared libraries of Qt. They contain the parts",
           "listed here, each under the license named with it. The full texts follow the list.",
           "Not every part is in the libraries of every system.",
           "", "Qt versions: " + ", ".join(versions),
           "", "Portions of this software are copyright (c) The FreeType Project",
           "(https://freetype.org). All rights reserved.",
           "This software is based in part on the work of the Independent JPEG Group.", ""]
    for (name, version, copyright_text, numbers), (entry, used) in sorted(parts.items(), key=lambda p: (p[0][0].lower(), p[0][1])):
        out += [rule, name + (" " + version if version else ""), ""]
        out.append("Qt:        " + ", ".join(sorted(set(used), key=versions.index)))
        out.append("License:   " + entry["LicenseId"] + ", text " + ", ".join(str(n) for n in numbers))
        if entry.get("Homepage"):
            out.append("Homepage:  " + entry["Homepage"])
        out += [line.rstrip() for line in copyright_text.split("\n") if line.strip()] + [""]
    for number, text in enumerate(texts, 1):
        out += [rule, "Text %d" % number, rule, "", text, ""]

    path = pathlib.Path(options.out)
    path.write_text("\n".join(out), encoding="utf-8", newline="\r\n")
    print("wrote %s: %d parts, %d texts" % (path, len(parts), len(texts)))


if __name__ == "__main__":
    main()

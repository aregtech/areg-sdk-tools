# ---------------------------------------------------------------------------
# Copyright (c) 2026-2027 Aregtech (Artak Avetyan).
#
# tools/intern/rules/rules.py -- the rule registry is the source, the constants are output.
#
#   python tools/intern/rules/rules.py             regenerate, report what moved, exit 0
#   python tools/intern/rules/rules.py --check     do not write; exit 1 when anything differs
#   python tools/intern/rules/rules.py --strict    also fail on a coverage or literal finding
#
# Reads the registry named in rules.config.json and writes
#
#   sources/lusan/model/common/DocRules.hpp     Lusan's constants and its table
#
# then compares the registry with every copy listed in the config. The code generator owns the
# registry and writes its own constants; this script never writes into another checkout.
#
# areg-sdk is found by --areg-root, then by AREG_SDK_ROOT, then as the folder areg-sdk beside
# this repository.
#
# Regenerating is the default because a stale generated file is a one command fix, not a reason
# to refuse to compile. What the run prints is the list of rules whose generated text changed,
# so the drift is still visible before it is committed.
#
# Four things are checked beyond the generation itself:
#
#   COVERAGE  a rule the registry marks implemented in Lusan, that Lusan never names
#   ORPHAN    a rule number a source reports, that no registry row carries
#   LITERAL   a bare number at a reporting call where a generated constant already exists
#   DOCUMENTS a row that declares fewer document kinds than its validator emits it for
#
# The generated header keeps its own compile time uniqueness assert, so a number that means two
# things inside one tool cannot compile; comparing the registry with the published copy is what
# stops the two tools from disagreeing about the same number.
# ---------------------------------------------------------------------------

from __future__ import annotations

import argparse
import json
import os
import re
import sys
import xml.etree.ElementTree as ElementTree
from pathlib import Path
from typing import Any, Iterable

BAND_ORDER = ("error", "warning", "information")
BAND_FLAG = {"error": "BandError", "warning": "BandWarning", "information": "BandInformation"}
DOCUMENT_ORDER = ("dtml", "siml", "fsml")
DOCUMENT_FLAG = {"dtml": "DocDataType", "siml": "DocInterface", "fsml": "DocStateMachine"}
SEVERITY_BAND = {"Error": "error", "Warning": "warning", "Info": "information"}


class Rule:
    """One <Rule> row of the registry."""

    def __init__(self, node: ElementTree.Element):
        self.number = int(node.get("Number", "0"))
        self.name = node.get("Name", "")
        self.section = node.get("Section", "shared")
        self.bands = split_words(node.get("Bands", ""))
        self.has_documents = node.get("Documents") is not None
        self.documents = split_words(node.get("Documents", ""))
        summary = node.find("Summary")
        self.summary = " ".join((summary.text or "").split()) if summary is not None else ""
        fix = node.find("Fix")
        self.fix = " ".join((fix.text or "").split()) if fix is not None else ""

        flags = node.find("Implemented")
        self.in_lusan = (flags is not None) and (flags.get("Lusan") == "true")


def split_words(text: str) -> list[str]:
    return [word for word in text.split() if word]


# --- configuration ----------------------------------------------------------


# Placeholder in the config, command line attribute, environment variable, sibling folder name.
CHECKOUTS = (
    ("aregRoot", "areg_root", "AREG_SDK_ROOT", "areg-sdk"),
)


def find_checkouts(root: Path, arguments: argparse.Namespace) -> dict[str, Path]:
    """The folder of every other checkout the config names, present or not."""
    found: dict[str, Path] = {}
    for key, attribute, variable, sibling in CHECKOUTS:
        value = getattr(arguments, attribute) or os.environ.get(variable) or str(root.parent / sibling)
        found[key] = Path(value).resolve()
    return found


def load_config(root: Path, path: Path, checkouts: dict[str, Path]) -> dict[str, Any]:
    """Reads the config and expands the checkout placeholders in every path it holds."""
    raw = json.loads(path.read_text(encoding="utf-8"))

    def expand(value: Any) -> Any:
        if isinstance(value, str):
            for key, folder in checkouts.items():
                value = value.replace("{" + key + "}", folder.as_posix())
            return value
        if isinstance(value, list):
            return [expand(item) for item in value]
        if isinstance(value, dict):
            return {key: expand(item) for key, item in value.items()}
        return value

    config = expand(raw)
    config["root"] = root
    return config


def resolve(root: Path, value: str) -> Path:
    """A config path: absolute as written, otherwise relative to the repository root."""
    candidate = Path(value)
    return candidate if candidate.is_absolute() else (root / candidate)


# --- text shaping -----------------------------------------------------------
#
# Every helper here decides the shape of a generated line. They are the whole of the formatting
# contract, so a change of style is a change in one place.


def wrap(text: str, width: int) -> list[str]:
    """Greedy word wrap, the only line breaking the generated files use."""
    lines: list[str] = []
    line = ""
    for word in text.split():
        if line and (len(line) + 1 + len(word)) > width:
            lines.append(line)
            line = word
        else:
            line = f"{line} {word}" if line else word

    if line:
        lines.append(line)

    return lines


def doc_block(text: str, width: int = 81) -> list[str]:
    """One summary as a doxygen block, at the width the header is written to."""
    lines = wrap(text, width)
    out = ["    /**"]
    for index, line in enumerate(lines):
        out.append(("     * \\brief   " if index == 0 else "     *          ") + line)

    out.append("     **/")
    return out


def wording(text: str) -> str:
    """A summary as a reader sees it: one line, no documentation markup."""
    out = re.sub(r"\s+", " ", text).strip()
    out = re.sub(r"\\(?:a|p|ref|c)\s+", "", out)
    return re.sub(r"`([^`]*)`", r"'\1'", out)


def literal(text: str) -> str:
    """Escape for a C++ string literal."""
    return text.replace("\\", "\\\\").replace('"', '\\"')


def band_flags(bands: Iterable[str]) -> str:
    present = set(bands)
    return " | ".join(BAND_FLAG[band] for band in BAND_ORDER if band in present)


def document_flags(documents: Iterable[str]) -> str:
    present = set(documents)
    return " | ".join(DOCUMENT_FLAG[kind] for kind in DOCUMENT_ORDER if kind in present)


def quoted_run(parts: list[str], first_open: str, next_open: str, close: str) -> list[str]:
    """A wording split over several quoted lines, as the generated header writes it."""
    out: list[str] = []
    for index, part in enumerate(parts):
        last = index == (len(parts) - 1)
        piece = '"{0}{1}"'.format(literal(part), "" if last else " ")
        out.append((first_open if index == 0 else next_open) + piece + (close if last else ""))

    return out


# --- the generated file -----------------------------------------------------


def build_header(rules: list[Rule], retired: list[ElementTree.Element], template: str) -> str:
    lusan = [rule for rule in rules if rule.in_lusan]
    body: list[str] = []

    def constants(subset: list[Rule]) -> None:
        for rule in subset:
            body.extend(doc_block(rule.summary))
            body.append("    constexpr int {0:<25} {{ {1:>2} }};".format(rule.name, rule.number))
            body.append("")

    constants([rule for rule in lusan if rule.section != "banded"])
    body.extend(
        [
            "//////////////////////////////////////////////////////////////////////////",
            "// Rules that exist only in a band",
            "//",
            "// The rule number is the identity within one band, so a rule reported only as a warning may",
            "// carry a number an unrelated error already uses. `1` is a missing Start state and `101` is a",
            "// state nothing reaches: two rules, two bands, one bare number. The constants below name the",
            "// banded half so that no call site or explanation is written against a bare integer.",
            "//////////////////////////////////////////////////////////////////////////",
            "",
        ]
    )
    constants([rule for rule in lusan if rule.section == "banded"])

    widest = max((len(rule.name) for rule in lusan), default = 0)
    table: list[str] = []
    for index, rule in enumerate(lusan):
        lead = "          " if index == 0 else "        , "
        table.append(
            "{0}{{ {1}, {2}, {3}".format(
                lead, rule.name.ljust(widest), band_flags(rule.bands), document_flags(rule.documents)
            )
        )
        table.extend(quoted_run(wrap(wording(rule.summary), 96), "          , ", "            ", ""))
        table.extend(quoted_run(wrap(wording(rule.fix), 96), "          , ", "            ", " }"))

    rows: list[str] = []
    for row in retired:
        lead = "          " if not rows else "        , "
        rows.append(
            '{0}{{ "{1}", "{2}", "{3}", "{4}" }}'.format(
                lead, row.get("Tag", ""), row.get("Parent", ""), row.get("Documents", ""), row.get("Fix", "")
            )
        )

    return (
        template.replace("__BODY__", "\n".join(body))
        .replace("__TABLE__", "\n".join(table))
        .replace("__RETIRED__", "\n".join(rows))
    )


# --- reading the sources ----------------------------------------------------


def source_files(root: Path, section: dict[str, Any]) -> list[Path]:
    """Every file of the configured suffixes under the configured roots, minus the exclusions."""
    suffixes = {suffix.lower() for suffix in section.get("suffixes", [])}
    skip = {resolve(root, item).resolve() for item in section.get("exclude", [])}
    found: list[Path] = []
    for entry in section.get("roots", []):
        base = resolve(root, entry)
        if not base.is_dir():
            continue

        for path in base.rglob("*"):
            if path.is_file() and (path.suffix.lower() in suffixes) and (path.resolve() not in skip):
                found.append(path)

    return found


def named_rules(root: Path, section: dict[str, Any]) -> set[str]:
    """The rule names the configured tree mentions."""
    pattern = re.compile(section.get("pattern", ""))
    seen: set[str] = set()
    for path in source_files(root, section):
        for hit in pattern.finditer(read_text(path)):
            seen.add(hit.group(1))

    return seen


def read_text(path: Path) -> str:
    return path.read_text(encoding="utf-8", errors="replace")


def display_path(root: Path, path: Path) -> str:
    """Repository relative where it can be, absolute where a configured tree sits outside it."""
    try:
        return path.relative_to(root).as_posix()
    except ValueError:
        return path.as_posix()


def line_of(text: str, index: int) -> int:
    return text.count("\n", 0, index) + 1


def call_arguments(text: str, opening: int) -> list[str]:
    """The top level arguments of the call whose opening parenthesis is at `opening`.

    Text inside quotes and inside a nested bracket of any kind is passed over. An empty list
    means the call does not close within the scan limit.
    """
    found: list[str] = []
    depth = 0
    start = opening + 1
    limit = min(len(text), opening + 4000)

    index = opening
    while index < limit:
        char = text[index]
        if char in "\"'":
            quote = char
            index += 1
            while (index < limit) and (text[index] != quote):
                index += 2 if text[index] == "\\" else 1

            index += 1
            continue

        if char in "([{":
            depth += 1
        elif char in ")]}":
            depth -= 1
            if depth == 0:
                found.append(text[start:index])
                return found
        elif (char == ",") and (depth == 1):
            found.append(text[start:index])
            start = index + 1

        index += 1

    return []


# --- the checks -------------------------------------------------------------


def check_documents(root: Path, config: dict[str, Any], rules: list[Rule]) -> list[str]:
    """A row may claim more document kinds than it emits today, but never fewer."""
    owners: dict[str, list[str]] = config.get("documentOwners", {})
    pattern = re.compile(r"DocRules::(RULE_[A-Z_0-9]+)")
    emitted: dict[str, set[str]] = {}
    for relative, kinds in owners.items():
        path = resolve(root, relative)
        if not path.is_file():
            continue

        for hit in pattern.finditer(read_text(path)):
            emitted.setdefault(hit.group(1), set()).update(kinds)

    faults: list[str] = []
    for rule in rules:
        if not rule.has_documents:
            faults.append("{0} ({1}) declares no Documents".format(rule.name, rule.number))
            continue

        if not rule.documents:
            faults.append("{0} ({1}) declares an empty Documents".format(rule.name, rule.number))
            continue

        for kind in rule.documents:
            if kind not in DOCUMENT_ORDER:
                faults.append(
                    '{0} ({1}) names an unknown document kind "{2}"'.format(rule.name, rule.number, kind)
                )

        for kind in sorted(emitted.get(rule.name, set())):
            if kind not in rule.documents:
                faults.append(
                    '{0} ({1}) is emitted for "{2}" and does not declare it'.format(rule.name, rule.number, kind)
                )

    return faults


def check_coverage(root: Path, config: dict[str, Any], rules: list[Rule]) -> list[str]:
    """A rule the registry marks implemented in Lusan has to be named by a Lusan source."""
    section = config.get("coverage", {}).get("lusan")
    if (section is None) or not source_files(root, section):
        return []

    named = named_rules(root, section)
    return [
        "{0} ({1}) is declared for lusan and no source there names it".format(rule.name, rule.number)
        for rule in rules
        if rule.in_lusan and (rule.name not in named)
    ]


def scan_call_sites(root: Path, config: dict[str, Any], rules: list[Rule]) -> tuple[list[str], list[str]]:
    """Reads every Lusan source for a rule number written as a bare integer.

    Two shapes are read, and nothing else. A severity followed by a number is the reporting call
    every engine goes through, and the severity says which band the number belongs to. The shared
    checks that take a rule of their own are read by name, at the argument each one carries it in,
    so an element id or a count standing in another argument is never taken for a rule.

    Returns the literals to rewrite, and the numbers no registry row carries.
    """
    lusan = [rule for rule in rules if rule.in_lusan]
    constant_of: dict[str, str] = {}
    names_of: dict[int, list[str]] = {}
    for rule in lusan:
        for band in rule.bands:
            constant_of["{0}:{1}".format(rule.number, band)] = rule.name

        names_of.setdefault(rule.number, []).append(rule.name)

    helpers: dict[str, Any] = config.get("ruleArgument", {})
    severity = re.compile(r"eSeverity::(Error|Warning|Info)\s*,\s*(\d+)")
    helper_patterns = {
        name: re.compile(r"(?<![A-Za-z0-9_])" + re.escape(name) + r"\s*\(") for name in helpers
    }

    literals: list[str] = []
    orphans: list[str] = []
    for path in source_files(root, config.get("coverage", {}).get("lusan", {})):
        text = read_text(path)
        relative = display_path(root, path)

        for hit in severity.finditer(text):
            band = SEVERITY_BAND[hit.group(1)]
            number = int(hit.group(2))
            key = "{0}:{1}".format(number, band)
            where = "{0}:{1}".format(relative, line_of(text, hit.start()))
            if key in constant_of:
                literals.append("{0} -- write DocRules::{1}, not {2}".format(where, constant_of[key], number))
            else:
                orphans.append("{0} -- {1} reported as {2}, no registry row carries it".format(where, number, band))

        for name, pattern in helper_patterns.items():
            for hit in pattern.finditer(text):
                opening = text.index("(", hit.start())
                arguments = call_arguments(text, opening)
                if not arguments:
                    continue

                carries = helpers[name]
                index = len(arguments) - 1 if carries == "last" else int(carries)
                if not (0 <= index < len(arguments)):
                    continue

                value = arguments[index].strip()
                if not value.isdigit():
                    continue

                where = "{0}:{1}".format(relative, line_of(text, hit.start()))
                if int(value) in names_of:
                    wanted = " or ".join("DocRules::" + item for item in names_of[int(value)])
                    literals.append("{0} -- write {1}, not {2}".format(where, wanted, value))
                else:
                    orphans.append("{0} -- {1} passed to {2}, no registry row carries it".format(where, value, name))

    return literals, orphans


# --- writing ----------------------------------------------------------------


def squash(text: str) -> str:
    """Letters and digits only, so a wording split over several quoted lines compares as one."""
    return re.sub(r"[^0-9A-Za-z]", "", text)


def name_slices(text: str) -> dict[str, str]:
    """Every RULE_ name in the text, mapped to the squashed lines that mention it."""
    lines: dict[str, list[str]] = {}
    for line in text.split("\n"):
        for name in set(re.findall(r"RULE_[A-Z_0-9]+", line)):
            lines.setdefault(name, []).append(line)

    return {name: squash("".join(found)) for name, found in lines.items()}


def changed_rules(before: str, after: str, rules: list[Rule]) -> list[str]:
    """The rules whose generated text is not the same in the two versions.

    A rule is named when its wording moved, or when the lines carrying its name did. That is what
    turns "the file differs" into something a reader can act on before committing it.
    """
    if not before:
        return []

    was = name_slices(before)
    now = name_slices(after)
    text = squash(before)

    moved: list[str] = []
    for rule in rules:
        wording_moved = bool(rule.summary) and (squash(wording(rule.summary)) not in text)
        lines_moved = was.get(rule.name, "") != now.get(rule.name, "")
        if wording_moved or lines_moved:
            moved.append(rule.name)

    return moved


def write_or_compare(path: Path, text: str, label: str, check: bool) -> tuple[str | None, str]:
    """Returns a problem line when the file is not what the registry says, and what was on disk."""
    wanted = text.replace("\r\n", "\n")
    if not path.exists():
        if check:
            return "{0} is missing".format(label), ""

        path.parent.mkdir(parents = True, exist_ok = True)
        path.write_text(wanted, encoding="utf-8", newline="")
        return None, ""

    found = path.read_text(encoding="utf-8").replace("\r\n", "\n")
    if found == wanted:
        return None, found

    if check:
        return "{0} differs from the registry, run rules.py to regenerate".format(label), found

    path.write_text(wanted, encoding="utf-8", newline="")
    return None, found


# --- entry point ------------------------------------------------------------


def main(argv: list[str]) -> int:
    parser = argparse.ArgumentParser(description="Generate the rule constants from the rule registry.")
    parser.add_argument("--check", action="store_true", help="do not write; fail when anything differs")
    parser.add_argument("--strict", action="store_true", help="also fail on a coverage or literal finding")
    parser.add_argument("--config", default=None, help="path to rules.config.json")
    parser.add_argument("--areg-root", default=None, help="the areg-sdk checkout")
    arguments = parser.parse_args(argv)

    here = Path(__file__).resolve().parent
    root = here.parent.parent.parent
    config_path = Path(arguments.config) if arguments.config else (here / "rules.config.json")
    if not config_path.is_file():
        print("RULES: FAIL | no config at {0}".format(config_path))
        return 1

    checkouts = find_checkouts(root, arguments)
    for key, attribute, variable, sibling in CHECKOUTS:
        if not checkouts[key].is_dir():
            print("SKIPPED: no {0} checkout at {1}; set {2} or pass --{3}".format(
                sibling, checkouts[key].as_posix(), variable, attribute.replace("_", "-")))

    config = load_config(root, config_path, checkouts)
    registry = resolve(root, config["registry"])
    if not registry.is_file():
        print("RULES: FAIL | no registry at {0}".format(registry))
        return 1

    document = ElementTree.parse(registry).getroot()
    rules = [Rule(node) for node in document.findall("./RuleList/Rule")]
    retired = document.findall("./RetiredList/Retired")
    if not rules:
        print("RULES: FAIL | the registry declares no rule")
        return 1

    faults = check_documents(root, config, rules)
    if faults:
        for fault in faults[:10]:
            print("DOCUMENTS: {0}".format(fault))

        print("RULES: FAIL | Documents attribute wrong on {0} rule(s)".format(len(faults)))
        return 1

    templates = config["templates"]
    header_text = build_header(rules, retired, read_template(resolve(root, templates["header"])))

    outputs = config["outputs"]
    problems: list[str] = []
    moved: list[str] = []

    header_path = resolve(root, outputs["header"])
    problem, before = write_or_compare(header_path, header_text, "DocRules.hpp", arguments.check)
    if problem:
        problems.append(problem)

    moved += changed_rules(before, header_text.replace("\r\n", "\n"), [rule for rule in rules if rule.in_lusan])

    # The published copies are compared in both modes and never written.
    master = registry.read_text(encoding="utf-8")
    for entry in config.get("mirrors", []):
        mirror = resolve(root, entry)
        if not mirror.parent.is_dir():
            continue

        if not mirror.is_file():
            problems.append("the published registry {0} is missing".format(mirror.as_posix()))
        elif mirror.read_text(encoding="utf-8") != master:
            problems.append(
                "{0} differs from the published {1}: change the rule in the code generator, "
                "then copy the published file here".format(display_path(root, registry), mirror.as_posix())
            )

    if problems:
        for problem in problems:
            print("MISMATCH: {0}".format(problem))

        for name in sorted(set(moved))[:12]:
            print("CHANGED: {0}".format(name))

        print("RULES: FAIL | rules={0} mismatched={1}".format(len(rules), len(problems)))
        return 1

    literals, orphans = scan_call_sites(root, config, rules)
    coverage = check_coverage(root, config, rules)

    for literal_hit in literals[:10]:
        print("LITERAL: {0}".format(literal_hit))

    for orphan in orphans[:10]:
        print("ORPHAN: {0}".format(orphan))

    for gap in coverage[:10]:
        print("COVERAGE: {0}".format(gap))

    for name in sorted(set(moved))[:12]:
        print("CHANGED: {0}".format(name))

    verdict = "PASS"
    if literals or (arguments.strict and (orphans or coverage)):
        verdict = "FAIL"

    print(
        "RULES: {0} | rules={1} lusan={2} retired={3} regenerated={4} "
        "literals={5} orphans={6} coverage={7}".format(
            verdict,
            len(rules),
            len([rule for rule in rules if rule.in_lusan]),
            len(retired),
            len(set(moved)),
            len(literals),
            len(orphans),
            len(coverage),
        )
    )

    return 1 if verdict == "FAIL" else 0


def read_template(path: Path) -> str:
    """A template file, minus the single trailing newline an editor leaves on it."""
    text = path.read_text(encoding="utf-8").replace("\r\n", "\n")
    return text[:-1] if text.endswith("\n") else text


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))

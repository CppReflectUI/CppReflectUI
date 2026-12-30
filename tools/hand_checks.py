#!/usr/bin/env python3
"""The list of what a hand checks on a board, and the record of each check.

  hand_checks.py list   <features.json> [--runs <file or directory>...]   the cases to check by hand, as a list
  hand_checks.py record <features.json> <checks.json> <case> --kind <kind> --evidence <file> --image <file>
  hand_checks.py verify <checks.json> <file>...                           which evidence the files are

A case of a program's features (docs/features.md) that no scenario can prove on a board, because every scenario
that verifies it stays on the desk or because the code says nothing verifies it, is checked on the board by
hand. `list` writes those cases with the reason each gives and the scenarios to follow, ticked when a check
is on record among --runs; with --open it ends with 1 while one is not ticked, so a release can ask it.

`record` adds a check to a document of hand checks: the case, the day, who checked (a person, or an agent that
kept evidence a person can inspect), the firmware file that ran and the file of evidence, each by its
SHA-256. The evidence itself (a camera frame, a recording, a capture of the screen) stays where it is: the
document names its kind and its hash, no path and no file name, so it can be committed when the evidence
cannot. `verify` says for local files which checks they are the evidence of, and ends with 1 for a file that
is the evidence of none.
"""
import argparse
import datetime
import hashlib
import json
import pathlib
import sys

sys.path.insert(0, str(pathlib.Path(__file__).parent))
import features as proof  # noqa: E402

SCHEMA = "https://raw.githubusercontent.com/CppReflectUI/CppReflectUI/main/docs/reference/hand-checks.schema.json"
KINDS = ("camera", "screen", "recording", "console")  # what the evidence of a check is
CHECKERS = ("person", "agent")
SHOWN_OF_A_HASH = 12  # the characters of a SHA-256 a list shows; the document holds all of it


def fail(message):
    sys.exit(f"hand_checks.py: {message}")


def sha256_of(path):
    try:
        return hashlib.sha256(pathlib.Path(path).read_bytes()).hexdigest()
    except OSError as error:
        fail(f"{path} cannot be read: {error}")


def needs_a_hand(case):
    place = case[proof.BOARD]
    return place["state"] in (proof.LEFT_OUT, proof.BY_HAND) or "hand" in place


def by_hand_cases(rows):
    """The cases no scenario proves on a board: left out there, checked by hand or not."""
    return [case for row in rows for case in row["cases"] if needs_a_hand(case)]


def state_line(case):
    place = case[proof.BOARD]
    if place["state"] == proof.LEFT_OUT:
        return "not checked yet"
    hand = place.get("hand", {})
    when = f"checked {hand.get('date', '')} by {hand.get('by', '')}".rstrip()
    return when if place["state"] == proof.BY_HAND else f"{when}, and the program changed since: check it again"


def case_lines(case, titles):
    box = "[ ]" if case[proof.BOARD]["state"] != proof.BY_HAND else "[x]"
    follow = ", ".join(f"{titles.get(name, name)} (`{name}`)" for name in case["scenarios"])
    lines = [f"- {box} `{case['id']}`: {case['says']}",
             f"  - Why no scenario proves it on a board: {case[proof.BOARD].get('why', '')}"]
    if follow:
        lines.append(f"  - Follow by hand: {follow}")
    return [*lines, f"  - {state_line(case)}"]


def listed(cases, titles):
    """The cases as a Markdown list a person ticks."""
    if not cases:
        return "Every case is proved on a board by a scenario: nothing is left for a hand."
    ticked = sum(case[proof.BOARD]["state"] == proof.BY_HAND for case in cases)
    head = ["# What a hand checks on the board", "",
            f"{len(cases)} cases have no scenario that runs on a board; {ticked} have a check on record.", ""]
    return "\n".join(head + [line for case in cases for line in case_lines(case, titles)])


def empty_document(place):
    return {"$schema": SCHEMA, "format": proof.HAND_FORMAT, "version": proof.VERSION, "place": place, "checks": []}


def checks_document(path, place):
    """The document of `path`, or a new one for a board's place when there is none yet."""
    if pathlib.Path(path).exists():
        return proof.document(path, proof.HAND_FORMAT)
    if not place:
        fail(f"{path} does not exist yet: name the board it is for with --place")
    return empty_document(place)


def check_of(args):
    """The entry `record` adds, from its arguments."""
    entry = {"case": args.case, "date": args.date or datetime.datetime.now(datetime.timezone.utc).date().isoformat(),
             "by": args.by, "commit": args.commit,
             "image": {"name": pathlib.Path(args.image).name, "sha256": sha256_of(args.image)},
             "evidence": {"kind": args.kind, "sha256": sha256_of(args.evidence)}}
    return {**entry, **({"note": args.note} if args.note else {})}


def refuse_unless_by_hand(case_id, rows):
    """Ends the tool for a case that is none, or that a scenario can prove on a board."""
    cases = {case["id"]: case for row in rows for case in row["cases"]}
    if case_id not in cases:
        fail(f"there is no case {case_id}")
    if cases[case_id][proof.BOARD]["state"] != proof.LEFT_OUT:
        fail(f"{case_id} has a scenario that runs on a board ({', '.join(cases[case_id]['scenarios'])}): "
             "run it there, a hand check is no proof of it")


def recorded(args, features):
    refuse_unless_by_hand(args.case, proof.joined(features, []))
    document = checks_document(args.checks, args.place)
    document["checks"].append(check_of(args))
    pathlib.Path(args.checks).write_text(json.dumps(document, indent=2) + "\n", encoding="utf-8")
    return f"{args.case}: recorded in {args.checks}"


def verified(document, files):
    """(lines, whether every file is the evidence of a check)."""
    by_hash = {}
    for check in document["checks"]:
        by_hash.setdefault(check["evidence"]["sha256"], []).append(f"{check['case']} ({check['date']})")
    lines, known = [], True
    for file in files:
        found = by_hash.get(sha256_of(file))
        known = known and bool(found)
        lines.append(f"{file}: " + (f"the evidence of {', '.join(found)}" if found else "the evidence of no check"))
    return lines, known


def arguments(given):
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    commands = parser.add_subparsers(dest="command", required=True)
    lists = commands.add_parser("list")
    lists.add_argument("features", help="the document crui::features_json printed")
    lists.add_argument("--runs", nargs="+", default=[], metavar="PATH",
                       help="documents of hand checks and run documents, or directories of them")
    lists.add_argument("--repo", help="the git tree of the program: a check then counts for an unchanged tree")
    lists.add_argument("--under", nargs="+", default=["."], metavar="PATH",
                       help="with --repo: the paths whose changes end a check")
    lists.add_argument("--open", action="store_true", help="end with 1 while a case has no check that counts")
    lists.add_argument("--json", action="store_true", help="print the cases as JSON")
    record = commands.add_parser("record")
    record.add_argument("features", help="the document crui::features_json printed")
    record.add_argument("checks", help="the document of hand checks to add to; made when it does not exist")
    record.add_argument("case", help="the id of the case that was checked")
    record.add_argument("--kind", required=True, choices=KINDS, help="what the evidence is")
    record.add_argument("--evidence", required=True, metavar="FILE", help="the file of evidence; only its hash is kept")
    record.add_argument("--image", required=True, metavar="FILE", help="the firmware file that ran on the board")
    record.add_argument("--by", default="person", choices=CHECKERS, help="who checked")
    record.add_argument("--commit", default="", help="the commit of the program that ran")
    record.add_argument("--date", help="the day of the check, as 2026-01-31; today when left out")
    record.add_argument("--place", help="the board, when the document does not exist yet")
    record.add_argument("--note", help="one sentence a reader of the record needs")
    verify = commands.add_parser("verify")
    verify.add_argument("checks", help="a document of hand checks")
    verify.add_argument("files", nargs="+", help="local files of evidence")
    return parser.parse_args(given)


def list_command(args):
    features = proof.document(args.features, proof.FEATURES_FORMAT)
    runs = [proof.document(path, proof.RUN_FORMAT) for path in proof.run_files(args.runs)]
    hands = [proof.document(path, proof.HAND_FORMAT) for path in proof.hand_files(args.runs)]
    changed = proof.changed_since(args.repo, args.under) if args.repo else None
    cases = by_hand_cases(proof.joined(features, runs, changed, hands))
    titles = {one["name"]: one["title"] for one in features["scenarios"]}
    print(json.dumps(cases, indent=2) if args.json else listed(cases, titles))
    return 1 if args.open and any(case[proof.BOARD]["state"] != proof.BY_HAND for case in cases) else 0


def main(given=None):
    args = arguments(given)
    if args.command == "list":
        return list_command(args)
    if args.command == "record":
        print(recorded(args, proof.document(args.features, proof.FEATURES_FORMAT)))
        return 0
    lines, known = verified(proof.document(args.checks, proof.HAND_FORMAT), args.files)
    print("\n".join(lines))
    return 0 if known else 1


if __name__ == "__main__":
    sys.exit(main())

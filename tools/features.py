#!/usr/bin/env python3
"""Says of each case of a program's features whether it is proved, on the desk and on a board.

  features.py list    <features.json> [--runs <file or directory>...]   one line a feature, and the sums
  features.py show    <features.json> <feature> [--runs ...]            its cases, their scenarios and states
  features.py missing <features.json> (--desk | --board) [--runs ...]   the cases that are not proved there

It joins two documents: features.json, which a program prints with crui::features_json (docs/features.md),
and the run documents that tools/scenario_report.py --json writes (docs/scenarios.md). A directory of --runs
is searched for *.json files of the run format. Of several runs of a scenario at a place the newest counts.

A case that no scenario can prove on a board is checked there by hand: a document of hand checks
(tools/hand_checks.py) among --runs says which were, and such a case is "checked by hand".

A case is proved at a place when every scenario that verifies it and runs there passed in its newest run.
With --repo the proof also needs a run of a clean tree, and no change since the run's commit under the
paths of --under: a case that passed before a change is "proved before". `missing` ends with 1 when it
lists a case, so a release can ask it. --json prints the joined lists for another tool.
"""
import argparse
import dataclasses
import json
import pathlib
import re
import subprocess
import sys

FEATURES_FORMAT = "cppreflectui.features"
RUN_FORMAT = "cppreflectui.run"
HAND_FORMAT = "cppreflectui.hand-checks"
VERSION = 1
# A commit as a run document may name it. The document is a file from outside, and what it names goes to git:
# anything but an object name could be read there as an option.
OBJECT_NAME = re.compile(r"[0-9a-fA-F]{7,64}")
DESK = "desk"  # the place of a run on a host; every other place is a board
BOARD = "board"

# The states of a case at a place, worst first: a case has the worst state of its scenarios.
FAILED = "failed"
NO_END = "did not end"
NOT_RUN = "not run"
UNCLEAN = "passed with changed files"
BEFORE = "proved before"
PROVED = "proved"
LEFT_OUT = "left out"
BY_HAND = "checked by hand"  # left out on a board, and a hand check of the case is on record
WORST_FIRST = (FAILED, NO_END, NOT_RUN, UNCLEAN, BEFORE, PROVED)
OPEN = (FAILED, NO_END, NOT_RUN, UNCLEAN, BEFORE)  # the states that leave a case to be proved


def fail(message):
    sys.exit(f"features.py: {message}")


def document(path, form):
    """The JSON document of `path`, which must have the format `form`."""
    try:
        read = json.loads(pathlib.Path(path).read_text(encoding="utf-8"))
    except (OSError, ValueError) as error:
        fail(f"{path} cannot be read: {error}")
    if not isinstance(read, dict) or read.get("format") != form or read.get("version") != VERSION:
        fail(f"{path} is no document of the format {form}, version {VERSION}")
    return read


def format_of(path):
    """The format a JSON file names, or None: other files may lie beside the documents of a directory."""
    try:
        read = json.loads(path.read_text(encoding="utf-8"))
    except (OSError, ValueError):
        return None
    return read.get("format") if isinstance(read, dict) else None


def is_run(path):
    """Whether a file of a directory is a run document: other JSON files may lie beside them."""
    return format_of(path) == RUN_FORMAT


def run_files(paths):
    """The run documents `paths` name: a file is one unless it says it holds hand checks, a directory holds
    them at any depth."""
    files = []
    for path in map(pathlib.Path, paths):
        if path.is_dir():
            files += sorted(file for file in path.rglob("*.json") if is_run(file))
        elif format_of(path) != HAND_FORMAT:
            files.append(path)
    return files


def hand_files(paths):
    """The documents of hand checks `paths` name: such a file, or the ones a directory holds at any depth."""
    files = []
    for path in map(pathlib.Path, paths):
        found = sorted(path.rglob("*.json")) if path.is_dir() else [path]
        files += [file for file in found if format_of(file) == HAND_FORMAT]
    return files


def newest_hands(documents):
    """For each case the newest hand check of the documents."""
    found = {}
    for check in sorted((check for one in documents for check in one["checks"]), key=lambda check: check["date"]):
        found[check["case"]] = check
    return found


@dataclasses.dataclass(frozen=True)
class Entry:
    """One scenario of one run."""
    verdict: str
    commit: str
    changed_files: bool
    started: str


def side_of(place):
    return DESK if place == DESK else BOARD


def newest(runs):
    """For each (side, scenario) the entry of the newest run that ran it in the plain way."""
    found = {}
    for run in sorted(runs, key=lambda one: one["started"]):
        for scenario in run["scenarios"]:
            if scenario.get("way") or scenario["verdict"] == "skipped" or not scenario["name"]:
                continue
            found[side_of(run["place"]), scenario["name"]] = Entry(
                verdict=scenario["verdict"], commit=scenario.get("commit", run["commit"]),
                changed_files=scenario.get("changed_files", run["changed_files"]),
                started=scenario.get("started", run["started"]))
    return found


def changed_since(repo, under):
    """A function that says whether anything under the paths changed between a commit and the tree's head.
    What is no object name, or what git does not know, counts as changed: it is no proof."""
    def changed(commit):
        if not OBJECT_NAME.fullmatch(commit):
            return True
        asked = subprocess.run(["git", "-C", repo, "diff", "--quiet", commit, "HEAD", "--", *under], check=False,
                               capture_output=True)
        return asked.returncode != 0
    return changed


def scenario_state(entry, changed):
    """The state one scenario's newest run gives; `changed` is None when no repository was named."""
    if entry is None:
        return NOT_RUN
    if entry.verdict != "passed":
        return NO_END if entry.verdict == "no result" else FAILED
    if changed is None:
        return PROVED
    if entry.changed_files or not entry.commit:
        return UNCLEAN
    return BEFORE if changed(entry.commit) else PROVED


def case_state(case, side, scenarios, entries, changed):
    """(state, reason) of a case at a side. A case with no scenario there is left out, and says why."""
    if "unverified" in case:
        return LEFT_OUT, case["unverified"]
    here = [name for name in case["scenarios"] if side == DESK or scenarios[name]["board"]]
    if not here:
        return LEFT_OUT, "; ".join(dict.fromkeys(scenarios[name].get("why", "") for name in case["scenarios"]))
    states = [scenario_state(entries.get((side, name)), changed) for name in here]
    return min(states, key=WORST_FIRST.index), ""


def by_hand(place, check, changed):
    """What a board's place says of a case that was left out there and has a hand check: checked by hand, or
    proved before when a repository was named and something changed since the check's commit."""
    old = changed is not None and changed(check.get("commit", ""))
    return {**place, "state": BEFORE if old else BY_HAND,
            "hand": {key: check[key] for key in ("date", "by") if key in check}}


def joined(features, runs, changed=None, hands=()):
    """The features with the state of each case on the desk and on a board."""
    scenarios = {one["name"]: one for one in features["scenarios"]}
    entries = newest(runs)
    checked = newest_hands(hands)
    rows = []
    for feature in features["features"]:
        cases = []
        for case in feature["cases"]:
            states = {side: case_state(case, side, scenarios, entries, changed) for side in (DESK, BOARD)}
            places = {side: {"state": state, **({"why": why} if why else {})} for side, (state, why) in states.items()}
            if places[BOARD]["state"] == LEFT_OUT and case["id"] in checked:
                places[BOARD] = by_hand(places[BOARD], checked[case["id"]], changed)
            cases.append({"id": case["id"], "kind": case["kind"], "says": case["says"],
                          "scenarios": case["scenarios"], **places})
        rows.append({"id": feature["id"], "title": feature["title"], "cases": cases})
    return rows


def counts(cases, side):
    """How many cases have each state at a side, as words: `3 proved, 1 not run`."""
    found = [case[side]["state"] for case in cases]
    return ", ".join(f"{found.count(state)} {state}" for state in (*WORST_FIRST, BY_HAND, LEFT_OUT) if state in found)


def listed(rows):
    lines = [f"{row['id']}: {row['title']} ({len(row['cases'])} cases)\n"
             f"  desk: {counts(row['cases'], DESK)}\n  board: {counts(row['cases'], BOARD)}" for row in rows]
    every = [case for row in rows for case in row["cases"]]
    return "\n".join([*lines, f"all {len(every)} cases\n  desk: {counts(every, DESK)}\n"
                              f"  board: {counts(every, BOARD)}"])


def case_lines(case):
    sides = [f"    {side}: {case[side]['state']}" + (f" ({case[side]['why']})" if "why" in case[side] else "")
             for side in (DESK, BOARD)]
    by = ", ".join(case["scenarios"]) or "no scenario"
    return "\n".join([f"  {case['id']} ({case['kind']} case): {case['says']}", f"    verified by: {by}", *sides])


def shown(rows, feature):
    found = [row for row in rows if row["id"] == feature]
    if not found:
        fail(f"there is no feature {feature}. The features are: {', '.join(row['id'] for row in rows)}")
    return "\n".join([f"{found[0]['id']}: {found[0]['title']}", *map(case_lines, found[0]["cases"])])


def missing(rows, side):
    """The cases that are still to be proved at a side."""
    return [case for row in rows for case in row["cases"] if case[side]["state"] in OPEN]


def missing_lines(cases, side):
    if not cases:
        return f"every case is proved on the {side} or says why it is left out"
    return "\n".join([f"{case['id']}: {case[side]['state']} ({', '.join(case['scenarios'])})" for case in cases]
                     + [f"{len(cases)} cases are not proved on the {side}"])


def arguments(given):
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("command", choices=("list", "show", "missing"))
    parser.add_argument("features", help="the document crui::features_json printed")
    parser.add_argument("feature", nargs="?", help="with show: the feature's id")
    parser.add_argument("--runs", nargs="+", default=[], metavar="PATH",
                        help="run documents and documents of hand checks, or directories of them")
    parser.add_argument("--repo", help="the git tree of the program: a proof then needs an unchanged tree")
    parser.add_argument("--under", nargs="+", default=["."], metavar="PATH",
                        help="with --repo: the paths whose changes end a proof")
    side = parser.add_mutually_exclusive_group()
    side.add_argument("--desk", action="store_const", const=DESK, dest="side", help="with missing: on the desk")
    side.add_argument("--board", action="store_const", const=BOARD, dest="side", help="with missing: on a board")
    parser.add_argument("--json", action="store_true", help="print the joined lists as JSON")
    args = parser.parse_args(given)
    if args.command == "show" and not args.feature:
        parser.error("show needs the id of a feature")
    if args.command == "missing" and not args.side:
        parser.error("missing needs --desk or --board")
    return args


def main(given=None):
    args = arguments(given)
    features = document(args.features, FEATURES_FORMAT)
    runs = [document(path, RUN_FORMAT) for path in run_files(args.runs)]
    hands = [document(path, HAND_FORMAT) for path in hand_files(args.runs)]
    rows = joined(features, runs, changed_since(args.repo, args.under) if args.repo else None, hands)
    if args.command == "missing":
        open_cases = missing(rows, args.side)
        print(json.dumps(open_cases, indent=2) if args.json else missing_lines(open_cases, args.side))
        return 1 if open_cases else 0
    if args.json:
        print(json.dumps(rows, indent=2))
    else:
        print(shown(rows, args.feature) if args.command == "show" else listed(rows))
    return 0


if __name__ == "__main__":
    sys.exit(main())

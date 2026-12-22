#!/usr/bin/env python3
"""Makes a Markdown report of what scenarios said.

A scenario (include/crui/scenario.hpp) says one line for each step, expectation,
number and result. This tool reads those lines from files or from its input,
among any other lines of a console, and writes the report: a table of the
scenarios, then each scenario's steps with what held and what did not.

    scenario_report.py run.txt > report.md
    ./watch_scenarios | scenario_report.py --check
    scenario_report.py --check --log run.log --run ./watch_scenarios a_name
    scenario_report.py --html report.html run.log

--run runs a program and reads what it prints; it must stand last. --log keeps
those lines in a file. --html writes the report also as one HTML page that needs
nothing else.

--check makes the exit status 1 when an expectation failed, when a scenario did
not say its result, when no scenario was found, or when the program of --run
ended with another status than 0.
"""

import argparse
import html
import subprocess
import sys
from dataclasses import dataclass, field

HELD = "PASS"
BROKEN = "FAIL"


@dataclass
class Step:
    sentence: str
    seen: list = field(default_factory=list)  # (kind, text)


@dataclass
class Scenario:
    name: str
    steps: list = field(default_factory=list)
    passed: int = 0
    failed: int = 0
    ended: bool = False

    @property
    def verdict(self):
        if not self.ended:
            return "did not end"
        return "failed" if self.failed else "passed"

    def last_step(self):
        if not self.steps:
            self.steps.append(Step("Before the first step"))
        return self.steps[-1]


def keyword_of(line):
    """The keyword of a scenario's line and the rest of it, from a console line
    that may carry a prefix such as a log tag."""
    for keyword in ("SCENARIO", "STEP", HELD, BROKEN, "MEASURE", "RESULT"):
        at = line.find(keyword + " ")
        if at >= 0:
            return keyword, line[at + len(keyword) + 1:].strip()
    return None, ""


def take_step(scenario, rest):
    number, _, sentence = rest.partition(" ")
    scenario.steps.append(Step(sentence if number.isdigit() else rest))


def take_expectation(scenario, keyword, rest):
    scenario.last_step().seen.append((keyword, rest))
    if keyword == HELD:
        scenario.passed += 1
    else:
        scenario.failed += 1


def read(lines):
    """The scenarios of a run, in the order they started."""
    scenarios = []
    for line in lines:
        keyword, rest = keyword_of(line)
        if keyword == "SCENARIO":
            scenarios.append(Scenario(rest))
        elif keyword is None or not scenarios:
            continue
        elif keyword == "STEP":
            take_step(scenarios[-1], rest)
        elif keyword in (HELD, BROKEN):
            take_expectation(scenarios[-1], keyword, rest)
        elif keyword == "MEASURE":
            scenarios[-1].last_step().seen.append((keyword, rest))
        elif keyword == "RESULT":
            scenarios[-1].ended = True
    return scenarios


MARK = {HELD: "held", BROKEN: "**did not hold**", "MEASURE": "measured"}


def write_scenario(scenario):
    out = [f"## {scenario.name}: {scenario.verdict}", ""]
    for number, step in enumerate(scenario.steps, 1):
        out.append(f"{number}. {step.sentence}")
        for kind, text in step.seen:
            out.append(f"   - {MARK[kind]}: {text}")
    out.append("")
    return out


def write(scenarios):
    """The report as Markdown text."""
    out = ["# Scenarios", ""]
    if not scenarios:
        return "\n".join(out + ["No scenario said anything.", ""])
    out += ["| Scenario | Result | Held | Did not hold |", "|---|---|---|---|"]
    for s in scenarios:
        out.append(f"| {s.name} | {s.verdict} | {s.passed} | {s.failed} |")
    out.append("")
    for s in scenarios:
        out += write_scenario(s)
    return "\n".join(out)


PAGE_STYLE = """body{font:15px/1.5 system-ui,sans-serif;max-width:60em;margin:2em auto;padding:0 1em}
table{border-collapse:collapse}td,th{border:1px solid #ccc;padding:.2em .8em;text-align:left}
.FAIL,.failed,.did{color:#b00020;font-weight:600}.PASS,.passed{color:#1b6e2e}.MEASURE{color:#555}"""


def html_scenario(scenario):
    cls = scenario.verdict.split()[0]
    out = [f"<h2>{html.escape(scenario.name)}: <span class='{cls}'>{scenario.verdict}</span></h2>", "<ol>"]
    for step in scenario.steps:
        out.append(f"<li>{html.escape(step.sentence)}<ul>")
        for kind, text in step.seen:
            out.append(f"<li class='{kind}'>{MARK[kind].strip('*')}: {html.escape(text)}</li>")
        out.append("</ul></li>")
    return out + ["</ol>"]


def write_html(scenarios):
    """The report as one HTML page that needs no other file."""
    out = ["<!doctype html>", "<meta charset='utf-8'>", "<title>Scenarios</title>",
           f"<style>{PAGE_STYLE}</style>", "<h1>Scenarios</h1>",
           "<table><tr><th>Scenario</th><th>Result</th><th>Held</th><th>Did not hold</th></tr>"]
    for s in scenarios:
        out.append(f"<tr><td>{html.escape(s.name)}</td><td class='{s.verdict.split()[0]}'>{s.verdict}</td>"
                   f"<td>{s.passed}</td><td>{s.failed}</td></tr>")
    out.append("</table>")
    for s in scenarios:
        out += html_scenario(s)
    return "\n".join(out) + "\n"


def run_program(command):
    """What the program printed, and its exit status."""
    done = subprocess.run(command, stdout=subprocess.PIPE, encoding="utf-8", errors="replace")
    return done.stdout.splitlines(), done.returncode


def save(path, text):
    with open(path, "w", encoding="utf-8") as file:
        file.write(text)


def all_passed(scenarios):
    return bool(scenarios) and all(s.verdict == "passed" for s in scenarios)


def lines_of(paths):
    if not paths:
        return sys.stdin.read().splitlines()
    lines = []
    for path in paths:
        with open(path, encoding="utf-8", errors="replace") as file:
            lines += file.read().splitlines()
    return lines


def arguments():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("files", nargs="*", help="what the scenarios said; the input when none is given")
    parser.add_argument("--check", action="store_true", help="exit 1 unless every scenario passed")
    parser.add_argument("--log", help="keep the lines read in this file")
    parser.add_argument("--html", help="write the report as an HTML page to this file")
    parser.add_argument("--run", nargs=argparse.REMAINDER, help="run this program and read what it prints")
    return parser.parse_args()


def main():
    args = arguments()
    lines, status = run_program(args.run) if args.run else (lines_of(args.files), 0)
    if args.log:
        save(args.log, "".join(line + "\n" for line in lines))
    scenarios = read(lines)
    report(scenarios, status, args.html)
    return 1 if args.check and (status != 0 or not all_passed(scenarios)) else 0


def report(scenarios, status, page):
    sys.stdout.write(write(scenarios))
    if status != 0:
        sys.stdout.write(f"\nThe program ended with status {status}.\n")
    if page:
        save(page, write_html(scenarios))


if __name__ == "__main__":
    sys.exit(main())

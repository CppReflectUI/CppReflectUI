#!/usr/bin/env python3
"""One open issue for each kind of nightly news: comment on it, open it, or close it.

    python3 tools/nightly_issue.py checks <failed|clean|auto> --repo OWNER/NAME --run-url URL
        [--date YYYY-MM-DD] [--needs JSON] [--text FILE] [--issues FILE] [--dry-run]

The kind `mutation` is not judged on this command line: it is a record of the mutants that survived, which
tools/mutation_night.py writes through `post_record`. A survivor is no failure of a night, and a night that
found none does not close the issue: the mutants of an earlier night are not judged again.

A kind is a line of `KINDS`: a hidden marker that the tool writes as the first line of the body of an
issue it opens, and the title of that issue. The open issue of a kind is the open issue whose body
contains the marker; with several, the oldest. A title is never used to find an issue.

- `failed`: comment on the open issue of the kind (the oldest one), or open one when none is open.
- `clean`: close every open issue of the kind, each with a comment that names the run.
- `auto`: `failed` when a job of --needs has the result failure or cancelled, `clean` when none has.
  --needs must then be an object of job results that is not empty: a night with no result is not judged.

--needs is the JSON of `${{ toJSON(needs) }}`, an object of job name to {"result": ...}. A failed night
lists the jobs that failed or were cancelled; text that is not such an object leaves that line out.
--text is a file with more body text, written into a NEW issue only, never into a comment. --issues is
a file in the format of `gh issue list --json number,body` that stands in for the list the tool reads
from GitHub. --dry-run prints each `gh` command that would write, on one line, and runs none.
Uses the standard library and the `gh` command.
"""

import argparse
import dataclasses
import datetime
import json
import pathlib
import shlex
import subprocess
import sys

# How many open issues are read: the marker is looked for in the body of each.
ISSUE_LIMIT = 1000
# The results of a job in GitHub's `needs` context that make a night a failed one. "success" and "skipped" do not.
FAILING_RESULTS = frozenset({"failure", "cancelled"})
# The words of a command that a failure message names, `gh issue comment`: its arguments, among them the body, stay out.
COMMAND_WORDS = 3
# What a plan does with one issue.
COMMENT, OPEN, CLOSE = "comment", "open", "close"
# The second word of the command line.
FAILED, CLEAN, AUTO = "failed", "clean", "auto"
VERDICTS = (FAILED, CLEAN, AUTO)
STAYS_OPEN = ("This issue stays open while the nightly run fails. Each failed night adds a comment. "
              "The first night that passes closes it.")
MUTANTS_STAY = ("This issue is the record of the mutants that survived the nightly run. No night closes it: each "
                "night judges only the lines changed since the night before, so a mutant listed here is not judged "
                "again. Close it when every mutant in its comments is answered by a test or by an entry of "
                "tools/mutation_accepted.json.")


@dataclasses.dataclass(frozen=True)
class Kind:
    marker: str
    title: str
    # False for a kind that is a record: no verdict of a night closes its issue.
    closes_when_clean: bool = True


KINDS = {
    "checks": Kind(marker="<!-- nightly: checks -->", title="Nightly checks: what fails on main"),
    "mutation": Kind(marker="<!-- nightly: mutation -->", title="Mutants survived the nightly run",
                     closes_when_clean=False),
}


@dataclasses.dataclass(frozen=True)
class Action:
    verb: str
    number: int | None = None
    body: str = ""


def open_issues_of(kind, issues):
    """The numbers of the open issues that carry the marker of `kind`, oldest first."""
    return sorted(issue["number"] for issue in issues if kind.marker in (issue.get("body") or ""))


def new_issue_body(kind, comment, intro):
    """The marker first, then the night, what the issue is for, and the extra text when there is some."""
    return "\n\n".join(part for part in (kind.marker, comment, STAYS_OPEN, intro) if part)


def decide(kind, failed, issues, comment, intro=""):
    """What to do for one night, as a list of actions (empty when there is nothing to do).

    A failed night comments on the oldest open issue of `kind`, or opens one with `comment` and `intro` in
    its body. A night that passed closes every open issue of `kind` with `comment`.
    """
    numbers = open_issues_of(kind, issues)
    if not failed:
        return [Action(CLOSE, number, comment) for number in numbers]
    if numbers:
        return [Action(COMMENT, numbers[0], comment)]
    return [Action(OPEN, None, new_issue_body(kind, comment, intro))]


def parse_needs(text):
    """GitHub's `needs` as {job: result}, or None when `text` is not an object of job results."""
    try:
        needs = json.loads(text)
    except (TypeError, ValueError):
        return None
    if not isinstance(needs, dict):
        return None
    return {name: job.get("result") for name, job in needs.items() if isinstance(job, dict)}


def failing_jobs(results):
    """The names of the jobs that failed or were cancelled, sorted."""
    return sorted(name for name, result in (results or {}).items() if result in FAILING_RESULTS)


def is_failed(verdict, results):
    """True for a failed night. `auto` reads it from the results of the jobs."""
    if verdict != AUTO:
        return verdict == FAILED
    if not results:
        raise SystemExit("nightly_issue: auto needs --needs, a JSON object with the result of each job")
    return bool(failing_jobs(results))


def night_comment(failed, date, run_url, results):
    """The text that a night adds to its issue: one line, and for a failed night the failed jobs when known."""
    if not failed:
        return f"The nightly run of {date} passed, so this issue is closed: {run_url}"
    lines = [f"The nightly run of {date} failed: {run_url}"]
    names = failing_jobs(results)
    if names:
        lines.append("Failed: " + ", ".join(names))
    return "\n".join(lines)


def command_of(action, repo, kind):
    """The `gh` command of one action, as an argv list."""
    if action.verb == OPEN:
        return ["gh", "issue", "create", "--repo", repo, "--title", kind.title, "--body", action.body]
    if action.verb == COMMENT:
        return ["gh", "issue", "comment", str(action.number), "--repo", repo, "--body", action.body]
    return ["gh", "issue", "close", str(action.number), "--repo", repo, "--comment", action.body]


def describe(action):
    if action.verb == OPEN:
        return "open a new issue"
    return f"{'comment on' if action.verb == COMMENT else 'close'} #{action.number}"


def shell_word(arg):
    """`arg` as one word of a bash or zsh command line, on one line: a line break is written \\n inside $'...'."""
    if "\n" not in arg:
        return shlex.quote(arg)
    escaped = arg.replace("\\", "\\\\").replace("'", "\\'").replace("\n", "\\n")
    return f"$'{escaped}'"


def dry_run_lines(commands):
    return [" ".join(shell_word(arg) for arg in argv) for argv in commands]


def failure_detail(failure):
    """Why a command failed: what it wrote on standard error when that was read, else its exit status."""
    if isinstance(failure, subprocess.CalledProcessError):
        return (failure.stderr or "").strip() or f"exit status {failure.returncode}"
    return str(failure)


def run(argv, **options):
    """Runs `argv`; a command that fails or is missing ends the tool with a message that leaves the arguments out."""
    try:
        return subprocess.run(argv, check=True, text=True, **options)
    except (subprocess.CalledProcessError, OSError) as failure:
        raise SystemExit(f"nightly_issue: {shlex.join(argv[:COMMAND_WORDS])} failed: {failure_detail(failure)}") from failure


def post_record(kind, repo, issues, comments, intro, open_new):
    """Comments `comments` on the oldest open issue of `kind`. With none open, opens one and comments on it,
    when `open_new`; else does nothing. Returns the number of the issue, or None."""
    numbers = open_issues_of(kind, issues)
    if numbers:
        number = numbers[0]
    elif open_new:
        body = "\n\n".join((kind.marker, MUTANTS_STAY, intro))
        created = run(command_of(Action(OPEN, None, body), repo, kind), capture_output=True).stdout
        number = int(created.strip().rsplit("/", 1)[1])  # gh prints the address of the new issue
    else:
        return None
    for comment in comments:
        run(command_of(Action(COMMENT, number, comment), repo, kind))
    return number


def load_issues(repo, issues_file):
    if issues_file:
        return json.loads(pathlib.Path(issues_file).read_text())
    listing = ["gh", "issue", "list", "--repo", repo, "--state", "open", "--limit", str(ISSUE_LIMIT),
               "--json", "number,body"]
    return json.loads(run(listing, capture_output=True).stdout)


def today():
    return datetime.datetime.now(datetime.timezone.utc).date()


def parse_args(argv):
    parser = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    parser.add_argument("kind", choices=sorted(name for name, kind in KINDS.items() if kind.closes_when_clean))
    parser.add_argument("verdict", choices=VERDICTS)
    parser.add_argument("--repo", required=True, help="OWNER/NAME of the repository that holds the issues")
    parser.add_argument("--run-url", required=True, help="the page of the workflow run, named in each comment")
    parser.add_argument("--date", type=datetime.date.fromisoformat, default=None, help="the night, YYYY-MM-DD (default: today, UTC)")
    parser.add_argument("--needs", help="the JSON of ${{ toJSON(needs) }}")
    parser.add_argument("--text", help="a file with more text for the body of a new issue")
    parser.add_argument("--issues", help="a file in the format of `gh issue list --json number,body`, instead of GitHub")
    parser.add_argument("--dry-run", action="store_true", help="print the commands that would write, run none")
    return parser.parse_args(argv)


def carry_out(actions, commands, dry_run):
    """Says what is done on standard error, then prints the commands (a dry run) or runs them."""
    for action in actions:
        print(f"nightly_issue: {describe(action)}", file=sys.stderr)
    if not commands:
        print("nightly_issue: nothing to do", file=sys.stderr)
    elif dry_run:
        print("\n".join(dry_run_lines(commands)))
    else:
        for command in commands:
            run(command)


def main(argv=None):
    args = parse_args(argv)
    kind = KINDS[args.kind]
    results = parse_needs(args.needs)
    failed = is_failed(args.verdict, results)
    comment = night_comment(failed, (args.date or today()).isoformat(), args.run_url, results)
    intro = pathlib.Path(args.text).read_text().strip() if args.text else ""
    actions = decide(kind, failed, load_issues(args.repo, args.issues), comment, intro)
    carry_out(actions, [command_of(action, args.repo, kind) for action in actions], args.dry_run)
    return 0


if __name__ == "__main__":
    sys.exit(main())

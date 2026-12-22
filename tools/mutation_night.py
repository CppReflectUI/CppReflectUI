#!/usr/bin/env python3
"""The mutation run of one night, summed from the reports of its shards.

    python3 tools/mutation_night.py --plan MATRIX --reports DIR --history FILE --commit SHA --date YYYY-MM-DD
        --run-url URL --repo OWNER/NAME [--record] [--summary FILE] [--github-output FILE] [--dry-run]

A survivor is no failure of a night: this tool ends with 0 whatever the tests killed. It publishes the
score (killed / (killed + survived) of the judged mutants; accepted and invalid ones are not in it), lists
the survivors on the issue of the mutants (tools/nightly_issue.py), and says which shards did not finish.

--plan is the matrix of tools/mutation_plan.py; --reports is a directory with mutation-<shard>/mutation-report.json
for each shard. A planned shard with no report is named, never left out of the sum. --history is a file of
one JSON line per recorded night; a score below the last line is said as a fall. --record appends tonight's
line, when every shard wrote a report. --github-output gets `complete=true` when every planned shard judged
every one of its mutants: only then may the base of the next night move, so that no line goes unjudged.
--dry-run writes nothing to GitHub or to the history.
"""

import argparse
import json
import pathlib
import sys

import mutation_summary
import nightly_issue

REPORT = "mutation-report.json"
# GitHub refuses a comment of more than 65,536 characters; the rest is room for the code fence.
COMMENT_LIMIT = 60000
# A survivor is one line of the report. A line longer than this is cut, so that a comment can hold it.
LINE_LIMIT = 1000
# A header with this share of its judged mutants surviving, over at least so many, is more likely judged by
# tests that never call it than tested that badly (detail/png.hpp: 3 of 1613 killed, 2026-12-20).
SUSPECT_SURVIVED_PERCENT = 90
SUSPECT_MIN_JUDGED = 10
FALL = ("**The score fell: {score}% tonight, {before}% on {date} (commit {commit}).** Each night judges the lines "
        "changed since the night before, so the two numbers measure different code.")
SUSPECT = ("Suspected mapping mistake: {header}: {survived} of {judged} judged mutants survived. Check that its tests "
           "in tools/mutation_tests.json call what it declares.")


def report_paths(reports, shard, shards):
    """Where the report of `shard` can be: in the directory of its artifact, or, when the run had one shard,
    directly in `reports`, where download-artifact puts the only artifact it finds."""
    paths = [reports / f"mutation-{shard['name']}" / REPORT]
    return paths + ([reports / REPORT] if len(shards) == 1 else [])


def read_reports(shards, reports):
    """([(shard name, report)], [names of the shards with no report]), in the order of the plan."""
    rows, missing = [], []
    for shard in shards:
        path = next((p for p in report_paths(reports, shard, shards) if p.is_file()), None)
        if path is None:
            missing.append(shard["name"])
        else:
            rows.append((shard["name"], json.loads(path.read_text())))
    return rows, missing


def score_of(killed, survived):
    """The percent of the judged mutants that a test killed, or None when none was judged."""
    return round(100 * killed / (killed + survived), 1) if killed + survived else None


def by_header(rows):
    """{header: {killed, survived, survivors}}: the parts of a header are one header."""
    headers = {}
    for _, row in rows:
        total = headers.setdefault(row["header"], {"killed": 0, "survived": 0, "survivors": []})
        total["killed"] += row["killed"]
        total["survived"] += row["survived"]
        total["survivors"] += row["survivors"]
    return headers


def suspects(headers):
    found = []
    for header, total in sorted(headers.items()):
        judged = total["killed"] + total["survived"]
        if judged >= SUSPECT_MIN_JUDGED and 100 * total["survived"] >= SUSPECT_SURVIVED_PERCENT * judged:
            found.append(SUSPECT.format(header=header, survived=total["survived"], judged=judged))
    return found


def night_of(shards, reports):
    rows, missing = read_reports(shards, reports)
    headers = by_header(rows)
    killed = sum(total["killed"] for total in headers.values())
    survived = sum(total["survived"] for total in headers.values())
    unfinished = [f"{name}: {row['judged']} of {row['mutants']} mutants were judged; the rest were not reached."
                  for name, row in rows if not row["complete"]]
    return {"killed": killed, "survived": survived, "score": score_of(killed, survived),
            "accepted": sum(row["accepted"] for _, row in rows), "headers": headers, "missing": missing,
            "unfinished": unfinished, "complete": not missing and not unfinished}


def last_recorded(history):
    """The last line of the history that has a score, or None."""
    if not history.is_file():
        return None
    lines = [json.loads(line) for line in history.read_text().splitlines() if line.strip()]
    return next((line for line in reversed(lines) if line.get("score") is not None), None)


def headline(night, before):
    """The lines that the summary of the run and the comment on the issue both begin with."""
    if night["score"] is None:
        lines = ["Mutation score: none, no mutant was judged."]
    else:
        lines = [f"Mutation score: {night['score']}% ({night['killed']} killed, {night['survived']} survived, "
                 f"{night['accepted']} accepted and not counted)."]
        if before and night["score"] < before["score"]:
            lines.append(FALL.format(score=night["score"], before=before["score"], date=before["date"],
                                     commit=before["commit"][:7]))
    if night["missing"]:
        lines.append("No report, so not in the score: " + ", ".join(night["missing"]) + ".")
    lines += [f"Out of time: {line}" for line in night["unfinished"]]
    return lines + suspects(night["headers"])


def survivor_line(header, survivor):
    """`include/crui/x.hpp:12: before  ->  after`, from the `line 12: before  ->  after` of a report."""
    place, _, change = survivor.partition(": ")
    return f"{header}:{place.removeprefix('line ')}: {change}"[:LINE_LIMIT]


def survivor_blocks(headers, limit):
    """The survivors as Markdown code blocks under their headers, each block no longer than `limit`."""
    blocks = []
    for header, total in sorted(headers.items()):
        lines = [survivor_line(header, s) for s in total["survivors"]]
        while lines:
            taken, size = 0, 0
            while taken < len(lines) and (taken == 0 or size + len(lines[taken]) + 1 <= limit):
                size += len(lines[taken]) + 1
                taken += 1
            blocks.append("\n".join([f"### {header}", "```", *lines[:taken], "```"]))
            lines = lines[taken:]
    return blocks


def comments_of(head, blocks, limit=COMMENT_LIMIT):
    """`head` and the blocks, as few comments of at most `limit` characters as their order allows."""
    comments = [head]
    for block in blocks:
        if len(comments[-1]) + len(block) + 2 <= limit:
            comments[-1] += "\n\n" + block
        else:
            comments.append(block)
    return comments


def summary_of(night, head_lines):
    rows = [f"| {header} | {total['killed']} | {total['survived']} |"
            for header, total in sorted(night["headers"].items())]
    table = ["| Header | Killed | Survived |", "|---|---|---|", *rows] if rows else []
    return "\n".join(["### Mutation, the whole run", "", "\n\n".join(head_lines), "", *table]) + "\n"


def parse_args(argv):
    parser = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    parser.add_argument("--plan", required=True, help="the matrix of the plan, as JSON")
    parser.add_argument("--reports", required=True, type=pathlib.Path)
    parser.add_argument("--history", required=True, type=pathlib.Path)
    parser.add_argument("--commit", required=True)
    parser.add_argument("--date", required=True)
    parser.add_argument("--run-url", required=True)
    parser.add_argument("--repo", required=True)
    parser.add_argument("--record", action="store_true", help="add tonight's score to the history")
    parser.add_argument("--summary", help="file named by $GITHUB_STEP_SUMMARY")
    parser.add_argument("--github-output", help="file named by $GITHUB_OUTPUT")
    parser.add_argument("--issues", help="a file in the format of `gh issue list --json number,body`, instead of GitHub")
    parser.add_argument("--dry-run", action="store_true", help="print the comments, write nothing")
    return parser.parse_args(argv)


def append(path, text):
    with open(path, "a") as out:
        out.write(text)


def publish(args, night, head_lines):
    """The survivors and the score, on the issue of the mutants. The issue is opened only for a night with
    something to do: survivors, or a shard that did not finish."""
    head = "\n\n".join([f"Night of {args.date} at {args.commit}: {args.run_url}", *head_lines])
    comments = comments_of(head, survivor_blocks(night["headers"], COMMENT_LIMIT - LINE_LIMIT))
    if args.dry_run:
        print("\n\n".join(comments))
        return
    nightly_issue.post_record(nightly_issue.KINDS["mutation"], args.repo, nightly_issue.load_issues(args.repo, args.issues),
                              comments, mutation_summary.HOW_TO_TRIAGE,
                              open_new=night["survived"] > 0 or not night["complete"])


def main(argv=None):
    args = parse_args(argv)
    night = night_of(json.loads(args.plan)["include"], args.reports)
    before = last_recorded(args.history)
    head_lines = headline(night, before)
    if args.summary:
        append(args.summary, summary_of(night, head_lines))
    if len(head_lines) > 1:
        print("::warning title=Mutation::" + " ".join(head_lines))
    publish(args, night, head_lines)
    # After the issue: when the list could not be written, this tool fails and the base stays.
    if args.record and not args.dry_run and not night["missing"] and night["score"] is not None:
        append(args.history, json.dumps({"date": args.date, "commit": args.commit, "killed": night["killed"],
                                         "survived": night["survived"], "score": night["score"]}) + "\n")
    if args.github_output:
        append(args.github_output, f"complete={str(night['complete']).lower()}\n")
    return 0


if __name__ == "__main__":
    sys.exit(main())

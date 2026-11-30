#!/usr/bin/env python3
"""Checks that every commit of a pull request is signed off (the Developer Certificate of Origin).

    python3 tools/check_dco.py <base> <head>

Each commit in base..head needs a line `Signed-off-by: Name <address>` whose address is its
author's (`git commit -s` writes it). Skipped, and said so:

- a merge commit: a branch is brought up to date by merging main into it, and GitHub's button
  "Update branch" makes such a merge too. Its changes are the commits it brings, checked where
  they were made.
- a commit of a bot (an author ending in [bot]), such as Dependabot's.

A commit that lacks the line is accepted when a later commit of the range remediates it, as the
DCO app of GitHub (probot) allows: a commit whose message has a line

    I, Name <address>, hereby add my Signed-off-by to this commit: <sha>

(one line for each commit, the full sha or its first seven characters or more), and a
Signed-off-by line, both of the address of the commit's author.

Uses git and the standard library. Exits with 1 and the commits that lack the line.
"""

import re
import subprocess
import sys

SIGN_OFF = re.compile(r"^Signed-off-by: .+ <([^>]+)>\s*$", re.M | re.I)
REMEDIATION = re.compile(r"^I, .+? <([^>]+)>, hereby add my Signed-off-by to this commit: ([0-9a-f]{7,40})\s*$",
                         re.M | re.I)
MIN_SHA = 7
BOT = re.compile(r"\[bot\]", re.I)
FIELD = "\x1f"
RECORD = "\x1e"


def commits(base: str, head: str, cwd: str | None = None) -> list[dict]:
    """The commits of base..head, oldest first: sha, parents, author name and address, message."""
    out = subprocess.run(
        ["git", "log", "--reverse", f"--format=%H{FIELD}%P{FIELD}%an{FIELD}%ae{FIELD}%B{RECORD}", f"{base}..{head}"],
        cwd=cwd, capture_output=True, text=True, check=True).stdout
    found = []
    for record in out.split(RECORD):
        if not record.strip():
            continue
        sha, parents, name, address, message = record.strip("\n").split(FIELD, 4)
        found.append({"sha": sha, "parents": parents.split(), "name": name, "address": address, "message": message})
    return found


def remediated(found: list[dict]) -> list[tuple[str, str]]:
    """(sha, address) of every commit that a commit of the range remediates: the remediation names the
    address, and carries the sign-off of that address."""
    out = []
    for commit in found:
        signed = {a.lower() for a in SIGN_OFF.findall(commit["message"])}
        out += [(sha.lower(), address.lower()) for address, sha in REMEDIATION.findall(commit["message"])
                if address.lower() in signed]
    return out


def is_remediated(commit: dict, remedies: list[tuple[str, str]]) -> bool:
    """Whether a remediation names this commit by its sha (seven characters or more) and its author."""
    return any(commit["sha"].startswith(sha) and len(sha) >= MIN_SHA and commit["address"].lower() == address
               for sha, address in remedies)


def verdict(commit: dict, remedies: list[tuple[str, str]] = ()) -> str | None:
    """None when the commit passes; else why it is skipped ("skip: ...") or fails."""
    if len(commit["parents"]) > 1:
        return "skip: a merge commit"
    if BOT.search(commit["name"]) or BOT.search(commit["address"]):
        return "skip: a bot"
    addresses = [a.lower() for a in SIGN_OFF.findall(commit["message"])]
    if commit["address"].lower() in addresses:
        return None
    if is_remediated(commit, remedies):
        return None
    if addresses:
        return f"signed off by {', '.join(addresses)}, not by its author {commit['address']}"
    return "no Signed-off-by line"


def main(arguments: list[str]) -> int:
    if len(arguments) != 2:
        sys.exit(__doc__)
    failed = 0
    found = commits(*arguments)
    remedies = remediated(found)
    for commit in found:
        why = verdict(commit, remedies)
        subject = commit["message"].splitlines()[0] if commit["message"] else ""
        if why is None:
            continue
        print(f"{commit['sha'][:10]} {subject}: {why}")
        failed += not why.startswith("skip")
    if failed:
        print(f"\n{failed} commit(s) not signed off. If the last commit is not pushed, `git commit -s --amend`. "
              "Otherwise add a commit that remediates each one, with a message line "
              "`I, Name <address>, hereby add my Signed-off-by to this commit: <sha>` and `git commit -s`. "
              "CONTRIBUTING.md says why.")
        return 1
    print(f"dco: {len(found)} commits, all signed off or skipped")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))

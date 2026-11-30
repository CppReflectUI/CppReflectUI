#!/usr/bin/env python3
"""Checks that every commit of a pull request is signed off (the Developer Certificate of Origin).

    python3 tools/check_dco.py <base> <head>

Each commit in base..head needs a line `Signed-off-by: Name <address>` whose address is its
author's (`git commit -s` writes it). Skipped, and said so:

- a merge commit: a branch is brought up to date by merging main into it, and GitHub's button
  "Update branch" makes such a merge too. Its changes are the commits it brings, checked where
  they were made.
- a commit of a bot (an author ending in [bot]), such as Dependabot's.

Uses git and the standard library. Exits with 1 and the commits that lack the line.
"""

import re
import subprocess
import sys

SIGN_OFF = re.compile(r"^Signed-off-by: .+ <([^>]+)>\s*$", re.M | re.I)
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


def verdict(commit: dict) -> str | None:
    """None when the commit passes; else why it is skipped ("skip: ...") or fails."""
    if len(commit["parents"]) > 1:
        return "skip: a merge commit"
    if BOT.search(commit["name"]) or BOT.search(commit["address"]):
        return "skip: a bot"
    addresses = [a.lower() for a in SIGN_OFF.findall(commit["message"])]
    if commit["address"].lower() in addresses:
        return None
    if addresses:
        return f"signed off by {', '.join(addresses)}, not by its author {commit['address']}"
    return "no Signed-off-by line"


def main(arguments: list[str]) -> int:
    if len(arguments) != 2:
        sys.exit(__doc__)
    failed = 0
    found = commits(*arguments)
    for commit in found:
        why = verdict(commit)
        subject = commit["message"].splitlines()[0] if commit["message"] else ""
        if why is None:
            continue
        print(f"{commit['sha'][:10]} {subject}: {why}")
        failed += not why.startswith("skip")
    if failed:
        print(f"\n{failed} commit(s) not signed off. Sign them off with `git rebase --signoff {arguments[0]}`, "
              "then push again. CONTRIBUTING.md says why.")
        return 1
    print(f"dco: {len(found)} commits, all signed off or skipped")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))

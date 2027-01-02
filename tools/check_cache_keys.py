#!/usr/bin/env python3
"""No job of CI takes the compiler cache of another.

.github/actions/setup saves a job's cache under a key made of the job's name (the input cache-key) and the
commit, and restores the newest cache whose key begins with restore-keys. When what one job asks for is the
beginning of another job's key, it gets that job's cache whenever that one was saved later: its flags differ,
nothing is a hit, and the job builds everything. This check reads the two lines of the action and every
cache-key the workflows pass, and fails for each such pair.

Run: python3 tools/check_cache_keys.py
"""

import json
import pathlib
import re
import sys

import mutation_plan

ROOT = pathlib.Path(__file__).resolve().parent.parent
ACTION = ROOT / ".github" / "actions" / "setup" / "action.yml"
WORKFLOWS = ROOT / ".github" / "workflows"
PRESETS = ROOT / "CMakePresets.json"
NAME = "${{ inputs.cache-key }}"
LINE = r"^\s*{}:\s*(\S.*?)\s*$"
COMMIT = "0" * 40  # what ${{ github.sha }} becomes: forty hexadecimal digits
# A cache-key made with this is a shard of the nightly mutation run; any other ${{ ... }} is a preset.
SHARD = "matrix.name"


def line_of(text: str, key: str) -> str:
    """The value of the one line `key:` of the action."""
    found = re.findall(LINE.format(re.escape(key)), text, re.M)
    if len(found) != 1:
        raise ValueError(f"{len(found)} lines '{key}:' in the action, expected 1")
    return found[0]


def names_of(workflows: list[str], presets: list[str], shards: list[str]) -> set[str]:
    """Every name a workflow passes as cache-key. One made with ${{ ... }} stands for each shard of the
    mutation run or each preset, in the place of the expression: more names than one run has."""
    names = set()
    for text in workflows:
        for passed in re.findall(LINE.format("cache-key"), text, re.M):
            stands_for = shards if SHARD in passed else presets
            names |= {re.sub(r"\$\{\{.*?\}\}", one, passed) for one in stands_for}
    return names


def shards_of(root: pathlib.Path) -> list[str]:
    """The name of every shard the mutation run can have: those of every header, as its plan names them."""
    config = json.loads((root / "tools" / "mutation_tests.json").read_text(encoding="utf-8"))
    headers = sorted((root / mutation_plan.HEADER_DIR).rglob("*" + mutation_plan.HEADER_SUFFIX))
    return [shard["name"] for header in headers
            for shard in mutation_plan.shard_for(header.relative_to(root).as_posix(), config)]


def taken(key: str, asked: str, names: set[str]) -> list[tuple[str, str]]:
    """The pairs (a, b) of names where the job `a` asks for the beginning of the key of the job `b`."""
    def made(template: str, name: str) -> str:
        return template.replace(NAME, name).replace("${{ github.sha }}", COMMIT)

    return sorted((a, b) for a in names for b in names if a != b and made(key, b).startswith(made(asked, a)))


def main() -> int:
    action = ACTION.read_text(encoding="utf-8")
    presets = [preset["name"] for preset in json.loads(PRESETS.read_text(encoding="utf-8"))["configurePresets"]]
    workflows = [path.read_text(encoding="utf-8") for path in sorted(WORKFLOWS.glob("*.yml"))]
    names = names_of(workflows, presets, shards_of(ROOT))
    pairs = taken(line_of(action, "key"), line_of(action, "restore-keys"), names)
    for a, b in pairs:
        print(f"{ACTION.relative_to(ROOT)}: the job '{a}' takes the compiler cache of '{b}'")
    print(f"{len(names)} names of a compiler cache, {len(pairs)} that take another's")
    return 1 if pairs else 0


if __name__ == "__main__":
    sys.exit(main())

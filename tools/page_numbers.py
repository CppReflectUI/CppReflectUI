#!/usr/bin/env python3
"""The numbers that the pages show, written once from a measurement or a count.

    python3 tools/page_numbers.py check                   exit 1 when a page differs from the numbers
    python3 tools/page_numbers.py check --compile-fail N  also exit 1 when CMake registered another count
    python3 tools/page_numbers.py write                   writes the numbers into the pages
    python3 tools/page_numbers.py refresh                 reads the latest nightly run on main whose job
                                                     `arm` passed (needs gh), then writes
    python3 tools/page_numbers.py refresh --from-file arm-run.txt --date D --commit C --run URL
                                                     the same, from the output of tools/arm-run.sh
    python3 tools/page_numbers.py refresh-watch           reads the sizes of the watch's image from the newest
                                                     night of the history on the branch metrics (needs a
                                                     fetched origin/metrics), then writes
    python3 tools/page_numbers.py refresh-watch --history history.jsonl
                                                     the same, from a copy of that history

A key may end with `|N` to round a measured number to N decimals (`measured.core_g|1`).
A page holds a number between two comments: `<!-- number: arm_m4.cppreflectui.text -->279,364<!-- /number -->`.
The text between them belongs to this tool. The keys are:

- `compile_fail.more_than`: the compile-fail tests that tests/CMakeLists.txt registers, rounded down
  to a multiple of COUNT_STEP and below the count, so that "more than N" holds.
- `count.<what>`: counted in the repository each time, never stored (COUNTED): `test_sources_more_than`
  (the C++ files at the top of tests/, rounded down to a multiple of SOURCES_STEP and below the count), `reference_pictures` (tests/ref/*.png), `cost_probes` (the
  compile probes of tools/metrics/probes.json), `presets` (the configure presets of CMakePresets.json
  that are not hidden), `presets_push` and `presets_nightly` (those of them that
  .github/workflows/ci.yml and nightly.yml name), `fuzz_targets` (the C++ files of fuzz/ except
  replay_main.cpp), `watch_screens` (the pages that
  examples/watch/screens/pages.hpp declares), `watch_apps` (the applications of the launcher, the
  enumerators of `app` in examples/watch/screens/apps.hpp), `watch_features`, `watch_cases` and
  `watch_scenarios` (those of examples/watch/features.json, which the test watch_scenario_features
  holds to what the program declares), `watch_tokens` (the tokens of examples/watch/design/tokens.json),
  `watch_raw_values` and `watch_unchecked` (the `crui::raw(` and the `crui::..._unchecked<` that the
  watch's own sources hold: examples/watch without its tests and scenarios).
- `proof.<program>.<what>`: counted each time from the run documents a program keeps of its board
  (PROOFS; tools/scenario_report.py --json writes them). Of each scenario that the program's features
  file runs on a board, the newest run that ran it counts: `scenarios` (how many the file runs on a
  board), `passed` (how many of them passed then), `expectations` (what held in those) and `newest`
  (the day of the newest of these runs).
- `migration.<toolkit>.works` and `migration.<toolkit>.concepts`: the concepts of a toolkit in
  docs/migration/coverage.json that work, and all of them, as tools/migration_matrix.py counts them.
- Any other key is a field of tools/metrics/numbers.json: `arm_m4.<program>.<field>` from the
  nightly job `arm`, `watch.image.<field>` from the nightly history (the watch built for the
  ESP32-S3), and measured numbers that name their source beside them (`set_stack.bytes`).
  A number of bytes is written with a comma for thousands. A field that is null there is not
  measured yet, and a page that names it fails the check.

The pages are README.md, the Markdown of docs/ (not docs/research/) and the HTML of site/ (not the
generated site/docs/). Uses the standard library only, and gh for `refresh`.
"""

import argparse
import json
import pathlib
import re
import subprocess
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
NUMBERS = ROOT / "tools" / "metrics" / "numbers.json"
sys.path.insert(0, str(ROOT / "tools"))
import features  # noqa: E402  (finds the run documents of a directory)
import rules  # noqa: E402  (its parser of tests/CMakeLists.txt finds every compile-fail test)
import migration_matrix  # noqa: E402  (counts the concepts of a toolkit as Status shows them)

# A new compile-fail test comes with nearly every new message, many a week. With the exact count on
# the pages, each of those pull requests would change four pages and collide with the others; with a
# step of 50 a page changes once in about fifty tests.
COUNT_STEP = 50
# A new test file comes with nearly every feature: with the exact count, each of those pull requests
# would change Status and collide with the others.
SOURCES_STEP = 25
# The one C++ file of fuzz/ that is no target: the main() that runs a target on the files of a corpus.
FUZZ_REPLAY = "replay_main.cpp"
MARKER = re.compile(r"(<!-- number: ([\w.|]+) -->)(.*?)(<!-- /number -->)")
HEAP = re.compile(r"\b(screen|task):\s+(\d+) bytes of LVGL's heap")
NIGHTLY = "nightly.yml"
ARM_JOB = "arm"
# The programs whose proof on a board the pages count: the features a program prints, and the folder
# of the run documents of its board.
PROOFS = {"watch": ("examples/watch/features.json", "ports/esp32s3_amoled_175/watch/proof")}
# The nightly probes that are the sizes of the watch's image, and the field each is kept in.
WATCH_SIZES = {"esp32s3_flash": "flash", "esp32s3_ram": "ram", "esp32s3_psram": "psram"}
METRICS_HISTORY = "origin/metrics:history.jsonl"
APPS = re.compile(r"^enum app : int \{(.*?)\};", re.M | re.S)


def pages(root: pathlib.Path = ROOT) -> list[pathlib.Path]:
    docs = [p for p in sorted((root / "docs").rglob("*.md")) if "research" not in p.relative_to(root).parts]
    site = [p for p in sorted((root / "site").rglob("*.html")) if "docs" not in p.relative_to(root / "site").parts]
    return [root / "README.md", *docs, *site, root / "docs" / "reference" / "rules.json"]


def compile_fail_count() -> int:
    return len(rules.all_pins())


def more_than(count: int, step: int = COUNT_STEP) -> int:
    """The largest multiple of `step` below `count`: "more than N" stays true."""
    return (count - 1) // step * step


def preset_names(root: pathlib.Path) -> list[str]:
    presets = json.loads((root / "CMakePresets.json").read_text(encoding="utf-8"))["configurePresets"]
    return [p["name"] for p in presets if not p.get("hidden")]


def presets_of(root: pathlib.Path, workflow: str) -> int:
    """The presets a workflow names outside its comments. A name counts whole: host-v96 is not host-v96-asan."""
    lines = (root / ".github" / "workflows" / workflow).read_text(encoding="utf-8").splitlines()
    text = "\n".join(line.split(" #")[0] for line in lines if not line.lstrip().startswith("#"))
    return sum(1 for name in preset_names(root) if re.search(rf"(?<![\w-]){re.escape(name)}(?![\w-])", text))


def fuzz_targets(root: pathlib.Path) -> int:
    return sum(1 for f in (root / "fuzz").glob("*.cpp") if f.name != FUZZ_REPLAY)


def compile_probes(root: pathlib.Path) -> int:
    probes = json.loads((root / "tools" / "metrics" / "probes.json").read_text(encoding="utf-8"))["probes"]
    return sum(1 for p in probes if p["kind"] == "compile")


WATCH = pathlib.Path("examples") / "watch"
# The folders of the watch that test it: what they write is no part of the program.
WATCH_TESTS = {"tests", "scenarios"}


def watch_screens(root: pathlib.Path) -> int:
    pages_hpp = (root / "examples" / "watch" / "screens" / "pages.hpp").read_text(encoding="utf-8")
    return len(re.findall(r"^extern const crui::page ", pages_hpp, re.M))


def watch_features(root: pathlib.Path) -> dict:
    return json.loads((root / "examples" / "watch" / "features.json").read_text(encoding="utf-8"))


def watch_apps(root: pathlib.Path) -> int:
    apps_hpp = (root / "examples" / "watch" / "screens" / "apps.hpp").read_text(encoding="utf-8")
    listed = APPS.search(apps_hpp)
    if listed is None:
        raise KeyError("count.watch_apps: examples/watch/screens/apps.hpp has no `enum app : int`")
    return len(re.findall(r"\w+", re.sub(r"//.*", "", listed.group(1))))


def tokens_in(node) -> int:
    if not isinstance(node, dict):
        return 0
    if "$value" in node:
        return 1
    return sum(tokens_in(child) for name, child in node.items() if name == "$root" or not name.startswith("$"))


def watch_tokens(root: pathlib.Path) -> int:
    return tokens_in(json.loads((root / WATCH / "design" / "tokens.json").read_text(encoding="utf-8")))


def watch_sources(root: pathlib.Path) -> str:
    """The text of the watch's own sources: its screens and what they share, without what tests it."""
    files = (file for kind in ("*.cpp", "*.hpp") for file in (root / WATCH).rglob(kind)
             if not WATCH_TESTS & set(file.relative_to(root / WATCH).parts[:-1]))
    return "".join(file.read_text(encoding="utf-8") for file in sorted(files))


def written(pattern: str):
    return lambda root: len(re.findall(pattern, watch_sources(root)))


COUNTED = {
    "count.watch_apps": watch_apps,
    "count.watch_cases": lambda root: sum(len(feature["cases"]) for feature in watch_features(root)["features"]),
    "count.watch_features": lambda root: len(watch_features(root)["features"]),
    "count.watch_raw_values": written(r"\bcrui::raw\("),
    "count.watch_scenarios": lambda root: len(watch_features(root)["scenarios"]),
    "count.watch_screens": watch_screens,
    "count.watch_tokens": watch_tokens,
    "count.watch_unchecked": written(r"\bcrui::\w+_unchecked<"),
    "count.test_sources_more_than": lambda root: more_than(len(list((root / "tests").glob("*.cpp"))), SOURCES_STEP),
    "count.reference_pictures": lambda root: len([f for f in (root / "tests" / "ref").glob("*.png") if not f.stem.endswith("_err")]),
    "count.cost_probes": compile_probes,
    "count.fuzz_targets": fuzz_targets,
    "count.presets": lambda root: len(preset_names(root)),
    "count.presets_push": lambda root: presets_of(root, "ci.yml"),
    "count.presets_nightly": lambda root: presets_of(root, "nightly.yml"),
}


def migration_count(key: str, root: pathlib.Path) -> int:
    """`migration.<toolkit>.works` or `.concepts`, from docs/migration/coverage.json."""
    _, toolkit, what = key.split(".")
    data = json.loads((root / "docs" / "migration" / "coverage.json").read_text(encoding="utf-8"))
    framework = next((f for f in data["frameworks"] if f["id"] == toolkit), None)
    if framework is None or what not in ("works", "concepts"):
        raise KeyError(f"{key}: no such number")
    works, concepts = migration_matrix.counts(framework)
    return works if what == "works" else concepts


def ran_plainly(scenario: dict) -> bool:
    return not scenario.get("way") and scenario["verdict"] != "skipped"


def run_documents(folder: pathlib.Path) -> list[dict]:
    """The run documents of a folder, the oldest first; none for a program with no run yet."""
    files = features.run_files([folder]) if folder.is_dir() else []
    return sorted((json.loads(file.read_text(encoding="utf-8")) for file in files), key=lambda one: one["started"])


def newer(entry: dict, than: dict | None) -> bool:
    return than is None or entry["started"] >= than["started"]


def board_entries(program: str, root: pathlib.Path) -> dict:
    """For each scenario that `program` runs on a board, its newest entry on record that ran it in the
    plain way, with the day it began; None for a scenario that no run on record ran. An entry began
    when it says so, as one run again later in its document does, and with its document otherwise."""
    declared, runs = PROOFS[program]
    scenarios = json.loads((root / declared).read_text(encoding="utf-8"))["scenarios"]
    found = {scenario["name"]: None for scenario in scenarios if scenario.get("board")}
    for run in run_documents(root / runs):
        for scenario in filter(ran_plainly, run["scenarios"]):
            entry = {"started": run["started"]} | scenario
            if entry["name"] in found and newer(entry, found[entry["name"]]):
                found[entry["name"]] = entry | {"day": entry["started"][:10]}
    return found


def that_passed(found: dict) -> list[dict]:
    return [entry for entry in found.values() if entry is not None and entry["verdict"] == "passed"]


PROOF = {
    "scenarios": len,
    "passed": lambda found: len(that_passed(found)),
    "expectations": lambda found: sum(entry["held"] for entry in that_passed(found)),
    "newest": lambda found: max((entry["day"] for entry in found.values() if entry is not None), default=None),
}


def proof_value(key: str, root: pathlib.Path) -> int | str:
    """`proof.<program>.<what>`, from the run documents of the program's board."""
    _, program, what = key.split(".")
    if program not in PROOFS or what not in PROOF:
        raise KeyError(f"{key}: no such number")
    value = PROOF[what](board_entries(program, root))
    if value is None:
        raise KeyError(f"{key}: no run on record")
    return value


# A key of one of these groups is counted by the function beside it, when it has two dots.
COUNTED_GROUPS = {"migration": migration_count, "proof": proof_value}


def counted(key: str, root: pathlib.Path = ROOT) -> int | str | None:
    """The value of a counted key, or None for a key that is not counted."""
    if key in COUNTED:
        return COUNTED[key](root)
    if key.startswith("count."):
        raise KeyError(f"{key}: no such number")
    group = key.split(".")[0]
    if group in COUNTED_GROUPS and key.count(".") == 2:
        return COUNTED_GROUPS[group](key, root)
    return None


def rounded(value, digits: str):
    """`value` rounded to `digits` decimals: the key `measured.core_g|1` shows 9.6 where the file holds 9.563."""
    if not isinstance(value, (int, float)) or isinstance(value, bool):
        raise KeyError(f"cannot round {value!r}")
    return f"{value:.{int(digits)}f}"


def shown(value) -> str:
    return f"{value:,}" if isinstance(value, int) else str(value)


def value_of(key: str, numbers: dict, count: int) -> str:
    """The text a page shows for `key`. Raises KeyError with the reason for a key with no value."""
    if key == "compile_fail.more_than":
        return shown(more_than(count))
    digits = None
    if "|" in key:
        key, digits = key.split("|", 1)
    if (number := counted(key)) is not None:
        return shown(number)
    node = numbers
    for part in key.split("."):
        if node is None:
            break
        if not isinstance(node, dict) or part not in node:
            raise KeyError(f"{key}: no such number")
        node = node[part]
    if node is None:
        raise KeyError(f"{key}: not measured yet")
    if isinstance(node, dict):
        raise KeyError(f"{key}: a group, not a number")
    return rounded(node, digits) if digits is not None else shown(node)


def render(text: str, numbers: dict, count: int) -> tuple[str, list[str]]:
    """`text` with every marked number written again, and the keys that have no value."""
    problems = []

    def one(m: re.Match) -> str:
        try:
            return m[1] + value_of(m[2], numbers, count) + m[4]
        except KeyError as reason:
            problems.append(reason.args[0])
            return m[0]

    return MARKER.sub(one, text), problems


def page_problems(paths: list[pathlib.Path], numbers: dict, count: int, fix: bool) -> list[str]:
    problems = []
    for path in paths:
        text = path.read_text(encoding="utf-8")
        new, missing = render(text, numbers, count)
        name = path.relative_to(ROOT).as_posix()
        problems += [f"{name}: {m}" for m in missing]
        if new != text and fix:
            path.write_text(new, encoding="utf-8")
        elif new != text:
            problems.append(f"{name}: a number differs from tools/metrics/numbers.json or the count; "
                            "run python3 tools/page_numbers.py write")
    return problems


def all_page_problems(fix: bool = False) -> list[str]:
    """Every page against tools/metrics/numbers.json and the count; with `fix`, the pages are written."""
    numbers = json.loads(NUMBERS.read_text(encoding="utf-8"))
    return page_problems(pages(), numbers, compile_fail_count(), fix)


SIZE_LINE = r"(\d+)\s+(\d+)\s+(\d+)\s+\d+\s+[0-9a-f]+\s+\S*\b{}\s*$"


def parse_arm(log: str, elf: str = "slice.elf") -> dict:
    """Bytes of the ELF and of LVGL's heap, from what tools/arm-run.sh printed (also inside a CI log).
    The script runs the slice and then the plain C program, each printing its heap before its size
    line, so the heap is read between the size line of the ELF and the size line before it."""
    size = re.search(SIZE_LINE.format(re.escape(elf)), log, re.M)
    before = [m.end() for m in re.finditer(SIZE_LINE.format(r"\S+\.elf"), log, re.M)
              if size is not None and m.end() <= size.start()]
    heap = dict(HEAP.findall(log[before[-1] if before else 0:size.start()])) if size is not None else {}
    if size is None or set(heap) != {"screen", "task"}:
        raise ValueError(f"no size line of {elf} or no heap lines of the screen and the task in the log")
    text, data, bss = (int(n) for n in size.groups())
    return {"text": text, "data": data, "bss": bss, "heap_screen": int(heap["screen"]), "heap_task": int(heap["task"])}


def gh_json(*args: str):
    return json.loads(subprocess.run(["gh", *args], cwd=ROOT, check=True, capture_output=True, text=True).stdout)


def latest_arm_night() -> tuple[dict, str]:
    """The newest nightly run on main whose job `arm` passed, and that job's log. Most nights end in a
    failure of another job, so the run's own conclusion says nothing about the job."""
    runs = gh_json("run", "list", "--workflow", NIGHTLY, "--branch", "main", "--limit", "30",
                   "--json", "databaseId,headSha,createdAt,url")
    for run in runs:
        jobs = gh_json("run", "view", str(run["databaseId"]), "--json", "jobs")["jobs"]
        job = next((j for j in jobs if j["name"] == ARM_JOB and j["conclusion"] == "success"), None)
        if job is not None:
            # The API gives a finished job's log while the rest of its run still goes on; `gh run view --log`
            # waits for the whole run, and the mutation jobs keep a night open for hours.
            log = subprocess.run(["gh", "api", "--allow-escape-sequences",
                                  f"repos/{{owner}}/{{repo}}/actions/jobs/{job['databaseId']}/logs"],
                                 cwd=ROOT, check=True, capture_output=True, text=True).stdout
            return run, log
    raise SystemExit("no nightly run on main in the last 30 has a passing job `arm`")


def refresh(args) -> dict:
    if args.from_file:
        if not (args.date and args.commit and args.run):
            raise SystemExit("--from-file needs --date, --commit and --run: the pages say where a number comes from")
        source = {"date": args.date, "commit": args.commit[:7], "run": args.run}
        log = pathlib.Path(args.from_file).read_text(encoding="utf-8")
    else:
        run, log = latest_arm_night()
        source = {"date": run["createdAt"][:10], "commit": run["headSha"][:7], "run": run["url"]}
    numbers = json.loads(NUMBERS.read_text(encoding="utf-8"))
    numbers["arm_m4"][args.into] = source | parse_arm(log, args.elf)
    NUMBERS.write_text(json.dumps(numbers, indent=2) + "\n", encoding="utf-8")
    return numbers["arm_m4"][args.into]


def watch_image(history: str) -> dict:
    """The sizes of the watch's image from the newest night of the nightly history that has all of them,
    with the night they are of. `history` is one JSON document a line, the oldest first."""
    for line in reversed([line for line in history.splitlines() if line.strip()]):
        night = json.loads(line)
        sizes = {WATCH_SIZES[row["probe"]]: row["value"] for row in night["rows"] if row["probe"] in WATCH_SIZES}
        if len(sizes) == len(WATCH_SIZES):
            return {"date": night["date"], "commit": night["commit"][:7], "run": night["run"]} | sizes
    raise ValueError("no night of the history has the sizes of the watch's image: " + ", ".join(WATCH_SIZES))


def refresh_watch(args) -> dict:
    if args.history:
        history = pathlib.Path(args.history).read_text(encoding="utf-8")
    else:
        history = subprocess.run(["git", "show", METRICS_HISTORY], cwd=ROOT, check=True, capture_output=True,
                                 text=True).stdout
    numbers = json.loads(NUMBERS.read_text(encoding="utf-8"))
    numbers["watch"]["image"] = watch_image(history)
    NUMBERS.write_text(json.dumps(numbers, indent=2) + "\n", encoding="utf-8")
    return numbers["watch"]["image"]


REFRESH = {"refresh": refresh, "refresh-watch": refresh_watch}


def main(argv: list[str]) -> int:
    parser = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    parser.add_argument("command", choices=["check", "write", *REFRESH])
    parser.add_argument("--compile-fail", type=int, help="the count of compile-fail tests that CMake registered")
    parser.add_argument("--from-file")
    parser.add_argument("--date")
    parser.add_argument("--commit")
    parser.add_argument("--run")
    parser.add_argument("--into", default="cppreflectui", help="the program under arm_m4 (cppreflectui or c_baseline)")
    parser.add_argument("--elf", default="slice.elf", help="the file name in the size line")
    parser.add_argument("--history", help="a copy of history.jsonl of the branch metrics, for refresh-watch")
    args = parser.parse_args(argv)
    if args.command in REFRESH:
        print(json.dumps(REFRESH[args.command](args)))
    count = compile_fail_count()
    problems = []
    if args.compile_fail is not None and args.compile_fail != count:
        problems.append(f"CMake registered {args.compile_fail} compile-fail tests, and the parser of "
                        f"tests/CMakeLists.txt (tools/rules.py) finds {count}: teach the parser the new form")
    problems += all_page_problems(fix=args.command != "check")
    for p in problems:
        print(p)
    print(f"{count} compile-fail tests, shown as more than {more_than(count)}; {len(problems)} problems")
    return 1 if problems else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))

#!/usr/bin/env python3
"""Keeps a program's manual to what its scenarios did when they last passed.

  manual.py new   <page.md> --features <features.json> --title <title>
  manual.py sync  <page.md> --features <features.json> --run <run.json> --screenshots <directory>
  manual.py check <page.md> --features <features.json> [--run <run.json> --screenshots <directory>]
  manual.py html  <page.md> --out <file.html>
  manual.py sheet <page.md> --out <file.png>

The manual is a Markdown page that a person or an agent writes. Two kinds of block in it are written by
`sync`, and everything else is the writer's:

  <!-- feature: launcher -->           what the feature gives its user, as features.json tells it
  <!-- /feature -->
  <!-- steps: launcher_pull 2-4 -->    the steps 2 to 4 of the scenario, each with the screen it left;
  <!-- /steps -->                      without a range, every step

A feature block begins a chapter, and the steps after it are of scenarios that verify a case of that
feature. Each feature has one chapter, or says why it has none (crui::no_chapter, docs/manual.md).

`sync` takes the steps and their pictures from a run document that tools/scenario_report.py --json wrote
with --screenshots, and only from scenarios that passed: a step that no longer works has no place in a
manual. The pictures go beside the page, into pictures/. `check` ends with 1 and says each problem when the
page is not what `sync` would write; without --run it checks the chapters and what the features tell.
`new` writes a page with a chapter for each feature. `html` needs pandoc. `sheet` writes the screens of the
page as pictures, a row of the page as a row of a sheet, for a reader that reads pictures and opens no page:
it says which line of the page each row is (tools/manual_sheet.py).
"""
import argparse
import base64
import dataclasses
import html
import json
import pathlib
import re
import shutil
import subprocess
import sys
import tempfile
import zlib

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import manual_sheet  # noqa: E402
import scenario_report as report  # noqa: E402  the pictures of a run are read as that tool writes them

FEATURES_FORMAT = "cppreflectui.features"
RUN_FORMAT = "cppreflectui.run"
VERSION = 1
PASSED = "passed"

FEATURE = "feature"
STEPS = "steps"
NAME = r"[A-Za-z0-9_]+"
FEATURE_OPENS = re.compile(rf"<!-- feature: ({NAME}) -->")
STEPS_OPEN = re.compile(rf"<!-- steps: ({NAME})(?: ([0-9]+)(?:-([0-9]+))?)? -->")
CLOSES = re.compile(r"<!-- /(feature|steps) -->")
A_MARK = re.compile(r"<!-- /?(feature|steps)\b")  # a line that means to be a mark, well formed or not
# A picture's file as scenario_report.py names it. A run document is a file from outside, and what it names
# becomes a path: anything else is refused.
PICTURE_FILE = re.compile(rf"{NAME}-[0-9]+\.png")
PICTURES = "pictures"  # the directory beside the page
STEPS_IN_A_ROW = 4  # a row of four screens of a small display is as wide as a page of text
AS_BEFORE = "*the screen as before*"
SCREEN_WIDTH = 176  # pixels of a screen in a row of four on a page that shows Markdown, as GitHub does

# The look of the HTML page. A table of steps is a row of screens, each as wide as --screen.
# The page loads nothing and runs nothing: its pictures are data inside it.
POLICY = "default-src 'none'; img-src data:; style-src 'unsafe-inline'"
STYLE = f'''<meta http-equiv="Content-Security-Policy" content="{POLICY}">''' + """<style>
:root { --page: 60rem; --gap: 1rem; --screen: 11rem; --ink: #1b1b1f; --paper: #ffffff; --line: #d9d9e0; }
body { max-width: var(--page); margin: 0 auto; padding: var(--gap); font: 1rem/1.5 system-ui, sans-serif;
       color: var(--ink); background: var(--paper); }
table { border-collapse: collapse; margin: var(--gap) 0; }
th, td { width: var(--screen); padding: calc(var(--gap) / 2); vertical-align: top; text-align: center;
         font-weight: normal; border: 0; }
td img { width: 100%; height: auto; }
h2 { margin-top: calc(var(--gap) * 3); padding-top: var(--gap); border-top: 1px solid var(--line); }
</style>
"""


def fail(message):
    sys.exit(f"manual.py: {message}")


def document(path, form):
    """The JSON document of `path`, which must have the format `form`."""
    try:
        read = json.loads(pathlib.Path(path).read_text(encoding="utf-8"))
    except (OSError, ValueError) as error:
        fail(f"{path} cannot be read: {error}")
    if not isinstance(read, dict) or read.get("format") != form or read.get("version") != VERSION:
        fail(f"{path} is no document of the format {form}, version {VERSION}")
    return read


@dataclasses.dataclass
class Block:
    """A block of a page that `sync` writes: its marks are the lines `opens` and `closes`."""
    kind: str
    name: str
    opens: int
    first: int | None = None  # the steps a block of steps shows; None for every step
    last: int | None = None
    closes: int = -1

    @property
    def where(self):
        return f"line {self.opens + 1}"


def ends_of(first, last):
    """The first and the last step a mark names: both for a range, one number for that step alone, none for all."""
    return (int(first), int(last or first)) if first else ()


class Marks:
    """Reads the marks of a page line by line: the blocks in their order, and what is wrong with the marks."""

    def __init__(self):
        self.blocks, self.problems, self.open = [], [], None

    def begins(self, block):
        if self.open:
            self.problems.append(f"{self.open.where}: the block of {self.open.name} is not closed")
        self.open = block
        self.blocks.append(block)

    def ends(self, at, kind):
        if self.open is None or self.open.kind != kind:
            self.problems.append(f"line {at + 1}: <!-- /{kind} --> closes no block of that kind")
            return
        self.open.closes = at
        self.open = None

    def takes(self, at, line):
        feature, steps, closes = FEATURE_OPENS.fullmatch(line), STEPS_OPEN.fullmatch(line), CLOSES.fullmatch(line)
        if feature:
            self.begins(Block(FEATURE, feature[1], at))
        elif steps:
            self.begins(Block(STEPS, steps[1], at, *ends_of(steps[2], steps[3])))
        elif closes:
            self.ends(at, closes[1])
        elif A_MARK.match(line):
            self.problems.append(f"line {at + 1}: a mark is <!-- feature: name -->, <!-- steps: name --> or "
                                 "<!-- steps: name 2-4 --> (or one step, <!-- steps: name 2 -->), and <!-- /feature --> or "
                                 "<!-- /steps --> closes it")


def blocks_of(lines):
    """The closed blocks of a page in their order, and the problems of its marks."""
    marks = Marks()
    for at, line in enumerate(lines):
        marks.takes(at, line.strip())
    if marks.open:
        marks.problems.append(f"{marks.open.where}: the block of {marks.open.name} is not closed")
    return [block for block in marks.blocks if block.closes >= 0], marks.problems


def feature_of(case):
    """The feature of a case's id, which is <feature>.<case>."""
    return case.partition(".")[0]


class Chapters:
    """Walks the blocks of a page and says what stands in a wrong place."""

    def __init__(self, features):
        self.features = {feature["id"]: feature for feature in features["features"]}
        self.verified = {scenario["name"]: {feature_of(case) for case in scenario["verifies"]}
                         for scenario in features["scenarios"]}
        self.told, self.with_steps, self.now, self.problems = [], set(), None, []

    def a_feature(self, block):
        feature = self.features.get(block.name)
        if feature is None:
            return self.problems.append(f"{block.where}: features.json has no feature {block.name}")
        if "no_chapter" in feature:
            self.problems.append(f"{block.where}: the feature {block.name} says that it has no chapter "
                                 f"({feature['no_chapter']}): take the reason away in the code, or the chapter here")
        if block.name in self.told:
            self.problems.append(f"{block.where}: the feature {block.name} has a chapter already")
        self.told.append(block.name)
        self.now = block.name

    def some_steps(self, block):
        if block.name not in self.verified:
            return self.problems.append(f"{block.where}: features.json has no scenario {block.name}")
        if self.now is None:
            return self.problems.append(f"{block.where}: the steps of {block.name} stand before the first chapter")
        if self.now not in self.verified[block.name]:
            return self.problems.append(f"{block.where}: the steps of {block.name} stand in the chapter of "
                                        f"{self.now}, and the scenario verifies no case of that feature")
        self.with_steps.add(self.now)

    def left_out(self):
        """What the page lacks: a chapter for a feature, and steps for a chapter."""
        owed = [name for name, feature in self.features.items() if "no_chapter" not in feature]
        return ([f"the feature {name} has no chapter: add <!-- feature: {name} -->, or say in the code why it has "
                 "none (.chapter = crui::no_chapter<\"why\">)" for name in owed if name not in self.told] +
                [f"the chapter of {name} shows no steps: add <!-- steps: a scenario of it -->"
                 for name in self.told if name in owed and name not in self.with_steps])


def placed(blocks, features):
    """The problems of where the blocks stand, given the features and scenarios of the program."""
    chapters = Chapters(features)
    for block in blocks:
        if block.kind == FEATURE:
            chapters.a_feature(block)
        else:
            chapters.some_steps(block)
    return chapters.problems + chapters.left_out()


@dataclasses.dataclass
class Step:
    """A step as the manual shows it: its number in the block, its sentence and the file of its picture."""
    number: int
    says: str
    file: str = ""  # empty when the screen stayed as the step before left it


def picture_of(step):
    """The file of the picture a step of a run document left, or "" when it left none. A file that is not
    named as scenario_report.py names one is refused."""
    files = [seen.get("file", "") for seen in step["seen"] if seen["kind"] == "screen" and seen.get("why") == "step"]
    if not files:
        return ""
    if not PICTURE_FILE.fullmatch(files[-1]):
        raise ValueError(f"the run kept no picture of the step \"{step['says']}\": write the run with --screenshots")
    return files[-1]


def steps_of(block, scenario):
    """The steps a block shows, from the scenario's entry of a run document. Raises ValueError with the reason
    when the scenario cannot be told: it did not pass, the block names steps it has not, or a picture is lost."""
    if scenario is None:
        raise ValueError(f"the run holds no scenario {block.name}")
    if scenario["verdict"] != PASSED:
        raise ValueError(f"the scenario {block.name} did not pass in the run ({scenario['verdict']}): a manual "
                         "tells only what works")
    steps = scenario.get("steps", [])
    first, last = (1, len(steps)) if block.first is None else (block.first, block.last)
    if not 1 <= first <= last <= len(steps):
        raise ValueError(f"the scenario {block.name} has the steps 1 to {len(steps)}, and the block names "
                         f"{first}-{last}")
    return [Step(number, step["says"], picture_of(step))
            for number, step in enumerate(steps[first - 1:last], start=1)]


def as_text(text):
    """A sentence of the program as one line of a page: it stays text, whatever it holds. A sentence comes
    from features.json or a run document, and a page of Markdown takes HTML and its own marks where they
    stand."""
    line = re.sub(r"([\\`*_\[\]!|~])", r"\\\1", html.escape(" ".join(text.split()), quote=False))
    return re.sub(r"^(#|\+|-|&gt;|[0-9]+(?=[.)]))", r"\\\1", line)


def in_a_cell(text):
    """A sentence as the text of a table's cell."""
    return as_text(text)


def shown(step):
    if not step.file:
        return AS_BEFORE
    says = html.escape(" ".join(f"The screen after step {step.number}: {step.says}".split())).replace("|", "&#124;")
    return f'<img src="{PICTURES}/{step.file}" width="{SCREEN_WIDTH}" alt="{says}">'


def step_lines(steps):
    """The steps as tables of at most STEPS_IN_A_ROW: what to do in the first row, the screen it leaves under it."""
    lines = []
    for at in range(0, len(steps), STEPS_IN_A_ROW):
        row = steps[at:at + STEPS_IN_A_ROW]
        lines += [""] if lines else []
        lines += ["| " + " | ".join(f"{step.number}. {in_a_cell(step.says)}" for step in row) + " |",
                  "|" + ":-:|" * len(row),
                  "| " + " | ".join(shown(step) for step in row) + " |"]
    return lines


@dataclasses.dataclass
class Written:
    """What `sync` would write: the lines of each block that can be told, the pictures they name, and why a
    block cannot be told."""
    lines: dict  # the index of a block -> its lines
    pictures: set
    problems: list


def tell_steps(out, index, block, scenarios):
    """Adds the lines and pictures of a block of steps to `out`, or the reason why it cannot be told."""
    try:
        steps = steps_of(block, scenarios.get(block.name))
    except ValueError as error:
        out.problems.append(f"{block.where}: {error}")
        return
    out.lines[index] = step_lines(steps)
    out.pictures |= {step.file for step in steps if step.file}


def by(key, rows):
    return {row[key]: row for row in rows}


def none_ran(blocks, run):
    """Whether the page shows scenarios and the run holds not one of them: the scenarios did not run, which is
    one thing to say and not one for each block and picture."""
    shown_ones = {block.name for block in blocks if block.kind == STEPS}
    return bool(shown_ones) and not shown_ones & {scenario["name"] for scenario in run["scenarios"]}


def written(blocks, features, run):
    """The content of each block. Without a run only the features are told."""
    told = by("id", features["features"])
    scenarios = by("name", run["scenarios"]) if run else {}
    out = Written({}, set(), [])
    for index, block in enumerate(blocks):
        if block.kind == STEPS:
            if run is not None:
                tell_steps(out, index, block, scenarios)
        elif block.name in told:
            out.lines[index] = [as_text(told[block.name]["tells"])]
    return out


def stale(lines, blocks, content):
    """The blocks of the page whose lines are not their content."""
    return [f"{block.where}: the block of {block.name} is not what `manual.py sync` writes: write it again"
            for index, block in enumerate(blocks)
            if index in content and lines[block.opens + 1:block.closes] != content[index]]


def rewritten(lines, blocks, content):
    """The page with each block's lines replaced by its content."""
    out, at = [], 0
    for index, block in enumerate(blocks):
        if index not in content:
            continue
        out += lines[at:block.opens + 1] + content[index]
        at = block.closes
    return out + lines[at:]


def picture_data(file):
    """What a PNG file shows, whatever compressed it: its chunks with the picture data unpacked."""
    chunks = list(report.png_chunks(file))
    return ([chunk for chunk in chunks if chunk[0] != report.PNG_DATA],
            zlib.decompress(b"".join(data for kind, data in chunks if kind == report.PNG_DATA)))


def same_picture(one, other):
    try:
        return picture_data(one) == picture_data(other)
    except (ValueError, zlib.error):
        return False


def kept_pictures(folder):
    """The files of pictures/ that this tool may have written."""
    if not folder.is_dir():
        return set()
    return {path.name for path in folder.glob("*.png") if PICTURE_FILE.fullmatch(path.name)}


def picture_problems(folder, screenshots, pictures):
    """The pictures of the page that are not the run's, and the files no block shows."""
    problems = []
    for file in sorted(pictures):
        ours, theirs = folder / file, pathlib.Path(screenshots) / file
        if not theirs.is_file():
            problems.append(f"the run's picture {file} is not in {screenshots}")
        elif not ours.is_file() or not same_picture(ours.read_bytes(), theirs.read_bytes()):
            problems.append(f"{PICTURES}/{file} is not the picture of the run: write it again with `manual.py sync`")
    return problems + [f"{PICTURES}/{file} is shown by no block: `manual.py sync` removes it"
                       for file in sorted(kept_pictures(folder) - pictures)]


def write_pictures(folder, screenshots, pictures):
    """Puts the run's pictures beside the page, in fewer bytes, and removes those no block shows. A picture
    that shows the same is left as it is, so that another zlib changes no file."""
    folder.mkdir(exist_ok=True)
    for file in sorted(pictures):
        new = (pathlib.Path(screenshots) / file).read_bytes()
        ours = folder / file
        if not ours.is_file() or not same_picture(ours.read_bytes(), new):
            ours.write_bytes(report.smaller(new))
    for file in kept_pictures(folder) - pictures:
        (folder / file).unlink()


def skeleton(features, title):
    """A page with a chapter for each feature that has one, each with its first scenario's steps."""
    lines = [f"# {title}", ""]
    for feature in features["features"]:
        if "no_chapter" in feature:
            continue
        lines += [f"## {as_text(feature['title'])}", "", f"<!-- feature: {feature['id']} -->", as_text(feature["tells"]),
                  "<!-- /feature -->", ""]
        first = next((scenario["name"] for scenario in features["scenarios"]
                      if feature["id"] in {feature_of(case) for case in scenario["verifies"]}), None)
        lines += [f"<!-- steps: {first} -->", "<!-- /steps -->", ""] if first else []
    return lines


def new_page(args, features):
    page = pathlib.Path(args.page)
    if page.exists():
        fail(f"{page} is there already: `new` writes over nothing")
    if not args.title:
        fail("new needs --title, the heading of the manual")
    page.write_text("\n".join(skeleton(features, args.title)), encoding="utf-8")
    print(f"{page}: a chapter for each feature. Write the prose, choose the scenarios and their steps, then sync.")
    return 0


def title_of(lines):
    return next((line[2:].strip() for line in lines if line.startswith("# ")), "Manual")


def with_pictures_inside(page_html, folder):
    """The HTML with each picture of `folder` that it shows as data in the page. Nothing else is read: a
    page may name any file, and the HTML file is given away."""
    def inside(match):
        file = folder / match.group(1)
        if not file.is_file():
            return match.group(0)
        return f'src="data:image/png;base64,{base64.b64encode(file.read_bytes()).decode("ascii")}"'
    return re.sub(rf'src="{PICTURES}/({PICTURE_FILE.pattern})"', inside, page_html)


def html_page(args):
    """One HTML file of the page with its pictures inside. pandoc makes the HTML and reads no file the page
    names; the pictures beside the page are put in here."""
    if not args.out:
        fail("html needs --out, the file to write")
    if shutil.which("pandoc") is None:
        fail("`html` needs pandoc (https://pandoc.org)")
    page = pathlib.Path(args.page)
    with tempfile.TemporaryDirectory() as folder:
        style, made = pathlib.Path(folder) / "style.html", pathlib.Path(folder) / "page.html"
        style.write_text(STYLE, encoding="utf-8")
        ran = subprocess.run(["pandoc", "--from", "gfm", "--to", "html5", "--standalone",
                              "--include-in-header", str(style),
                              "--metadata", f"pagetitle={title_of(page.read_text(encoding='utf-8').splitlines())}",
                              "--output", str(made), "--", str(page)], check=False)
        if ran.returncode:
            return ran.returncode
        told = with_pictures_inside(made.read_text(encoding="utf-8"), page.parent / PICTURES)
    pathlib.Path(args.out).write_text(told, encoding="utf-8")
    return 0


def sheet_page(args):
    """The screens of the page as sheets of pictures, and a line for each row of them."""
    if not args.out:
        fail("sheet needs --out, the picture to write")
    page = pathlib.Path(args.page)
    shown = re.compile(rf"{PICTURES}/({PICTURE_FILE.pattern})")
    try:
        problems = manual_sheet.written(page, page.parent / PICTURES, args.out, shown, print)
    except OSError as error:
        fail(f"{args.page} cannot be read: {error}")
    return judged(problems, args.page)


def judged(problems, page):
    """Says the problems of a page and gives the status of the run."""
    for problem in problems:
        sys.stderr.write(f"{page}: {problem}\n")
    return 1 if problems else 0


def checked(args, lines, blocks, told, problems):
    folder = pathlib.Path(args.page).parent / PICTURES
    problems = problems + told.problems + stale(lines, blocks, told.lines)
    if args.run:
        problems += picture_problems(folder, args.screenshots, told.pictures)
    return judged(problems, args.page)


def synced(args, lines, blocks, told, problems):
    """Writes the blocks and the pictures, or nothing when the page or the run has a problem."""
    lost = [f"the run's picture {file} is not in {args.screenshots}" for file in sorted(told.pictures)
            if not (pathlib.Path(args.screenshots) / file).is_file()]
    if problems or told.problems or lost:
        return judged(problems + told.problems + lost, args.page)
    page = pathlib.Path(args.page)
    page.write_text("\n".join(rewritten(lines, blocks, told.lines)) + "\n", encoding="utf-8")
    write_pictures(page.parent / PICTURES, args.screenshots, told.pictures)
    return 0


# The commands that read the page alone, with no list of features.
ALONE = {"html": html_page, "sheet": sheet_page}


def arguments(given):
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("command", choices=("new", "sync", "check", "html", "sheet"))
    parser.add_argument("page", help="the manual, a Markdown file")
    parser.add_argument("--features", help="the document crui::features_json printed")
    parser.add_argument("--run", help="the run document of the scenarios, written with --screenshots")
    parser.add_argument("--screenshots", help="the directory of the pictures of that run")
    parser.add_argument("--title", help="with new: the heading of the manual")
    parser.add_argument("--out", help="with html and sheet: the file to write")
    args = parser.parse_args(given)
    if args.command not in ("html", "sheet") and not args.features:
        parser.error(f"{args.command} needs --features")
    if args.command == "sync" and not args.run:
        parser.error("sync needs --run and --screenshots")
    if bool(args.run) != bool(args.screenshots):
        parser.error("--run and --screenshots go together: the steps name the pictures")
    return args


def main(given=None):
    args = arguments(given)
    if args.command in ALONE:
        return ALONE[args.command](args)
    features = document(args.features, FEATURES_FORMAT)
    if args.command == "new":
        return new_page(args, features)
    try:
        lines = pathlib.Path(args.page).read_text(encoding="utf-8").splitlines()
    except OSError as error:
        fail(f"{args.page} cannot be read: {error}")
    blocks, problems = blocks_of(lines)
    problems += placed(blocks, features)
    run = document(args.run, RUN_FORMAT) if args.run else None
    if run is not None and none_ran(blocks, run):
        fail(f"{args.run} holds none of the scenarios {args.page} shows: run the scenarios and write their "
             "report first, then this again")
    told = written(blocks, features, run)
    return (synced if args.command == "sync" else checked)(args, lines, blocks, told, problems)


if __name__ == "__main__":
    sys.exit(main())

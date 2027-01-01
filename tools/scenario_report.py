#!/usr/bin/env python3
"""Makes a Markdown report of what scenarios said.

A scenario (include/crui/scenario.hpp) says one line for each step, expectation,
number and result. This tool reads those lines from files or from its input,
among any other lines of a console, and writes the report: a table of the
scenarios, then each scenario's steps with what held and what did not.

    SCENARIO <title>           STEP <number> <sentence>
    PASS <sentence>            FAIL <sentence>
    MEASURE <name> <value> <unit>
    RESULT <title> <passed> passed <failed> failed

    RUN <commit> <place>       said once by the runner; a "+" after the commit
                               means that the tree had changed files
    WAY <words>                said once by the runner when the run is not the
                               plain one, such as "frame 30 ms"
    JOURNEY <name>             after SCENARIO: the scenario's name
    SKIPPED <reason>           in place of steps: the scenario was not run here

The first RUN and the first WAY of the lines read hold for all of them.

    scenario_report.py run.txt > report.md
    ./watch_scenarios | scenario_report.py --check
    scenario_report.py --check --log run.log --run ./watch_scenarios a_name
    scenario_report.py --html report.html run.log
    scenario_report.py --json run.json --commit 6f9b21d8+ --place desk run.log
    scenario_report.py --json evidence.json --without-steps run.log
    scenario_report.py --junit junit.xml run.log

    scenario_report.py --check --port /dev/cu.usbmodem101 --restart --until start
    scenario_report.py --check --port /dev/cu.usbmodem101 --restart --send g --seconds 300 --until "the journeys"

--run runs a program and reads what it prints; it must stand last. --log keeps
those lines in a file.

--port reads a device's console (it needs pyserial) for --seconds, or until the
scenario named by --until said its result. Only the lines of scenarios are taken
from it: nothing else a console says is printed or kept. --restart restarts the
device first, by the RTS line as the boards of Espressif take it, so that what
the program says as it starts is read from its first line. --send sends the
device a line first, --after seconds after the port was opened (15 unless
given): a test build waits for such a line before it runs its scenarios. --html writes the report also as one HTML page that needs
nothing else.

--json writes the run as a document that other tools read, in the form of
docs/reference/run.schema.json; --without-steps leaves the steps out of it.
--commit, --place and --way say what the lines of the run do not: a RUN or WAY
line beats the option. With neither, the commit is empty and the place "desk".
--junit writes the run as JUnit XML: one test suite named by the place, one test
case for each scenario.

--check makes the exit status 1 when an expectation failed, when a scenario did
not say its result (also the one of --until), when no scenario was found, when a scenario expected
nothing and was not skipped, or when the program of --run
ended with another status than 0.
"""

import argparse
import base64
import hashlib
import html
import json
import os
import re
import subprocess
import sys
import time
import struct
import xml.etree.ElementTree as ET
import zlib

import board_screen
from dataclasses import dataclass, field
from datetime import datetime, timezone

SCHEMA = "https://raw.githubusercontent.com/CppReflectUI/CppReflectUI/main/docs/reference/run.schema.json"
FORMAT = "cppreflectui.run"
VERSION = 1
DESK = "desk"  # where a run that says no place happened
UTC_FORM = "%Y-%m-%dT%H:%M:%SZ"
# A measured line: a name of any words, a whole number, and the unit after it.
MEASURED = re.compile(r"(.*\S)\s+(-?\d+)(?:\s+(\D+))?")

# What XML 1.0 cannot hold, such as the escape of a console's colour.
NOT_XML = re.compile("[^\t\n\r\x20-\ud7ff\ue000-\ufffd\U00010000-\U0010ffff]")
XML_HEAD = '<?xml version="1.0" encoding="utf-8"?>\n'

HELD = "PASS"
EMPTY = "nothing expected"
BROKEN = "FAIL"
SHOWN = "SCREEN"
KEYWORDS = ("SCENARIO", "STEP", HELD, BROKEN, "MEASURE", "RESULT", "RUN", "WAY", "JOURNEY", "SKIPPED", SHOWN)
# A keyword as a whole word: at the start of a line or after white space, with a space after it.
SAID = re.compile(rf"(?<!\S)({'|'.join(KEYWORDS)}) ")

# A device's console.
BAUD = 115200
READ_S = 0.2  # the longest wait for one line, so that the end of --seconds is noticed
START_S = 15  # a board starts its parts and its console before it reads a line
RESTART_S = 0.1  # how long the RTS line is held to restart the chip
BEGINS_S = 20  # a device that listens begins a scenario within a second of its line: this tells one that does not
STARTS = 2  # how often a device that spoke and began nothing is started for one scenario
LISTEN_S = 30.0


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
    journey: str = ""  # the name of the JOURNEY line
    skipped: str | None = None  # why it was not run
    seconds: tuple | None = None  # when it began and ended, in seconds since the tool began reading a console
    clip: str = ""
    film: str = ""  # a film of the device during the scenario, a file beside the page  # the file of the scenario as a moving picture, when the run kept its frames

    @property
    def verdict(self):
        if not self.ended:
            return "did not end"
        if self.failed:
            return "failed"
        if self.skipped is not None:
            return "skipped"
        return "passed" if self.passed else EMPTY

    @property
    def label(self):
        """The title, with the name when there is one."""
        return f"{self.name} ({self.journey})" if self.journey else self.name

    @property
    def result(self):
        """The verdict, with the reason of a skipped one."""
        return f"skipped: {self.skipped}" if self.verdict == "skipped" else self.verdict

    @property
    def counts(self):
        """What held and what did not, as the tables show it."""
        return ("-", "-") if self.verdict == "skipped" else (self.passed, self.failed)

    def last_step(self):
        if not self.steps:
            self.steps.append(Step("Before the first step"))
        return self.steps[-1]


def keyword_of(line):
    """The keyword of a scenario's line and the rest of it, from a console line
    that may carry a prefix such as a log tag. The keyword that stands first wins."""
    found = SAID.search(line)
    if not found:
        return None, ""
    return found[1], line[found.end():].strip()


def without_prefix(line):
    """A scenario's line from its keyword on."""
    return line[SAID.search(line).start():]


def take_step(scenario, _, rest):
    number, _, sentence = rest.partition(" ")
    scenario.steps.append(Step(sentence if number.isdigit() else rest))


def take_expectation(scenario, keyword, rest):
    scenario.last_step().seen.append((keyword, rest))
    if keyword == HELD:
        scenario.passed += 1
    else:
        scenario.failed += 1


def take_measure(scenario, keyword, rest):
    scenario.last_step().seen.append((keyword, rest))


def take_screen(scenario, keyword, rest):
    scenario.last_step().seen.append((keyword, rest))


def take_result(scenario, _keyword, _rest):
    scenario.ended = True


def take_journey(scenario, _, rest):
    scenario.journey = rest


def take_skipped(scenario, _, rest):
    scenario.skipped = rest


OF_SCENARIO = {"STEP": take_step, HELD: take_expectation, BROKEN: take_expectation, "MEASURE": take_measure,
               "RESULT": take_result, "JOURNEY": take_journey, "SKIPPED": take_skipped, SHOWN: take_screen}


@dataclass
class Run:
    scenarios: list = field(default_factory=list)
    commit: str = ""
    place: str = ""
    way: str = ""


def take_run(run, rest):
    words = rest.split()
    if len(words) == len(("commit", "place")) and not run.commit:
        run.commit, run.place = words


def take_way(run, rest):
    run.way = run.way or rest


OF_RUN = {"RUN": take_run, "WAY": take_way}


def take(run, keyword, rest):
    if keyword == "SCENARIO":
        run.scenarios.append(Scenario(rest))
    elif keyword in OF_RUN:
        OF_RUN[keyword](run, rest)
    elif keyword and run.scenarios:
        OF_SCENARIO[keyword](run.scenarios[-1], keyword, rest)


def read_run(lines):
    """What the lines say: the run and its scenarios, in the order they started."""
    run = Run()
    for line in lines:
        take(run, *keyword_of(line))
    return run


def read(lines):
    """The scenarios of a run, in the order they started."""
    return read_run(lines).scenarios


MARK = {HELD: "held", BROKEN: "**did not hold**", "MEASURE": "measured", SHOWN: "picture"}


# Why a picture was taken, as a report says it.
TAKEN = {"step": "the screen as the step left it", "failure": "the screen where it did not hold"}


@dataclass
class Picture:
    """A picture a scenario took: its number in the scenario, why, and its file when the run kept it."""
    number: int
    why: str
    file: str = ""  # <name>-<number>.png, empty when the scenario has no name
    path: str = ""  # where the file is, empty when it is not there

    @property
    def caption(self):
        return TAKEN.get(self.why, "the screen")

    def bytes(self):
        with open(self.path, "rb") as file:
            return file.read()


# A scenario's name as a part of a file name: an identifier. The name comes from a console, so anything
# else, such as a path, names no file.
NAME = re.compile(r"[A-Za-z0-9_]+")
# A picture's number as the scenario says it. Not str.isdigit: that takes digits int() refuses, such as a
# superscript in a garbled line of a console.
NUMBER = re.compile(r"[0-9]+")


def picture_of(scenario, text, pictures):
    """The picture a SCREEN line names. Its file is looked for in the directory `pictures`, and only there."""
    number, _, why = text.partition(" ")
    counted = NUMBER.fullmatch(number)
    file = f"{scenario.journey}-{number}.png" if NAME.fullmatch(scenario.journey) and counted else ""
    path = os.path.join(pictures, file) if pictures and file else ""
    return Picture(int(number) if counted else 0, why, file, path if os.path.isfile(path) else "")


def lost_pictures(scenarios, pictures):
    """The pictures the scenarios said they took and the directory `pictures` does not hold, each as a line."""
    return [f"{scenario.journey or scenario.title}, picture {picture.number} is not in {pictures}\n"
            for scenario in scenarios for step in scenario.steps for kind, text in step.seen if kind == SHOWN
            for picture in [picture_of(scenario, text, pictures)] if not picture.path]


def seen_line(scenario, kind, text, pictures):
    """One thing a step saw, as a line of Markdown."""
    if kind != SHOWN:
        return f"   - {MARK[kind]}: {text}"
    picture = picture_of(scenario, text, pictures)
    if not picture.path:
        return f"   - {picture.caption}: picture {picture.number}, not kept"
    return f"   - {picture.caption}: ![picture {picture.number}]({picture.path})"


def write_scenario(scenario, pictures=None):
    out = [f"## {scenario.label}: {scenario.result}", ""]
    if scenario.clip:
        out += [f"[The whole scenario as it moved]({scenario.clip})", ""]
    if scenario.film:
        out += [f"[The device, filmed]({scenario.film})", ""]
    for number, step in enumerate(scenario.steps, 1):
        out.append(f"{number}. {step.sentence}")
        out += [seen_line(scenario, kind, text, pictures) for kind, text in step.seen]
    out.append("")
    return out


def write(scenarios, pictures=None):
    """The report as Markdown text. A picture is a link to its file in the directory `pictures`."""
    out = ["# Scenarios", ""]
    if not scenarios:
        return "\n".join(out + ["No scenario said anything.", ""])
    out += ["| Scenario | Result | Held | Did not hold |", "|---|---|---|---|"]
    for s in scenarios:
        held, failed = s.counts
        out.append(f"| {s.label} | {s.result} | {held} | {failed} |")
    out.append("")
    for s in scenarios:
        out += write_scenario(s, pictures)
    return "\n".join(out)


PAGE_STYLE = """body{font:15px/1.5 system-ui,sans-serif;max-width:60em;margin:2em auto;padding:0 1em}
table{border-collapse:collapse}td,th{border:1px solid #ccc;padding:.2em .8em;text-align:left}
.FAIL,.failed,.did,.nothing{color:#b00020;font-weight:600}.PASS,.passed{color:#1b6e2e}.MEASURE,.skipped{color:#555}
li.SCREEN{list-style:none;margin:.4em 0}figure{margin:0;display:inline-block}figcaption{color:#555;font-size:13px}
figure img{width:15em;height:auto;display:block;background:#000;border:1px solid #ccc}
figure.failure img{border:3px solid #b00020}figure.clip,figure.film{display:block;margin:.6em 0}figure.film video{max-width:100%;border:1px solid #ccc}"""


PNG_SIGNATURE = b"\x89PNG\r\n\x1a\n"
PNG_DATA = b"IDAT"
PNG_END = b"IEND"
CHUNK_HEAD = 8  # a chunk's length and its type, four bytes each
CHUNK_CHECK = 4  # the CRC after a chunk's bytes
SMALLEST = 9  # zlib's level that takes the longest and leaves the least


def png_chunks(file):
    """The chunks of a PNG file as (type, bytes). Raises ValueError for a file that is cut."""
    at = len(PNG_SIGNATURE)
    while at < len(file):
        if at + CHUNK_HEAD > len(file):
            raise ValueError("a chunk is cut")
        (size,), kind = struct.unpack(">I", file[at:at + 4]), file[at + 4:at + CHUNK_HEAD]
        end = at + CHUNK_HEAD + size
        if end + CHUNK_CHECK > len(file):
            raise ValueError("a chunk is cut")
        yield kind, file[at + CHUNK_HEAD:end]
        at = end + CHUNK_CHECK


def png_chunk(kind, data):
    return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data))


def packed(chunks):
    """The chunks with their picture data as one chunk, compressed as far as zlib goes."""
    data = zlib.compress(zlib.decompress(b"".join(d for kind, d in chunks if kind == PNG_DATA)), SMALLEST)
    kept = [(kind, d) for kind, d in chunks if kind not in (PNG_DATA, PNG_END)]
    return PNG_SIGNATURE + b"".join(png_chunk(*c) for c in [*kept, (PNG_DATA, data), (PNG_END, b"")])


def smaller(file):
    """The same picture in fewer bytes, for a page that holds many: a device and a program in a hurry write a
    PNG that is hardly compressed. A file that is no PNG, or would not shrink, is returned as it is."""
    if not file.startswith(PNG_SIGNATURE):
        return file
    try:
        again = packed(list(png_chunks(file)))
    except (ValueError, zlib.error):
        return file
    return again if len(again) < len(file) else file


PNG_HEAD = b"IHDR"
MOVING = b"acTL"  # the three chunks of a moving PNG (APNG): how many frames, a frame's place and time, its data
FRAME = b"fcTL"
FRAME_DATA = b"fdAT"
LOOK_MS = 10  # the step of a scenario's clock on a host, as the watch's runner has it
END_MS = 1000  # how long the last frame stands
FOR_EVER = 0  # how often a moving PNG plays: 0 is without end
LONGEST_MS = 65535  # a frame's time is 16 bits of milliseconds
A_SECOND_MS = 1000
FRAME_FILE = re.compile(r"-frame-([0-9]+)\.png")


def frame_files(scenario, frames):
    """The frames a run kept of a scenario, in the order they were drawn: (the look's number, the path)."""
    if not frames or not NAME.fullmatch(scenario.journey) or not os.path.isdir(frames):
        return []
    found = []
    for file in os.listdir(frames):
        number = FRAME_FILE.fullmatch(file[len(scenario.journey):]) if file.startswith(scenario.journey) else None
        if number:
            found.append((int(number.group(1)), os.path.join(frames, file)))
    return sorted(found)


def frame_of(file):
    """A frame's head and its picture data, compressed as far as zlib goes."""
    chunks = list(png_chunks(file))
    head = next(d for kind, d in chunks if kind == PNG_HEAD)
    return head, zlib.compress(zlib.decompress(b"".join(d for kind, d in chunks if kind == PNG_DATA)), SMALLEST)


def stills(frames):
    """The frames as a moving picture holds them, [data, ms]: equal neighbours are one, and a frame that
    stands longer than a frame may is shown again."""
    kept = []
    for data, ms in frames:
        if kept and kept[-1][0] == data and kept[-1][1] + ms <= LONGEST_MS:
            kept[-1][1] += ms
            continue
        while ms > LONGEST_MS:
            kept.append([data, LONGEST_MS])
            ms -= LONGEST_MS
        kept.append([data, ms])
    return kept


def timed(numbered, look_ms):
    """The frames with the milliseconds each stands: a run keeps a frame only when the screen changed, so a
    frame stands until the look of the next. The last stands for END_MS, a rest before the picture starts again.
    `numbered` is (the look's number, the frame's data) in order."""
    looks = [number for number, _ in numbered]
    return [(data, (later - number) * look_ms) for (number, data), later in zip(numbered, looks[1:])] + [
        (data, END_MS) for _, data in numbered[-1:]]


def moving(numbered, look_ms):
    """One moving PNG of the frames in `numbered`: (the look's number, the file's bytes) in order, a look
    being `look_ms`. Raises ValueError for a frame that is no PNG or has another size than the first; None for
    no frame."""
    heads, datas = zip(*(frame_of(file) for _, file in numbered)) if numbered else ((), ())
    if len(set(heads)) > 1:
        raise ValueError("the frames differ in size or form")
    if not heads:
        return None
    width, height = struct.unpack(">II", heads[0][:8])
    kept = stills(timed([(number, data) for (number, _), data in zip(numbered, datas)], look_ms))
    out, sequence = [png_chunk(PNG_HEAD, heads[0]), png_chunk(MOVING, struct.pack(">II", len(kept), FOR_EVER))], 0
    for index, (data, ms) in enumerate(kept):
        out.append(png_chunk(FRAME, struct.pack(">IIIIIHHBB", sequence, width, height, 0, 0, ms, A_SECOND_MS, 0, 0)))
        sequence += 1
        if index == 0:
            out.append(png_chunk(PNG_DATA, data))
        else:
            out.append(png_chunk(FRAME_DATA, struct.pack(">I", sequence) + data))
            sequence += 1
    return PNG_SIGNATURE + b"".join(out) + png_chunk(PNG_END, b"")


def html_seen(scenario, kind, text, pictures):
    """One thing a step saw, as an item of the page. A picture is part of the page, not a link."""
    if kind != SHOWN:
        return f"<li class='{kind}'>{MARK[kind].strip('*')}: {html.escape(text)}</li>"
    picture = picture_of(scenario, text, pictures)
    caption = html.escape(picture.caption)
    if not picture.path:
        return f"<li class='{kind}'>{caption}: picture {picture.number}, not kept</li>"
    data = base64.b64encode(smaller(picture.bytes())).decode("ascii")
    return (f"<li class='{kind}'><figure class='{html.escape(picture.why)}'>"
            f"<img src='data:image/png;base64,{data}' alt='{caption}'><figcaption>{caption}</figcaption></figure></li>")


def html_clip(scenario, beside):
    """The scenario as it moved: a file beside the page, since a page with every clip inside is too large."""
    if not scenario.clip:
        return []
    file = html.escape(os.path.relpath(scenario.clip, beside or "."), quote=True)
    return [f"<figure class='clip'><a href='{file}'><img src='{file}' loading='lazy' alt='The whole scenario'></a>"
            "<figcaption>The whole scenario as it moved</figcaption></figure>"]


def html_film(scenario, beside):
    """The device as a camera saw it during the scenario: a file beside the page, as a screencast is."""
    if not scenario.film:
        return []
    file = html.escape(os.path.relpath(scenario.film, beside or "."), quote=True)
    return [f"<figure class='film'><video src='{file}' controls preload='metadata'></video>"
            "<figcaption>The device, filmed</figcaption></figure>"]


def html_scenario(scenario, pictures=None, beside=None):
    cls = scenario.verdict.split()[0]
    result = html.escape(scenario.result)
    out = [f"<h2>{html.escape(scenario.label)}: <span class='{cls}'>{result}</span></h2>",
           *html_clip(scenario, beside), *html_film(scenario, beside), "<ol>"]
    for step in scenario.steps:
        out.append(f"<li>{html.escape(step.sentence)}<ul>")
        out += [html_seen(scenario, kind, text, pictures) for kind, text in step.seen]
        out.append("</ul></li>")
    return out + ["</ol>"]


def write_html(scenarios, pictures=None, beside=None):
    """The report as one HTML page whose pictures are inside it. Only the moving picture of a scenario is a
    file of its own, named from `beside`, the page's directory."""
    out = ["<!doctype html>", "<meta charset='utf-8'>", "<title>Scenarios</title>",
           f"<style>{PAGE_STYLE}</style>", "<h1>Scenarios</h1>",
           "<table><tr><th>Scenario</th><th>Result</th><th>Held</th><th>Did not hold</th></tr>"]
    for s in scenarios:
        held, failed = s.counts
        out.append(f"<tr><td>{html.escape(s.label)}</td><td class='{s.verdict.split()[0]}'>{html.escape(s.result)}</td>"
                   f"<td>{held}</td><td>{failed}</td></tr>")
    out.append("</table>")
    for s in scenarios:
        out += html_scenario(s, pictures, beside)
    return "\n".join(out) + "\n"


def utc_now():
    return datetime.now(timezone.utc)


def started_at(clock=utc_now):
    """The time the clock says, as the document writes it."""
    return clock().astimezone(timezone.utc).strftime(UTC_FORM)


def settle(run, commit=None, place=None, way=None):
    """Gives a run what its lines did not say."""
    run.commit = run.commit or commit or ""
    run.place = run.place or place or DESK
    run.way = run.way or way or ""
    return run


def measured(text):
    found = MEASURED.fullmatch(text)
    if not found:
        return {"kind": "measured", "name": text, "value": None, "unit": ""}
    return {"kind": "measured", "name": found[1], "value": int(found[2]), "unit": found[3] or ""}


def screen_entry(picture):
    """A picture in the document: the name of its file and the hash of its bytes, when the run kept it."""
    entry = {"kind": "screen", "number": picture.number, "why": picture.why}
    if picture.path:
        entry |= {"file": picture.file, "sha256": hashlib.sha256(picture.bytes()).hexdigest()}
    return entry


def seen_entry(scenario, kind, text, pictures):
    if kind == SHOWN:
        return screen_entry(picture_of(scenario, text, pictures))
    if kind == "MEASURE":
        return measured(text)
    return {"kind": "expected", "says": text, "held": kind == HELD}


def step_entry(scenario, step, pictures):
    return {"says": step.sentence, "seen": [seen_entry(scenario, *seen, pictures) for seen in step.seen]}


def scenario_entry(scenario, way, with_steps, pictures=None):
    verdict = scenario.verdict if scenario.ended else "no result"
    entry = {"name": scenario.journey, "title": scenario.name, "way": way, "verdict": verdict,
             "held": scenario.passed, "failed": scenario.failed}
    if verdict == "skipped":
        entry["reason"] = scenario.skipped
    if scenario.seconds:
        entry["seconds"] = {"from": scenario.seconds[0], "to": scenario.seconds[1]}
    if scenario.clip:
        with open(scenario.clip, "rb") as file:
            entry["screencast"] = {"file": os.path.basename(scenario.clip), "sha256": hashlib.sha256(file.read()).hexdigest()}
    if scenario.film:
        with open(scenario.film, "rb") as file:
            entry["film"] = {"file": os.path.basename(scenario.film), "sha256": hashlib.sha256(file.read()).hexdigest()}
    if with_steps:
        entry["steps"] = [step_entry(scenario, step, pictures) for step in scenario.steps]
    return entry


def document(run, started, with_steps=True, pictures=None):
    """The run as the document of docs/reference/run.schema.json. The run is settled first."""
    return {"$schema": SCHEMA, "format": FORMAT, "version": VERSION,
            "commit": run.commit.removesuffix("+"), "changed_files": run.commit.endswith("+"),
            "place": run.place, "started": started,
            "scenarios": [scenario_entry(s, run.way, with_steps, pictures) for s in run.scenarios]}


def xml_text(text):
    return NOT_XML.sub("", text)


def output_of(scenario):
    """The steps and what was seen, as lines of text."""
    out = []
    for number, step in enumerate(scenario.steps, 1):
        out.append(f"{number}. {step.sentence}")
        out += [f"   {MARK[kind].strip('*')}: {text}" for kind, text in step.seen]
    return "\n".join(out)


def first_broken(scenario):
    return next(text for step in scenario.steps for kind, text in step.seen if kind == BROKEN)


def outcome_of(scenario):
    """The element of a test case that says it did not pass, and its message; None when it passed."""
    if not scenario.ended:
        return "error", "no result"
    if scenario.verdict == "failed":
        return "failure", first_broken(scenario)
    if scenario.verdict == "skipped":
        return "skipped", scenario.skipped
    return ("error", EMPTY) if scenario.verdict == EMPTY else None


def test_case(suite, scenario, run):
    name = scenario.journey or scenario.name
    name = f"{name} ({run.way})" if run.way else name
    case = ET.SubElement(suite, "testcase", classname=xml_text(run.place), name=xml_text(name))
    outcome = outcome_of(scenario)
    if outcome:
        ET.SubElement(case, outcome[0], message=xml_text(outcome[1]))
    ET.SubElement(case, "system-out").text = xml_text(output_of(scenario))


def write_junit(run):
    """The run as JUnit XML. The run is settled first."""
    outcomes = [outcome[0] for outcome in map(outcome_of, run.scenarios) if outcome]
    suite = ET.Element("testsuite", name=xml_text(run.place), tests=str(len(run.scenarios)),
                       failures=str(outcomes.count("failure")), errors=str(outcomes.count("error")),
                       skipped=str(outcomes.count("skipped")))
    for scenario in run.scenarios:
        test_case(suite, scenario, run)
    ET.indent(suite)
    return XML_HEAD + ET.tostring(suite, encoding="unicode") + "\n"


def run_program(command):
    """What the program printed, and its exit status."""
    done = subprocess.run(command, stdout=subprocess.PIPE, encoding="utf-8", errors="replace")
    return done.stdout.splitlines(), done.returncode


def open_port(name, baud, restart):
    """A device's console, restarted first when asked."""
    try:
        import serial  # noqa: PLC0415 - only a run with --port needs it
    except ImportError:
        sys.exit("scenario_report.py: --port needs pyserial (python3 -m pip install pyserial)")
    port = serial.Serial()
    port.port, port.baudrate, port.timeout = name, baud, READ_S
    port.dtr = port.rts = False  # opening must not hold the chip in reset
    port.open()
    if restart:
        port.rts = True
        time.sleep(RESTART_S)
        port.rts = False
    return port


def send_line(port, line, after, sleep=time.sleep):
    """Sends a line to the device once it has had `after` seconds to start: a test
    build waits for such a line, so that an image never starts a test by itself."""
    sleep(after)
    port.write((line + "\n").encode("ascii"))


ANY = object()  # for `until`: the first scenario that says its result ends the reading


def ends(keyword, rest, until):
    return keyword == "RESULT" and until is not None and (until is ANY or rest.startswith(until + " "))


class SentScreens:
    """The pictures a device sends between the lines of its scenarios: each is the lines from SCREEN-BEGIN to
    SCREEN-END, as tools/board_screen.py reads them, before the SCREEN line that says which picture it is.
    A picture becomes the file <name>-<number>.png in the directory `pictures`; without one nothing is kept."""

    def __init__(self, pictures=None, complain=sys.stderr.write):
        self.pictures, self.complain = pictures, complain
        self.journey = ""
        self.coming = None  # the lines of the picture that is arriving
        self.sent = None  # the picture that arrived and has no name yet

    def takes(self, line):
        """Takes a line that is no line of a scenario, when it is part of a picture."""
        if line.startswith(board_screen.BEGIN):
            self.coming = [line]
        elif self.coming is not None:
            self.coming.append(line)
            if line.startswith(board_screen.END):
                self.sent, self.coming = "\n".join(self.coming), None

    def hears(self, keyword, rest):
        """Takes a line of a scenario: the name its pictures get, or the line that names the picture sent."""
        self.coming = None  # a picture whose end was lost ends at the scenario's next line
        if keyword == "JOURNEY":
            self.journey = rest
        if keyword != SHOWN:
            return
        sent, self.sent = self.sent, None
        number = rest.partition(" ")[0]
        if self.pictures and NAME.fullmatch(self.journey) and NUMBER.fullmatch(number):
            self.keep(sent, f"{self.journey}-{number}.png")

    def keep(self, sent, file):
        """Writes the picture sent as `file`. A file of that name from an earlier run goes first, so that a
        picture that did not arrive, or arrived broken, is never shown as an older one."""
        path = os.path.join(self.pictures, file)
        if os.path.isfile(path):
            os.remove(path)
        if sent is None:
            self.complain(f"the picture {file} did not arrive\n")
            return
        try:
            picture = board_screen.png_of(*board_screen.decode(sent))
        except (board_screen.BadScreen, ValueError) as error:
            self.complain(f"the picture {file} arrived broken: {error}\n")
            return
        with open(path, "wb") as out:
            out.write(picture)


def is_read_on(now, end, begun_by, lines):
    """Whether a console is read on: until `end`, and only until `begun_by` while no scenario has begun."""
    return now() < end and (begun_by is None or bool(lines) or now() < begun_by)


def said_by(line, sent, heard, clock):
    """The keyword of a console's line and what follows it, or None for a line of no scenario, which goes to
    `sent` as a part of a picture. `heard` gets the moment of a line that begins or ends a scenario."""
    keyword, rest = keyword_of(line)
    if keyword is None:
        sent.takes(line)
        return None
    sent.hears(keyword, rest)
    if heard is not None and keyword in ("SCENARIO", "RESULT"):
        heard.append((keyword, clock()))
    return keyword, rest


def scenario_lines(port, seconds, until, now=time.monotonic, sent=None, heard=None, clock=time.time, spoke=None,
                   begins=None):
    """The lines of scenarios that a console says within `seconds`, or until the
    scenario `until` said its result. A picture between them goes to `sent`;
    every other line is dropped unread. `heard`, a list, gets the moment of each line
    that begins or ends a scenario, as (keyword, seconds since 1970). `spoke`, a list, gets each line the
    console said at all, so that a device that is silent is told from one that says other things. With
    `begins`, the reading ends when no scenario began within so many seconds."""
    sent = sent or SentScreens()
    lines, end = [], now() + seconds
    begun_by = None if begins is None else now() + begins
    while is_read_on(now, end, begun_by, lines):
        line = port.readline().decode("utf-8", errors="replace").strip()
        if spoke is not None and line:
            spoke.append(line)
        said = said_by(line, sent, heard, clock)
        if said is None:
            continue
        lines.append(without_prefix(line))
        if ends(*said, until):
            break
    return lines


def not_begun(name, heard, clock):
    """The lines of a scenario that a device never began: it is listed as one that did not end."""
    if heard is not None:
        heard.append(("SCENARIO", clock()))
    return [f"SCENARIO {name}", f"JOURNEY {name}"]


def begun(lines):
    return any(keyword_of(line)[0] == "SCENARIO" for line in lines)


def notes_of(spoke, name, start, note):
    """What a device said of a start that the run keeps, as comments of its log: `note` finds the lines, such
    as a chip's reason for its reset. A line of a scenario is never one."""
    return [f"# {name}, start {start}: {line}" for line in spoke
            if note and note.search(line) and keyword_of(line)[0] is None]


def lines_of_each(names, port_of, send, after, seconds, sent=None, heard=None, clock=time.time, now=time.monotonic,
                  sleep=time.sleep, keep=None, complain=sys.stderr.write, begins=BEGINS_S, note=None):
    """The lines of the scenarios `names`, each asked of a device that was started again for it: `port_of()`
    gives the console of the restarted device, which gets the line `send` and the name. A scenario is written
    for a program as it starts, and a device runs it so. `seconds` is what one scenario gets: one that began
    and said no result is listed as one that did not end, and so is one the device never began. `keep` gets
    the lines of each scenario as it ends, so that a run that is stopped has kept what it read. A device that
    says nothing at all after its restart is not asked again: the scenarios left are listed as not ended. One
    that spoke and began nothing within `begins` seconds is started once more for that scenario. The lines of
    a start that `note` finds are kept with the scenario's, as comments."""
    def asked(name):
        notes = []
        for start in range(1, STARTS + 1):
            spoke = []
            with port_of() as port:
                send_line(port, f"{send} {name}", after, sleep)
                said = scenario_lines(port, seconds, ANY, now, sent, heard, clock, spoke, begins)
            notes += notes_of(spoke, name, start, note)
            if begun(said) or not spoke:
                break
            complain(f"the device began nothing when asked for {name}, at start {start} of {STARTS}\n")
        return said if begun(said) else [*not_begun(name, heard, clock), *said], spoke, notes

    lines = []
    for at, name in enumerate(names):
        said, spoke, notes = asked(name)
        if not spoke:
            complain(f"the device said nothing when asked for {name}: the scenarios after it were not asked\n")
            said += [line for left in names[at + 1:] for line in not_begun(left, heard, clock)]
        lines += said
        if keep:
            keep([*notes, *said])
        if not spoke:
            break
    return lines


def kept_in(path):
    """A function that adds lines to the file `path`, which it empties first; None without a path."""
    if not path:
        return None
    save(path, "")

    def add(lines):
        with open(path, "a", encoding="utf-8") as file:
            file.write("".join(line + "\n" for line in lines))
    return add


def stamp(scenarios, heard, zero):
    """Gives each scenario the seconds at which a console said it began and ended, counted from `zero`: so that
    a film of the device can be cut where the scenario is. A scenario whose end was not heard gets none."""
    spans = []
    for keyword, moment in heard:
        if keyword == "SCENARIO":
            spans.append([moment, None])
        elif spans and spans[-1][1] is None:
            spans[-1][1] = moment
    for scenario, (began, ended) in zip(scenarios, spans):
        if ended is not None:
            scenario.seconds = (round(began - zero, 1), round(ended - zero, 1))


def said_its_result(scenarios, name):
    return name is None or any(s.name == name and s.ended for s in scenarios)


def save(path, text):
    with open(path, "w", encoding="utf-8") as file:
        file.write(text)


def all_passed(scenarios):
    """Whether there is a scenario, and each one passed or was skipped."""
    return bool(scenarios) and all(s.verdict in ("passed", "skipped") for s in scenarios)


def name_the_empty(scenarios):
    """Says on the error output which scenarios expected nothing."""
    for s in scenarios:
        if s.verdict == EMPTY:
            sys.stderr.write(f"scenario_report.py: {s.name}: {EMPTY}\n")


LOG = ".log"


def files_of(path):
    """A file, or the logs of a directory in the order of their names."""
    if not os.path.isdir(path):
        return [path]
    return [os.path.join(path, name) for name in sorted(os.listdir(path)) if name.endswith(LOG)]


def lines_of(paths):
    if not paths:
        return sys.stdin.read().splitlines()
    lines = []
    for path in (file for given in paths for file in files_of(given)):
        with open(path, encoding="utf-8", errors="replace") as file:
            lines += file.read().splitlines()
    return lines


def git(directory, *words):
    """What git says of the tree in `directory`; None when it cannot be asked."""
    try:
        said = subprocess.run(["git", "-C", directory, *words], capture_output=True, text=True, check=False)
    except OSError:
        return None
    return said.stdout.strip() if said.returncode == 0 else None


def commit_of(directory, ask=git):
    """The short commit of the tree in `directory`, with a `+` when files had changed; empty when unknown."""
    commit = ask(directory, "rev-parse", "--short", "HEAD")
    if not commit:
        return ""
    return commit + ("+" if ask(directory, "status", "--porcelain", "--untracked-files=no") else "")


def arguments():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("files", nargs="*",
                        help="what the scenarios said: files, or a directory for its .log files; the input when none")
    parser.add_argument("--check", action="store_true", help="exit 1 unless every scenario passed")
    parser.add_argument("--log", help="keep the lines read in this file")
    parser.add_argument("--html", help="write the report as an HTML page to this file")
    parser.add_argument("--json", help="write the run as a JSON document to this file")
    parser.add_argument("--without-steps", action="store_true", help="leave the steps out of --json")
    parser.add_argument("--junit", help="write the run as JUnit XML to this file")
    parser.add_argument("--screenshots", help="the directory of the pictures the scenarios took: the page holds them, "
                        "the pictures a device of --port sends are written there, and the run ends with 1 when "
                        "a picture a scenario said it took is not there")
    parser.add_argument("--screencast", help="the directory of the frames a run kept of its scenarios, as "
                        "<name>-frame-<number>.png: each scenario becomes one moving picture")
    parser.add_argument("--look-ms", type=int, default=LOOK_MS,
                        help="the time between two looks of the run that kept --screencast, whose numbers the frames carry")
    parser.add_argument("--films", help="the directory of the films tools/scenario_film.py cut of a device, as "
                        "<name>.mp4: the page shows each beside its scenario, as a file beside the page")
    parser.add_argument("--screencasts", help="where the moving pictures go; --screencast when left out")
    parser.add_argument("--commit", help="the commit of the program, when no RUN line says it")
    parser.add_argument("--commit-of", help="take --commit from the git tree in this directory")
    parser.add_argument("--place", help="where the run happened, when no RUN line says it")
    parser.add_argument("--way", help="how the run differs from the plain one, when no WAY line says it")
    parser.add_argument("--port", help="read the console of the device at this serial port")
    parser.add_argument("--baud", type=int, default=BAUD, help="the speed of --port")
    parser.add_argument("--restart", action="store_true", help="restart the device of --port first")
    parser.add_argument("--send", help="send this line to the device of --port before reading")
    parser.add_argument("--after", type=float, default=START_S, help="seconds the device gets to start before --send")
    parser.add_argument("--seconds", type=float, default=LISTEN_S, help="how long --port is read at most")
    parser.add_argument("--until", help="stop reading --port when this scenario said its result")
    parser.add_argument("--each", nargs="+", metavar="NAME",
                        help="restart the device of --port for each of these scenarios and send it --send and the "
                        "name: --seconds is then what one scenario gets")
    parser.add_argument("--note", type=re.compile, metavar="REGEX",
                        help="with --each: keep the device's lines that match in --log, as comments beside the "
                        "scenario they came before, such as a chip's reason for its reset")
    parser.add_argument("--run", nargs=argparse.REMAINDER, help="run this program and read what it prints")
    return parser.parse_args()


def take_films(scenarios, films):
    """Gives each scenario the film tools/scenario_film.py cut for it, when `films` holds one: <name>.mp4."""
    for scenario in scenarios:
        if not NAME.fullmatch(scenario.journey):
            continue  # a name is what a device said: only a plain one is looked for as a file
        path = os.path.join(films, f"{scenario.journey}.mp4")
        if os.path.isfile(path):
            scenario.film = path


def lines_and_status(args, heard):
    """The lines of the run and the status of the program that said them. `heard` gets the moments at which a
    console began and ended its scenarios."""
    if args.run:
        return run_program(args.run)
    if args.port:
        return lines_of_a_device(args, heard), 0
    return lines_of(args.files), 0


def lines_of_a_device(args, heard):
    """The lines the device of --port says: of each scenario of --each alone, or of one reading."""
    if args.screenshots:
        os.makedirs(args.screenshots, exist_ok=True)
    sent = SentScreens(args.screenshots)
    if args.each:
        return lines_of_each(args.each, lambda: open_port(args.port, args.baud, True), args.send or "", args.after,
                             args.seconds, sent=sent, heard=heard, keep=kept_in(args.log), note=args.note)
    with open_port(args.port, args.baud, args.restart) as port:
        if args.send:
            send_line(port, args.send, args.after)
        return scenario_lines(port, args.seconds, args.until, sent=sent, heard=heard)


def each_of_a_device(args):
    """Whether the run asks a device for each scenario alone. --run is read before --port, so a run that names
    a program asks no device, whatever else it names."""
    return bool(not args.run and args.port and args.each)


def write_log(args, lines):
    """Writes the lines of the run to --log. A device asked for each scenario wrote its log as it went, scenario
    by scenario, with what it said beside each (--note): that file holds more than the lines, and is left as it is."""
    if args.log and not each_of_a_device(args):
        save(args.log, "".join(line + "\n" for line in lines))


def main():
    args = arguments()
    zero = time.time()
    started = started_at()
    heard = []
    lines, status = lines_and_status(args, heard)
    write_log(args, lines)
    run = settle(read_run(lines), commit_named(args), args.place, args.way)
    stamp(run.scenarios, heard, zero)
    show_as_moved(args, run.scenarios)
    report(run.scenarios, status, args.html, args.screenshots)
    keep(args, run, started)
    return judged(args, run.scenarios, status)


def commit_named(args):
    """The commit of the program as the arguments name it, or None."""
    return args.commit or (commit_of(args.commit_of) if args.commit_of else None)


def show_as_moved(args, scenarios):
    """Gives the scenarios the moving pictures and the films the arguments name."""
    if args.screencast:
        make_clips(scenarios, args.screencast, args.screencasts or args.screencast, args.look_ms)
    if args.films:
        take_films(scenarios, args.films)


def judged(args, scenarios, status):
    """The status the run ends with: of --check when it was asked for, and 1 for a picture that is lost."""
    if not said_its_result(scenarios, args.until):
        sys.stdout.write(f"\nThe scenario {args.until} did not say its result.\n")
        status = status or 1
    verdict = check(scenarios, status) if args.check else 0
    return verdict or lost_evidence(scenarios, args.screenshots)


def lost_evidence(scenarios, pictures, complain=sys.stderr.write):
    """1 when the run was given the directory of its pictures and one is not there, with a line for each: a
    step whose picture is lost has no evidence, whatever its expectations said."""
    lost = lost_pictures(scenarios, pictures) if pictures else []
    for line in lost:
        complain(line)
    return 1 if lost else 0


def make_clips(scenarios, frames, clips, look_ms, complain=sys.stderr.write):
    """Writes each scenario whose frames a run kept in `frames` as the moving picture <name>.png in `clips`."""
    os.makedirs(clips, exist_ok=True)
    for scenario in scenarios:
        files = []
        for number, path in frame_files(scenario, frames):
            with open(path, "rb") as file:
                files.append((number, file.read()))
        try:
            clip = moving(files, look_ms)
        except (ValueError, StopIteration, zlib.error, struct.error) as error:
            complain(f"the frames of {scenario.journey} make no moving picture: {error}\n")
            continue
        if clip:
            scenario.clip = os.path.join(clips, f"{scenario.journey}.png")
            with open(scenario.clip, "wb") as file:
                file.write(clip)


def check(scenarios, status):
    """The exit status that --check asks for."""
    name_the_empty(scenarios)
    return 1 if status != 0 or not all_passed(scenarios) else 0


def keep(args, run, started):
    """Writes the run in the forms that other tools read."""
    if args.json:
        kept = document(run, started, not args.without_steps, args.screenshots)
        save(args.json, json.dumps(kept, indent=2, ensure_ascii=False) + "\n")
    if args.junit:
        save(args.junit, write_junit(run))


def report(scenarios, status, page, pictures=None):
    sys.stdout.write(write(scenarios, pictures))
    if status != 0:
        sys.stdout.write(f"\nThe program ended with status {status}.\n")
    if page:
        save(page, write_html(scenarios, pictures, os.path.dirname(page)))


if __name__ == "__main__":
    sys.exit(main())

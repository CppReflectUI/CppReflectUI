#!/usr/bin/env python3
"""Cuts a film of a device into one film for each scenario of a run.

    python3 tools/scenario_film.py --film board.mp4 --film-ended 1798418593.4 --run run.json --out films

The film is one a camera took of the device while tools/scenario_report.py read its console; `--run` is the
JSON document of that run, which says for each scenario the seconds at which it began and ended. Each
scenario with a name that was not skipped becomes `<name>.mp4` in `--out`, with `--margin` seconds before and
after it, and `films.json` there names the film and each part by file and SHA-256: the record that can be
kept where the films themselves cannot. `scenario_report.py --films <out>` then shows each part beside its
scenario.

The tool must know when the film was taken: `--film-ended`, the moment the recording was stopped, from which
the film's own length gives its start, or `--film-started`. Which of the two is closer for a camera is not
measured yet; the margin is there for the difference.

It needs ffmpeg on the path. A film of a real device shows a real room: where it may go is the user's choice.
"""
import argparse
import hashlib
import json
import os
import re
import subprocess
import sys
from dataclasses import dataclass
from datetime import datetime, timezone

MARGIN_S = 1.5  # shown before and after a scenario, for a film whose moment is known only roughly
FORMAT = "cppreflectui-scenario-films"
VERSION = 1
QUALITY = "20"  # x264's constant rate factor: sharp enough to read a watch's text
NAME = re.compile(r"[A-Za-z0-9_]+")  # a scenario's name as tools/scenario_report.py takes it: it becomes a file name


@dataclass
class Cut:
    name: str
    title: str
    start: float  # seconds into the film
    length: float


def seconds_of(moment):
    """A moment as seconds since 1970: a number, or UTC in ISO 8601 ending in Z."""
    try:
        return float(moment)
    except ValueError:
        return datetime.fromisoformat(moment.replace("Z", "+00:00")).astimezone(timezone.utc).timestamp()


def not_names(run):
    """The names of the run's document that are no plain names. A document is read from a file anyone may have
    written, and a name becomes a file name: such a scenario gets no part."""
    return [s["name"] for s in run["scenarios"] if s.get("name") and not NAME.fullmatch(s["name"])]


def cuts(run, film_started, margin=MARGIN_S, film_length=None):
    """The part of the film for each scenario of the run's document that has a plain name and says its seconds.
    `film_started` is seconds since 1970. A part never begins before the film, and with `film_length` never
    ends after it; a scenario wholly outside the film gets no part."""
    lead = seconds_of(run["started"]) - film_started  # the run's zero, in the film
    found = []
    for scenario in run["scenarios"]:
        seconds = scenario.get("seconds")
        if not NAME.fullmatch(scenario.get("name") or "") or not seconds or scenario.get("verdict") == "skipped":
            continue
        start = max(0.0, lead + seconds["from"] - margin)
        end = lead + seconds["to"] + margin
        if film_length is not None:
            end = min(end, film_length)
        if end > start:
            found.append(Cut(scenario["name"], scenario["title"], round(start, 3), round(end - start, 3)))
    return found


def command(film, cut, out):
    """The ffmpeg call that writes one part. The part is encoded again: a copy can only begin at a key frame."""
    return ["ffmpeg", "-y", "-loglevel", "error", "-ss", f"{cut.start:.3f}", "-i", film, "-t", f"{cut.length:.3f}",
            "-c:v", "libx264", "-crf", QUALITY, "-an", out]


def length_of(film, run=subprocess.run):
    """The film's length in seconds, as ffprobe says it; None when it cannot be asked."""
    try:
        said = run(["ffprobe", "-v", "error", "-show_entries", "format=duration", "-of", "csv=p=0", film],
                   capture_output=True, text=True, check=False)
        return float(said.stdout.strip())
    except (OSError, ValueError):
        return None


def sha256_of(path):
    with open(path, "rb") as file:
        return hashlib.sha256(file.read()).hexdigest()


def began(started, ended, length):
    """When the film began, in seconds since 1970, from whichever the user said: its start, or its end and
    its length."""
    if ended is not None:
        if length is None:
            raise ValueError("the film's length is not known, so its end does not say when it began")
        return seconds_of(ended) - length
    if started is None:
        raise ValueError("say when the film was taken: --film-ended or --film-started")
    return seconds_of(started)


def record(run, film, found, hashes):
    """The document that names the films: no path of the machine, only what identifies each. `film` is the
    whole film's file name and SHA-256."""
    return {"format": FORMAT, "version": VERSION, "commit": run.get("commit", ""), "place": run.get("place", ""),
            "run_started": run["started"], "film": {"file": film[0], "sha256": film[1]},
            "films": [{"name": cut.name, "title": cut.title, "file": f"{cut.name}.mp4", "sha256": hashes[cut.name],
                       "from": cut.start, "seconds": cut.length} for cut in found if cut.name in hashes]}


def cut_all(film, found, out, run=subprocess.run, complain=sys.stderr.write):
    """Writes each part and returns the SHA-256 of those that were written."""
    os.makedirs(out, exist_ok=True)
    hashes = {}
    for cut in found:
        path = os.path.join(out, f"{cut.name}.mp4")
        done = run(command(film, cut, path), capture_output=True, text=True, check=False)
        if done.returncode != 0 or not os.path.isfile(path):
            complain(f"the film of {cut.name} was not written: {done.stderr.strip()}\n")
            continue
        hashes[cut.name] = sha256_of(path)
    return hashes


def main(words=None):
    parser = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    parser.add_argument("--film", required=True, help="the film of the whole run")
    parser.add_argument("--film-ended", help="when the recording was stopped: seconds since 1970, or UTC in "
                        "ISO 8601 ending in Z")
    parser.add_argument("--film-started", help="when the film began, in the same forms; --film-ended wins")
    parser.add_argument("--run", required=True, help="the run's JSON document, of scenario_report.py --json")
    parser.add_argument("--out", required=True, help="the directory the films of the scenarios go to")
    parser.add_argument("--margin", type=float, default=MARGIN_S, help="seconds shown before and after a scenario")
    args = parser.parse_args(words)
    if not os.path.isfile(args.film):
        sys.stderr.write(f"there is no film {args.film}\n")
        return 2
    with open(args.run, encoding="utf-8") as file:
        run = json.load(file)
    length = length_of(args.film)
    try:
        start = began(args.film_started, args.film_ended, length)
    except ValueError as error:
        sys.stderr.write(f"{error}\n")
        return 2
    for name in not_names(run):
        sys.stderr.write(f"{name!r} is no name of a scenario: it gets no film\n")
    found = cuts(run, start, args.margin, length)
    if not found:
        sys.stderr.write("no scenario of the run says its seconds within the film\n")
        return 1
    hashes = cut_all(args.film, found, args.out)
    with open(os.path.join(args.out, "films.json"), "w", encoding="utf-8") as file:
        whole = (os.path.basename(args.film), sha256_of(args.film))
        json.dump(record(run, whole, found, hashes), file, indent=2, ensure_ascii=False)
        file.write("\n")
    for cut in found:
        state = "written" if cut.name in hashes else "NOT written"
        sys.stdout.write(f"{cut.name}: {cut.length:.1f} s from {cut.start:.1f} s, {state}\n")
    return 0 if len(hashes) == len(found) else 1


if __name__ == "__main__":
    sys.exit(main())

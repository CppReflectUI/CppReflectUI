#!/usr/bin/env python3
"""Leaves a board running for a time, moves a finger over it, and says whether it held.

    python3 tools/board_soak.py /dev/cu.usbmodem101 --minutes 30
    python3 tools/board_soak.py /dev/cu.usbmodem101 --minutes 30 --every 20 \\
        swipe:400,233,60,233,150 swipe:60,233,400,233,150 --least "own RAM: (\\d+) free"

It reads the board's console for the whole time and counts what means that the program did not hold: a
restart of the chip and a crash (TROUBLE below, the lines ESP-IDF and a C++ run time print). A restart is
also a log line whose time since the start is earlier than the line before it: a console over USB loses
what the chip prints as it starts. Every
`--every` seconds it sends the next of the given steps, in a ring; a step is a swipe or a pinch of
tools/board_screen.py, whose lines a board's port obeys. `--least` names a number on the console by a
pattern with one group (free memory, say) and reports the least and the last value seen, which shows a
leak as a falling line. `--refuse` names by a pattern the lines that must not come at all, such as the
errors of a card's driver (`"sdmmc|diskio"`): a driver that fails and goes on restarts nothing. `--restart` restarts the chip first, so that the count starts from a start.
Opening a port restarts some boards: a restart heard in the first seconds is that one, or the one asked
for, and is not counted.

It prints one line a minute and a table at the end, and exits with 1 when the board restarted or crashed
after the soak began, said a refused line, or said nothing for longer than `--silent` seconds. It never prints a line of the
console itself: a console can hold what the owner of the board keeps to themselves.

It needs pyserial for the port only.
"""

import argparse
import re
import sys
import time

import board_screen

# What a console says when the program did not hold, by the kind it is counted as.
TROUBLE = {
    "restart": re.compile(r"rst:0x[0-9a-fA-F]+"),
    "crash": re.compile(r"Guru Meditation|abort\(\) was called|stack overflow|Stack canary|terminate called"),
}
# The time since the start that ESP-IDF writes before each line of its log, in milliseconds. A restart may
# print nothing a console over USB keeps, because the port goes away for a moment: a time that falls is one.
UPTIME = re.compile(r"\b[EWIDV] \((\d+)\) ")
SECONDS_A_MINUTE = 60
DEFAULT_MINUTES = 30.0
DEFAULT_EVERY_S = 15.0
# A board with nothing to say still prints now and then; ten minutes of silence is a console that died.
DEFAULT_SILENT_S = 600.0
RESTART_PULSE_S = 0.2
# Within this time of the first read a restart is the one of opening the port or of --restart.
OPENING_S = 5.0


class Soak:
    """What a console said over a time, as counts. It keeps no line."""

    def __init__(self, least=None, refuse=None):
        self.counts = {kind: 0 for kind in TROUBLE}
        self.refuse = re.compile(refuse) if refuse else None
        self.refused = 0
        self.uptime = None
        self.began_at = None
        self.least = re.compile(least) if least else None
        self.lowest = self.latest = None
        self.lines = 0
        self.rest = ""
        self.heard_at = None
        self.longest_silence = 0.0

    def hear(self, now, text):
        """Takes the console's next text, read at the time `now`."""
        self.silence(now)
        if not text:
            return
        self.heard_at = now
        *whole, self.rest = (self.rest + text).split("\n")
        for line in whole:
            self.lines += 1
            self.read(line, opening=now - self.began_at <= OPENING_S)

    def silence(self, now):
        if self.heard_at is None:
            self.heard_at = self.began_at = now
        self.longest_silence = max(self.longest_silence, now - self.heard_at)

    def trouble(self, line, opening):
        for kind, pattern in TROUBLE.items():
            if pattern.search(line) and not (opening and kind == "restart"):
                self.counts[kind] += 1
        if self.refuse and self.refuse.search(line):
            self.refused += 1

    def fell_back(self, line):
        """Whether the line's time since the start is earlier than the one before it: the chip started again."""
        found = UPTIME.search(line)
        if not found:
            return False
        before, self.uptime = self.uptime, int(found[1])
        return before is not None and self.uptime < before

    def read(self, line, opening):
        self.trouble(line, opening)
        if self.fell_back(line) and not opening:
            self.counts["restart"] += 1
        found = self.least.search(line) if self.least else None
        if found:
            self.latest = int(found[1])
            self.lowest = self.latest if self.lowest is None else min(self.lowest, self.latest)

    def restarts(self):
        """The restarts nobody asked for."""
        return self.counts["restart"]

    def held(self, silent_for):
        fell = self.restarts() + self.counts["crash"] + self.refused
        return fell == 0 and self.longest_silence <= silent_for

    def minute_line(self, minute):
        return (
            f"minute {minute}: {self.lines} lines, {self.restarts()} restarts, {self.counts['crash']} crashes, "
            f"silent for {self.longest_silence:.0f} s at most" + self.number_text(", the number ")
        )

    def number_text(self, before):
        if self.lowest is None:
            return ""
        return f"{before}{self.latest} now and {self.lowest} at least"

    def table(self, minutes, sent, silent_for):
        rows = [
            ("Time", f"{minutes:g} min"),
            ("Console lines", str(self.lines)),
            ("Steps sent", str(sent)),
            ("Restarts nobody asked for", str(self.restarts())),
            ("Crashes", str(self.counts["crash"])),
            ("Longest silence", f"{self.longest_silence:.0f} s (limit {silent_for:.0f} s)"),
        ]
        if self.refuse:
            rows.append(("Lines refused", str(self.refused)))
        if self.least:
            rows.append(("The number watched", self.number_text("") or "never said"))
        rows.append(("Held", "yes" if self.held(silent_for) else "NO"))
        return "\n".join(["| What | Value |", "|---|---|"] + [f"| {what} | {value} |" for what, value in rows])


def line_of(step):
    """The console line of a step that moves fingers."""
    kind, _, what = step.partition(":")
    if kind == "swipe":
        return board_screen.swipe_line(what)
    if kind == "pinch":
        return board_screen.pinch_line(what)
    if kind == "wrist":
        return board_screen.wrist_line(what)
    raise board_screen.BadScreen(f"a step of a soak is swipe:x0,y0,x1,y1,ms, pinch:x0,...,y3,ms or wrist:<what>: {step!r}")


def soak(link, lines, soaked, seconds, every, now=time.time, say=print):
    """Reads `link` for `seconds`, sends the next of `lines` every `every` seconds; how many were sent."""
    started = now()
    sent, minute = 0, 0
    while (passed := now() - started) < seconds:
        soaked.hear(now(), link.read(65536).decode("ascii", "ignore"))
        if lines and passed >= (sent + 1) * every:
            link.write(lines[sent % len(lines)])
            sent += 1
        if passed // SECONDS_A_MINUTE > minute:
            minute = int(passed // SECONDS_A_MINUTE)
            say(soaked.minute_line(minute))
    return sent


def restart(link, wait=time.sleep):
    link.rts = True
    wait(RESTART_PULSE_S)
    link.rts = False


def arguments(argv):
    parser = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    parser.add_argument("port")
    parser.add_argument("steps", nargs="*", help="swipe:... or pinch:..., sent in a ring")
    parser.add_argument("--minutes", type=float, default=DEFAULT_MINUTES)
    parser.add_argument("--every", type=float, default=DEFAULT_EVERY_S, help="seconds between two steps")
    parser.add_argument("--silent", type=float, default=DEFAULT_SILENT_S, help="the longest silence allowed, in seconds")
    parser.add_argument("--least", help="a pattern with one group: a number on the console to follow")
    parser.add_argument("--refuse", help="a pattern: a console line that has it fails the soak")
    parser.add_argument("--restart", action="store_true", help="restart the chip first")
    return parser.parse_args(argv)


def main(argv):
    args = arguments(argv)
    try:
        lines = [line_of(step) for step in args.steps]
        link = board_screen.opened(args.port)
    except board_screen.BadScreen as error:
        print(f"board_soak: {error}", file=sys.stderr)
        return 2
    if args.restart:
        restart(link)
    soaked = Soak(args.least, args.refuse)
    sent = soak(link, lines, soaked, args.minutes * SECONDS_A_MINUTE, args.every)
    print(soaked.table(args.minutes, sent, args.silent))
    return 0 if soaked.held(args.silent) else 1


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))

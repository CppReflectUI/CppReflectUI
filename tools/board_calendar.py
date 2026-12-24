#!/usr/bin/env python3
"""Tells the watch on the ESP32-S3 board which calendar its agenda shows.

    python3 tools/board_calendar.py /dev/cu.usbmodem1101
    python3 tools/board_calendar.py /dev/cu.usbmodem1101 --forget

It asks for the calendar's link in the iCalendar format (not shown while pasted), sends it over the
board's console once, and prints what the board says about the calendar for a while. In Google Calendar
it is "Secret address in iCal format" in the settings of a calendar; in iCloud it is the link of a public
calendar. The link is a secret: whoever has it reads the calendar. The board keeps it in its own storage,
not encrypted; nothing is written to a file here. Run it in a terminal of your own.
"""

import getpass
import sys
import time

LISTEN_SECONDS = 40
BAUD = 115200
LONGEST_LINK = 510
SCHEMES = ("https://", "webcal://")


def problem_with(link: str) -> str | None:
    """Why the board would not take the link, or None."""
    if not link.startswith(SCHEMES):
        return "The link must start with https:// or webcal://."
    if len(link) > LONGEST_LINK:
        return f"The link must have at most {LONGEST_LINK} characters."
    if not all("!" <= c <= "~" for c in link):
        return "The link has a blank or a character that no link has."
    return None


def tell(port_name: str, link: str) -> None:
    import serial  # only here, so that the check of a link needs no driver

    with serial.Serial(port_name, BAUD, timeout=0.2) as port:
        time.sleep(1)
        port.write(f"l {link}\n".encode())
        end = time.time() + LISTEN_SECONDS
        while time.time() < end:
            line = port.readline().decode("utf-8", "replace").rstrip()
            if " calendar: " in line:
                print(line)


def main() -> int:
    forget = sys.argv[2:] == ["--forget"]
    if len(sys.argv) != 2 and not forget:
        print(__doc__)
        return 2
    link = "" if forget else getpass.getpass("Link of the calendar: ").strip()
    problem = None if forget else problem_with(link)
    if problem:
        print(problem)
        return 1
    tell(sys.argv[1], link)
    return 0


if __name__ == "__main__":
    sys.exit(main())

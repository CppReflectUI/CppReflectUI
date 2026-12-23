#!/usr/bin/env python3
"""Puts songs on the card of the watch on the ESP32-S3 board, over its console.

    python3 tools/board_music.py /dev/cu.usbmodem1101 song.mp3 another.mp3

The watch keeps each song in the folder `music` of its card, checks it, and leaves a song that is there
already as it is. Its screen stands still while a song arrives. It reads the folder when it starts, so
restart it afterwards. A name may have letters, digits, `-` and `_`. It needs pyserial.
"""

import os
import re
import sys
import time
import zlib

PART_BYTES = 2048  # part_bytes in ports/esp32s3_amoled_175/board/songs_in.cpp
LONGEST_NAME = 64
ANSWER_WITHIN_S = 10.0
NAME = re.compile(r"[A-Za-z0-9_-]+\.mp3")
ANSWER = re.compile(rb"SONG-(SEND (\d+)|KEPT \d+|REFUSED ([^\r\n]*))\r?\n")


class NotSent(Exception):
    pass


def announcement(name, data):
    if not NAME.fullmatch(name) or len(name) > LONGEST_NAME:
        raise NotSent(f"{name}: a name has letters, digits, - and _, ends with .mp3 and is at most {LONGEST_NAME} long")
    if not data:
        raise NotSent(f"{name} is empty")
    return f"f {len(data)} {zlib.crc32(data):08x} {name}\n".encode()


class Answers:
    """The answers in what the console says, between the board's other lines."""

    def __init__(self, link):
        self.link, self.heard = link, b""

    def next(self):
        until = time.monotonic() + ANSWER_WITHIN_S
        while time.monotonic() < until:
            found = ANSWER.search(self.heard)
            if found:
                self.heard = self.heard[found.end():]
                return found
            self.heard += self.link.read(self.link.in_waiting or 1)
        raise NotSent("the board does not answer")


def send(link, name, data):
    """Sends one song. The board asks for each part, and says when the song is kept."""
    link.write(announcement(name, data))
    answers = Answers(link)
    while True:
        said = answers.next()
        if said[1].startswith(b"KEPT"):
            return
        if said[1].startswith(b"REFUSED"):
            raise NotSent(f"{name}: {said[3].decode('ascii', 'replace')}")
        at = int(said[2])
        link.write(data[at:at + PART_BYTES])


def main(argv):
    if len(argv) < 3:
        print(__doc__)
        return 2
    import serial
    link = serial.Serial()
    link.port, link.baudrate, link.timeout = argv[1], 115200, 0.2
    link.dtr = link.rts = False  # so that opening the port does not hold the chip
    link.open()
    failed = 0
    for path in argv[2:]:
        try:
            with open(path, "rb") as file:
                data = file.read()
            began = time.monotonic()
            send(link, os.path.basename(path), data)
            print(f"{os.path.basename(path)}: {len(data)} bytes in {time.monotonic() - began:.0f} s")
        except (NotSent, OSError) as error:
            print(f"board_music: {error}", file=sys.stderr)
            failed = 1
    return failed


if __name__ == "__main__":
    sys.exit(main(sys.argv))

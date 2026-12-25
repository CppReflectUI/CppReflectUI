#!/usr/bin/env python3
"""Takes a picture of the screen of a board over its serial console.

    python3 tools/board_screen.py /dev/cu.usbmodem1101 face.png
    python3 tools/board_screen.py /dev/cu.usbmodem1101 swipe:400,233,60,233,150 wait:1 screen:next.png
    python3 tools/board_screen.py /dev/cu.usbmodem1101 pinch:150,233,60,233,316,233,406,233,600 screen:big.png

A step is a picture (screen:<file>), a finger that moves from one point to another in a number of
milliseconds (swipe:x0,y0,x1,y1,ms), two fingers that each do so at once (pinch:x0,y0,x1,y1,x2,y2,x3,y3,ms:
the first finger goes from (x0, y0) to (x1, y1), the second from (x2, y2) to (x3, y3); a program that has a
crui::touch hears both), what the wrist is taken for (wrist:looked, wrist:away, wrist:still, and wrist:sensor to
hear the motion chip again: a watch whose screen rests is lit for a picture with wrist:looked) or a pause
(wait:<seconds>). The board's port obeys the lines
(ports/esp32s3_amoled_175/board/amoled_175.cpp): for a picture the tool reads the lines between
SCREEN-BEGIN and SCREEN-END and writes a PNG; a picture that arrives broken is asked for again, at most
three times in all. The lines hold runs of equal pixels: eight
hex digits each, the length of the run and the pixel in RGB565. It needs pyserial for the port only.
"""

import struct
import sys
import time
import zlib

ASK = b"s"
BEGIN = "SCREEN-BEGIN"
END = "SCREEN-END"
TOUCH_END = "TOUCH-END"
RECORD_DIGITS = 8
ANSWER_WITHIN_S = 60.0
QUIET_FOR_S = 3.0
SCREEN_TRIES = 3  # a USB console loses characters now and then: a broken picture is asked for again


class BadScreen(Exception):
    pass


def rgb_of(pixel):
    """An RGB565 pixel as three bytes, each channel spread over its eight bits."""
    red, green, blue = pixel >> 11, (pixel >> 5) & 0x3F, pixel & 0x1F
    return bytes(((red * 255 + 15) // 31, (green * 255 + 31) // 63, (blue * 255 + 15) // 31))


def decode(text):
    """The width, the height and the RGB bytes of the one screen in a console's text."""
    lines = iter(text.splitlines())
    size = None
    for line in lines:
        if line.startswith(BEGIN):
            size = [int(word) for word in line.split()[1:3]]
            break
    if size is None or len(size) != 2:
        raise BadScreen(f"no {BEGIN} line with a width and a height")
    width, height = size
    rgb = bytearray()
    records = 0
    for line in lines:
        line = line.strip()
        if line.startswith(END):
            said = int(line.split()[1])
            if said != records:
                raise BadScreen(f"the board printed {said} runs, {records} arrived")
            if len(rgb) != width * height * 3:
                raise BadScreen(f"{len(rgb) // 3} pixels arrived, the screen has {width * height}")
            return width, height, bytes(rgb)
        if len(line) % RECORD_DIGITS != 0:
            raise BadScreen(f"a line of {len(line)} digits is no whole number of runs")
        for at in range(0, len(line), RECORD_DIGITS):
            try:
                run, pixel = int(line[at : at + 4], 16), int(line[at + 4 : at + 8], 16)
            except ValueError as error:
                raise BadScreen(f"not hex digits: {line[at : at + RECORD_DIGITS]!r}") from error
            rgb += rgb_of(pixel) * run
            records += 1
    raise BadScreen(f"no {END} line: the picture was cut")


def png_of(width, height, rgb):
    def chunk(kind, data):
        return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data))

    rows = b"".join(b"\x00" + rgb[y * width * 3 : (y + 1) * width * 3] for y in range(height))
    header = struct.pack(">IIBBBBB", width, height, 8, 2, 0, 0, 0)
    return b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", header) + chunk(b"IDAT", zlib.compress(rows, 9)) + chunk(b"IEND", b"")


def opened(port):
    import serial  # only here: the decoder and its test need no port

    link = serial.Serial()
    link.port, link.baudrate, link.timeout = port, 115200, 0.2
    link.dtr = link.rts = False
    link.open()
    return link


class Board:
    """A board's console, open for a whole run: opening it resets some boards, so one run opens it once."""

    def __init__(self, port, link=None):
        self.link = link if link is not None else opened(port)
        quiet_since = time.time()
        while time.time() - quiet_since < QUIET_FOR_S:
            if self.link.read(65536):
                quiet_since = time.time()

    def until(self, marker, within):
        """The console's text up to the line that holds `marker`."""
        started = time.time()
        text = ""
        while marker not in text or not text[text.rindex(marker) :].count("\n"):
            if time.time() - started > within:
                raise BadScreen(f"no {marker} within {within:.0f} s")
            text += self.link.read(65536).decode("ascii", "ignore")
        return text

    def picture(self):
        """The screen as the board prints it now. The last broken picture of SCREEN_TRIES is the error."""
        for left in reversed(range(SCREEN_TRIES)):
            self.link.write(ASK + b"\n")
            try:
                text = self.until(END, ANSWER_WITHIN_S)
                return decode(text[text.rindex(BEGIN) :])
            except (BadScreen, ValueError) as error:
                if left == 0:
                    raise BadScreen(f"{error}, {SCREEN_TRIES} times") from error
                print(f"board_screen: {error}; asking again", file=sys.stderr)

    def screen(self, path):
        width, height, rgb = self.picture()
        with open(path, "wb") as out:
            out.write(png_of(width, height, rgb))
        return f"{path}: {width} x {height}"

    def swipe(self, numbers):
        self.link.write(swipe_line(numbers))
        self.until(TOUCH_END, ANSWER_WITHIN_S)
        return f"swiped {numbers}"

    def pinch(self, numbers):
        self.link.write(pinch_line(numbers))
        self.until(TOUCH_END, ANSWER_WITHIN_S)
        return f"pinched {numbers}"

    def restart(self):
        self.link.write(RESTART_LINE)
        return "asked for the power to go off and on again"


# The power of the board goes off and on again: what a restart of the chip leaves as it is (the panel, the
# satellite receiver) starts anew. The port is gone for a moment, so it is the last step of a run.
RESTART = "restart:power"
RESTART_LINE = b"r\n"


def pinch_line(numbers):
    """The line that moves two fingers at once: each from a point to a point, in milliseconds."""
    values = [int(word) for word in numbers.split(",")]
    if len(values) != 9 or values[8] <= 0:
        raise BadScreen(f"a pinch is x0,y0,x1,y1,x2,y2,x3,y3,ms: {numbers!r}")
    return ("p " + " ".join(str(value) for value in values) + "\n").encode("ascii")


WRISTS = {"looked": "l", "away": "a", "still": "s", "sensor": "-"}


def wrist_line(what):
    """The line that says what the wrist is taken for, or gives it back to the sensor."""
    if what not in WRISTS:
        raise BadScreen(f"a wrist is one of {', '.join(WRISTS)}: {what!r}")
    return f"a {WRISTS[what]}\n".encode("ascii")


def swipe_line(numbers):
    """The line that moves a finger: from a point to a point, in milliseconds."""
    values = [int(word) for word in numbers.split(",")]
    if len(values) != 5 or values[4] <= 0:
        raise BadScreen(f"a swipe is x0,y0,x1,y1,ms: {numbers!r}")
    return ("w " + " ".join(str(value) for value in values) + "\n").encode("ascii")


def run(board, step):
    kind, _, what = step.partition(":")
    if kind == "screen":
        return board.screen(what)
    if kind == "swipe":
        return board.swipe(what)
    if kind == "pinch":
        return board.pinch(what)
    if kind == "wrist":
        board.link.write(wrist_line(what))
        return f"the wrist is {what}"
    if kind == "wait":
        time.sleep(float(what))
        return f"waited {what} s"
    if step == RESTART:
        return board.restart()
    raise BadScreen(
        "a step is screen:<file>, swipe:x0,y0,x1,y1,ms, pinch:x0,...,y3,ms, wrist:<what>, wait:<seconds> "
        f"or {RESTART}: {step!r}"
    )


def main(argv):
    if len(argv) < 3:
        print(__doc__)
        return 2
    steps = argv[2:] if ":" in argv[2] else [f"screen:{argv[2]}"]
    try:
        board = Board(argv[1])
        for step in steps:
            print(run(board, step))
    except BadScreen as error:
        print(f"board_screen: {error}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))

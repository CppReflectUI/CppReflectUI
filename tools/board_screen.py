#!/usr/bin/env python3
"""Takes a picture of the screen of a board over its serial console.

    python3 tools/board_screen.py /dev/cu.usbmodem1101 face.png

It sends the byte the board's port waits for (ports/esp32s3_amoled_175/board/amoled_175.cpp), reads the
lines between SCREEN-BEGIN and SCREEN-END, and writes a PNG. The lines hold runs of equal pixels: eight
hex digits each, the length of the run and the pixel in RGB565. It needs pyserial for the port only.
"""

import struct
import sys
import time
import zlib

ASK = b"s"
BEGIN = "SCREEN-BEGIN"
END = "SCREEN-END"
RECORD_DIGITS = 8
ANSWER_WITHIN_S = 60.0
QUIET_FOR_S = 3.0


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


def ask(port):
    """The console's text from the board's answer to one request, with its timing."""
    import serial  # only here: the decoder and its test need no port

    link = serial.Serial()
    link.port, link.baudrate, link.timeout = port, 115200, 0.2
    link.dtr = link.rts = False  # opening the port must not reset the chip
    link.open()
    # Opening the port resets some boards: the request waits until the console has been quiet.
    quiet_since = time.time()
    while time.time() - quiet_since < QUIET_FOR_S:
        if link.read(65536):
            quiet_since = time.time()
    link.write(ASK)
    started = time.time()
    text = ""
    while END not in text.split(BEGIN)[-1] or BEGIN not in text:
        if time.time() - started > ANSWER_WITHIN_S:
            raise BadScreen(f"no whole screen within {ANSWER_WITHIN_S:.0f} s")
        text += link.read(65536).decode("ascii", "ignore")
    text += link.read(64).decode("ascii", "ignore")  # the count after SCREEN-END
    link.close()
    return text[text.rindex(BEGIN) :], time.time() - started


def main(argv):
    if len(argv) != 3:
        print(__doc__)
        return 2
    try:
        text, seconds = ask(argv[1])
        width, height, rgb = decode(text)
    except BadScreen as error:
        print(f"board_screen: {error}", file=sys.stderr)
        return 1
    with open(argv[2], "wb") as out:
        out.write(png_of(width, height, rgb))
    print(f"{argv[2]}: {width} x {height}, {len(text)} characters in {seconds:.1f} s")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))

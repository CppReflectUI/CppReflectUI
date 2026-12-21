"""Writes the invented pictures of the PNG reader's desk check, and prints the sums the check expects.

Each picture is drawn by this script, so nothing of a map service is in the repository. A picture is written
as the PNG file and as the bytes its IDAT chunks inflate to, because the desk has no inflate routine: the
check feeds the reader those bytes in pieces, as the chip's routine does.
"""
import pathlib
import random
import struct
import zlib

SIDE = 24
HERE = pathlib.Path(__file__).parent / "tiles"


def paeth(a, b, c):
    p = a + b - c
    pa, pb, pc = abs(p - a), abs(p - b), abs(p - c)
    return a if pa <= pb and pa <= pc else (b if pb <= pc else c)


def chunk(kind, data):
    return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data))


def filtered(rows, step):
    """Every row with one of the five filters in turn."""
    raw, above = bytearray(), bytes(len(rows[0]))
    for y, row in enumerate(rows):
        kind = y % 5
        raw.append(kind)
        for i, v in enumerate(row):
            a = row[i - step] if i >= step else 0
            b = above[i]
            c = above[i - step] if i >= step else 0
            raw.append((v - [0, a, b, (a + b) // 2, paeth(a, b, c)][kind]) & 255)
        above = row
    return bytes(raw)


def fnv(pixels):
    s = 2166136261
    for red, green, blue in pixels:
        p = (red >> 3) << 11 | (green >> 2) << 5 | blue >> 3
        for byte in (p & 255, p >> 8):
            s = ((s ^ byte) * 16777619) & 0xFFFFFFFF
    return s


def write(name, kind, rows, step, pixels, palette=b""):
    raw = filtered(rows, step)
    packed = zlib.compress(raw, 9)
    half = len(packed) // 2
    png = (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", SIDE, SIDE, 8, kind, 0, 0, 0))
           + (chunk(b"PLTE", palette) if palette else b"")
           + chunk(b"IDAT", packed[:half]) + chunk(b"IDAT", packed[half:]) + chunk(b"IEND", b""))
    (HERE / f"{name}.png").write_bytes(png)
    (HERE / f"{name}.inflated").write_bytes(raw)
    print(name, "sum", fnv(pixels))


def main():
    random.seed(11)
    colours = [tuple(random.randrange(256) for _ in range(3)) for _ in range(16)]
    index = [[random.randrange(16) if random.random() < 0.3 else (x // 6 + y // 6) % 4 for x in range(SIDE)]
             for y in range(SIDE)]
    flat = [colours[v] for row in index for v in row]
    write("palette", 3, [bytes(row) for row in index], 1, flat, bytes(v for c in colours for v in c))
    write("rgb", 2, [bytes(v for x in row for v in colours[x]) for row in index], 3, flat)
    write("rgba", 6, [bytes(v for x in row for v in (*colours[x], 255)) for row in index], 4, flat)


main()

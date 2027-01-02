#!/usr/bin/env python3
"""Writes the seed inputs of fuzz/tile_rows.cpp into fuzz/corpus/tile_rows: small PNG files whose IDAT chunks
hold rows that are not compressed, since the target stands where the chip's inflate routine stands. The first
byte of an input is the size of the pieces the rows get, less one. The pixels are invented.

    python3 fuzz/make_tile_corpus.py
"""
import pathlib
import struct
import zlib

SIGNATURE = b"\x89PNG\r\n\x1a\n"
PALETTE, RGB, RGBA, GREY = 3, 2, 6, 0
NEGATIVE = 0xFFFFFFF8  # a side that is below zero when it is read as a number with a sign
BYTES_A_PIXEL = {PALETTE: 1, RGB: 3, RGBA: 4}
WHOLE_PALETTE = 96  # the bytes of 32 colours
CUT_OFF_PALETTE = 95  # 31 colours and two bytes of one more
FILTERS = 5


def chunk(name: bytes, data: bytes) -> bytes:
    return struct.pack(">I", len(data)) + name + data + struct.pack(">I", zlib.crc32(name + data))


def header(width: int, height: int, kind: int, bits: int = 8, interlaced: int = 0) -> bytes:
    return chunk(b"IHDR", struct.pack(">IIBBBBB", width, height, bits, kind, 0, 0, interlaced))


def rows(width: int, height: int, kind: int) -> bytes:
    """Rows with each of the five filters in turn, and bytes that differ from pixel to pixel."""
    step = BYTES_A_PIXEL[kind]
    return b"".join(bytes([y % FILTERS]) + bytes((7 * x + 13 * y) % 256 for x in range(width * step))
                    for y in range(height))


def picture(width: int, height: int, kind: int, data_chunks: int = 1, more_rows: int = 0,
            palette_bytes: int = WHOLE_PALETTE) -> bytes:
    """A picture whose data has `more_rows` rows more than its header states."""
    data = rows(width, height + more_rows, kind)
    part = -(-len(data) // data_chunks)
    body = b"".join(chunk(b"IDAT", data[i:i + part]) for i in range(0, len(data), part))
    palette = chunk(b"PLTE", bytes(range(palette_bytes))) if kind == PALETTE else b""
    return SIGNATURE + header(width, height, kind) + palette + body + chunk(b"IEND", b"")


def inputs() -> dict[str, bytes]:
    whole_pieces, one_byte_pieces, odd_pieces = b"\xff", b"\x00", b"\x06"
    return {
        "palette": whole_pieces + picture(8, 8, PALETTE),
        "rgb": odd_pieces + picture(8, 8, RGB),
        "rgba": one_byte_pieces + picture(8, 8, RGBA, data_chunks=3),
        "wide": odd_pieces + picture(64, 2, RGB),
        "tall": odd_pieces + picture(1, 32, RGBA),
        "short_data": whole_pieces + picture(8, 8, RGB)[:-40],
        "too_much_data": whole_pieces + picture(8, 8, PALETTE, more_rows=3),
        "too_much_data_in_pieces": odd_pieces + picture(8, 8, RGBA, data_chunks=4, more_rows=3),
        "no_width": whole_pieces + SIGNATURE + header(0, 8, RGB) + chunk(b"IDAT", rows(8, 8, RGB)),
        "no_height": whole_pieces + SIGNATURE + header(8, 0, RGB) + chunk(b"IDAT", rows(8, 8, RGB)),
        "width_below_zero": whole_pieces + SIGNATURE + header(NEGATIVE, 8, RGB) + chunk(b"IDAT", rows(8, 8, RGB)),
        "unknown_kind": whole_pieces + SIGNATURE + header(8, 8, GREY) + chunk(b"IDAT", rows(8, 8, PALETTE)),
        "palette_cut_off": whole_pieces + picture(8, 8, PALETTE, palette_bytes=CUT_OFF_PALETTE),
        "sixteen_bits": whole_pieces + SIGNATURE + header(8, 8, RGB, bits=16) + chunk(b"IEND", b""),
        "interlaced": whole_pieces + SIGNATURE + header(8, 8, RGB, interlaced=1) + chunk(b"IEND", b""),
        "no_picture": whole_pieces + b"not a picture",
        "huge": whole_pieces + SIGNATURE + header(4096, 4096, RGBA) + chunk(b"IEND", b""),
        "chunk_past_the_end": whole_pieces + SIGNATURE + header(8, 8, RGB) + struct.pack(">I", 0xFFFFFFFF) + b"IDAT",
    }


def main() -> None:
    out = pathlib.Path(__file__).resolve().parent / "corpus" / "tile_rows"
    out.mkdir(parents=True, exist_ok=True)
    for name, data in inputs().items():
        (out / name).write_bytes(data)
    print(f"{len(inputs())} inputs in {out}")


if __name__ == "__main__":
    main()

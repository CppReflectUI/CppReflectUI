#!/usr/bin/env python3
"""The screens a manual shows, as sheets of pictures: what `manual.py sheet` writes.

A person opens the manual's HTML page. An agent cannot, but it can read a picture, so the rows of screens of
the page are laid out as they stand in it, a row of the page as a row of the sheet, and the tool says which
line of the page each row is and which pictures it holds. A long manual is several sheets.

Reads PNG files of 8 bits a channel, RGB or RGBA, not interlaced, as CppReflectUI and its tools write them.
"""
import pathlib
import struct
import sys
import zlib

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import scenario_report as report  # noqa: E402  the chunks of a PNG file are read and written as that tool does

ROWS_ON_A_SHEET = 6  # rows of four screens of a watch stay readable in one picture
GAP = 8  # pixels of paper between two screens and around the sheet
PAPER = bytes((214, 214, 222, 255))  # a grey that a white screen and a black one both stand out from
RGBA = 4
HEAD = ">IIBBBBB"  # width, height, bits, colour type, compression, filter, interlace
EIGHT_BITS = 8
CHANNELS = {2: 3, 6: 4}  # colour type: RGB, RGBA
OPAQUE = 255
BYTE = 256


def paeth(left, up, corner):
    guess = left + up - corner
    near = (abs(guess - left), abs(guess - up), abs(guess - corner))
    return (left, up, corner)[near.index(min(near))]


# What a filter of PNG adds to a byte, from the byte to its left, the one above and the one above left.
FILTERS = (
    lambda left, up, corner: 0,
    lambda left, up, corner: left,
    lambda left, up, corner: up,
    lambda left, up, corner: (left + up) // 2,
    paeth,
)


def unfiltered(line, kind, above, step):
    """One line of a picture without its filter. `above` is the line before it, `step` the bytes of a pixel."""
    if kind == 0:
        return bytes(line)
    add, out = FILTERS[kind], bytearray(line)
    for at, value in enumerate(line):
        left = out[at - step] if at >= step else 0
        corner = above[at - step] if at >= step else 0
        out[at] = (value + add(left, above[at], corner)) % BYTE
    return bytes(out)


def as_rgba(line, channels):
    if channels == RGBA:
        return line
    return b"".join(line[at:at + channels] + bytes((OPAQUE,)) for at in range(0, len(line), channels))


def head_of(file):
    """A PNG file's chunks, its width, its height and the bytes of a pixel. Raises ValueError for a file
    this tool cannot read."""
    if not file.startswith(report.PNG_SIGNATURE):
        raise ValueError("it is no PNG file")
    chunks = list(report.png_chunks(file))
    if not chunks or chunks[0][0] != report.PNG_HEAD:
        raise ValueError("it has no head")
    width, height, bits, colour, _, _, interlaced = struct.unpack(HEAD, chunks[0][1])
    if bits != EIGHT_BITS or colour not in CHANNELS or interlaced:
        raise ValueError("it is not 8 bits of RGB or RGBA without interlace")
    return chunks, width, height, CHANNELS[colour]


def unpacked(chunks, stride, height):
    """The picture data of the chunks: `height` lines of a filter's number and `stride` bytes."""
    try:
        data = zlib.decompress(b"".join(part for kind, part in chunks if kind == report.PNG_DATA))
    except zlib.error as error:
        raise ValueError("its data cannot be unpacked") from error
    whole = stride + 1
    if len(data) != whole * height or any(data[y * whole] >= len(FILTERS) for y in range(height)):
        raise ValueError("its data is not its size")
    return [(data[y * whole], data[y * whole + 1:(y + 1) * whole]) for y in range(height)]


def pixels_of(file):
    """A PNG file as (width, height, its lines of RGBA). Raises ValueError for a file this tool cannot read."""
    chunks, width, height, channels = head_of(file)
    lines, above = [], bytes(width * channels)
    for kind, line in unpacked(chunks, width * channels, height):
        above = unfiltered(line, kind, above, channels)
        lines.append(as_rgba(above, channels))
    return width, height, lines


def png_of(width, lines):
    """Lines of RGBA as a PNG file."""
    head = struct.pack(HEAD, width, len(lines), EIGHT_BITS, 6, 0, 0, 0)
    data = zlib.compress(b"".join(b"\x00" + line for line in lines), report.SMALLEST)
    return report.PNG_SIGNATURE + b"".join(
        report.png_chunk(kind, part) for kind, part in ((report.PNG_HEAD, head), (report.PNG_DATA, data),
                                                         (report.PNG_END, b"")))


def cells_of(line, picture):
    """What each cell of a line shows: a file's name, or None for a cell with no picture. A line of a table
    keeps its cells' places, so that a step whose screen stayed as before leaves a gap on the sheet."""
    if not line.lstrip().startswith("|"):
        return picture.findall(line)
    cells = line.strip().strip("|").split("|")
    return [found.group(1) if (found := picture.search(cell)) else None for cell in cells]


def rows_of(lines, picture):
    """The rows of screens of a page: (the line's number from 1, what its cells show), for each line that
    shows a picture. `picture` matches a file's name."""
    rows = []
    for number, line in enumerate(lines, start=1):
        files = cells_of(line, picture)
        if any(files):
            rows.append((number, files))
    return rows


NO_PICTURE = (0, 0, [])  # a cell of paper alone
GAP_SAID = "-"  # how a cell with no picture is said in a row's line


def cell_lines(picture, width, height):
    """A picture's lines on a cell of paper `width` by `height`."""
    own_width, own_height, lines = picture
    blank = PAPER * width
    return [lines[y] + PAPER * (width - own_width) if y < own_height else blank for y in range(height)]


def sheet_of(rows, pictures):
    """One sheet: the pictures of `rows` laid out as the rows stand. `pictures` maps a file's name to what
    pixels_of gave. Returns (width, lines)."""
    width = max(picture[0] for picture in pictures.values())
    height = max(picture[1] for picture in pictures.values())
    across = max(len(files) for _, files in rows)
    sheet_width = GAP + across * (width + GAP)
    between, lines = PAPER * GAP, [PAPER * sheet_width] * GAP
    for _, files in rows:
        cells = [cell_lines(pictures.get(file, NO_PICTURE), width, height) for file in files]
        rest = PAPER * ((across - len(files)) * (width + GAP))
        lines += [between + b"".join(cell[y] + between for cell in cells) + rest for y in range(height)]
        lines += [PAPER * sheet_width] * GAP
    return sheet_width, lines


def sheet_files(out, count):
    """The files of `count` sheets: `out` itself for one, and <name>-1.png, <name>-2.png for more."""
    out = pathlib.Path(out)
    if count == 1:
        return [out]
    return [out.with_name(f"{out.stem}-{number}{out.suffix}") for number in range(1, count + 1)]


def read_pictures(folder, rows):
    """The pictures the rows show, read once each: (name to pixels, the problems)."""
    pictures, problems = {}, []
    for file in sorted({file for _, files in rows for file in files if file}):
        try:
            pictures[file] = pixels_of((folder / file).read_bytes())
        except (OSError, ValueError) as error:
            problems.append(f"the picture {file} cannot be shown: {error}")
    return pictures, problems


def written(page, folder, out, picture, say):
    """Writes the sheets of the page's screens and says what each row is. Returns the problems."""
    rows = rows_of(pathlib.Path(page).read_text(encoding="utf-8").splitlines(), picture)
    if not rows:
        return ["the page shows no picture: run `sync` first"]
    pictures, problems = read_pictures(folder, rows)
    if problems:
        return problems
    sheets = [rows[at:at + ROWS_ON_A_SHEET] for at in range(0, len(rows), ROWS_ON_A_SHEET)]
    for file, sheet in zip(sheet_files(out, len(sheets)), sheets):
        file.write_bytes(png_of(*sheet_of(sheet, pictures)))
        say(f"{file}")
        for place, (number, files) in enumerate(sheet, start=1):
            say(f"  row {place}: line {number} of the page: {' '.join(file or GAP_SAID for file in files)}")
    return []

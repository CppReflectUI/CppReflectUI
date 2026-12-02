#!/usr/bin/env python3
"""Writes the pictures and the token excerpts of site/design.html from the real token files.

    python3 tools/design_page.py           writes the regions into site/design.html
    python3 tools/design_page.py --check   fails when the page is not what the token files say

Each piece of a design system on the page has three parts: how it looks, how it is written in the
token file, and how it is used in code. The first two are written here, from the files themselves,
so they cannot drift: a swatch is a colour token, a bar is a dimension token, an easing curve is the
four numbers of a cubicBezier token. The third part is a part of a built file, which
tools/docs.py sync writes.

A region of the page is the text between `<!-- design:NAME -->` and `<!-- /design:NAME -->`.
Uses the standard library only.
"""

import argparse
import html
import json
import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
PAGE = ROOT / "site" / "design.html"
SIGNAL = ROOT / "include" / "crui" / "signal"
PAPER = ROOT / "examples" / "theme" / "tokens.json"
COFFEE = ROOT / "examples" / "coffee" / "7-service" / "design" / "tokens.json"

# ---- how the pictures are laid out: named, so that no number is bare ------------------------

LUMA_SPLIT = 0.5        # a swatch's label is dark above this luminance, light below it
SPACE_BAR_SCALE = 4     # a bar of a spacing scale is this many times its token's pixels wide
BUTTON_TEXT_W = 56      # the label of the drawn button, in px
BUTTON_TEXT_H = 20      # and its line
BUTTON_MARGIN = 28      # room around the button in its picture, for the dimension lines
GUIDE_TICK = 4          # the end of a dimension line
RING_RADIUS = 34        # the ring of the stroke picture, in px
RING_SWEEP = 0.72       # how much of the ring is filled
TYPE_SAMPLE = "120 km/h"
TYPE_SHOWN = ("numeral-l", "numeral-m", "title", "label", "body", "caption")
CURVE_BOX = 100         # the square a cubicBezier curve is drawn in
CURVE_PAD = 8
DURATION_BAR = 240      # the width of the longest duration bar, in px
SCREEN_W, SCREEN_H = 320, 200
CARD_W, CARD_H = 160, 110
MODES_SHOWN = ("ground", "surface", "reading", "muted", "active", "on-active", "alarm")
CHANGED_TOKEN = "color.active"
CHANGED_TO = "#ff7a1a"


def load(path):
    return json.loads(pathlib.Path(path).read_text(encoding="utf-8"))


def walk(doc, dotted):
    node = doc
    for part in dotted.split("."):
        node = node[part]
    return node


def value(doc, dotted):
    return walk(doc, dotted)["$value"]


def members(group):
    return {k: v for k, v in group.items() if not k.startswith("$")}


def hex_of(color):
    return color["hex"] if isinstance(color, dict) else color


def px_of(dimension):
    return dimension["value"]


def resolve(docs, text):
    """A token value, with an alias ("{color.surface}") looked up in each document in turn."""
    while isinstance(text, str) and text.startswith("{") and text.endswith("}"):
        for doc in docs:
            try:
                text = value(doc, text[1:-1])
                break
            except KeyError:
                continue
        else:
            raise KeyError(text)
    return text


def luminance(hex_color):
    r, g, b = (int(hex_color[i:i + 2], 16) / 255 for i in (1, 3, 5))
    return 0.2126 * r + 0.7152 * g + 0.0722 * b


def e(text):
    return html.escape(str(text), quote=True)


# ---- the token excerpts -----------------------------------------------------------------------

def compact(node):
    return json.dumps(node, separators=(", ", ": "), ensure_ascii=False)


def excerpt(doc, picks):
    """The JSON text of some tokens of a file: `picks` is a list of (group, [names]) pairs, a name
    with a dot being a nested one. A token is written on one line, as the files of the repository do."""
    lines = ["{"]
    groups = []
    for group, names in picks:
        body = [f'    "{n}": {compact(walk(doc[group], n))}' for n in names]
        kind = doc[group].get("$type")
        head = [f'    "$type": "{kind}"'] if kind else []
        groups.append(f'  "{group}": {{\n' + ",\n".join(head + body) + "\n  }")
    lines.append(",\n".join(groups))
    lines.append("}")
    return "\n".join(lines)


JSON_TOKEN = re.compile(r'(?P<k>"(?:\\.|[^"\\])*"(?=\s*:))|(?P<s>"(?:\\.|[^"\\])*")|(?P<n>-?\d+(?:\.\d+)?)')


def highlight(text):
    out, at = [], 0
    for m in JSON_TOKEN.finditer(text):
        out.append(html.escape(text[at:m.start()]))
        cls = "t" if m.lastgroup == "k" else m.lastgroup
        out.append(f'<span class="{cls}">{html.escape(m.group(0))}</span>')
        at = m.end()
    return "".join(out) + html.escape(text[at:])


def json_figure(path, text):
    name = pathlib.Path(path).relative_to(ROOT).as_posix()
    return (f'<figure class="code"><figcaption><span>{e(name)}</span><span>JSON</span></figcaption>\n'
            f'<pre tabindex="0"><code>{highlight(text)}</code></pre></figure>')


# ---- the pictures -----------------------------------------------------------------------------

def swatches(doc, names):
    cells = []
    for name in names:
        hx = hex_of(value(doc, f"color.{name}"))
        label = "ink" if luminance(hx) < LUMA_SPLIT else "paper"
        cells.append(f'<li data-token="color.{e(name)}" style="--c:{hx}"><i data-on="{label}"></i>'
                     f'<b>{e(name)}</b><code>{hx}</code></li>')
    return '<ul class="tok-swatches">' + "".join(cells) + "</ul>"


def svg(width, height, body, label):
    return (f'<svg viewBox="0 0 {width} {height}" role="img" aria-label="{e(label)}" '
            f'xmlns="http://www.w3.org/2000/svg">{body}</svg>')


def space_scale(doc, names):
    """Bars as wide as the tokens: the pixels of a spacing token, times a scale."""
    rows = []
    for name in names:
        n = px_of(value(doc, f"space.{name}"))
        rows.append(f'<li data-token="space.{e(name)}"><code>space.{e(name)}</code>'
                    f'<i style="width:{n * SPACE_BAR_SCALE}px"></i><b>{n} px</b></li>')
    return '<ul class="scale">' + "".join(rows) + "</ul>"


def button_picture(doc):
    """A button drawn from the tokens: its colours, its padding, its radius."""
    fill, ink = hex_of(value(doc, "color.accent")), hex_of(value(doc, "color.on-accent"))
    paper = hex_of(value(doc, "color.paper"))
    px_x, px_y = px_of(value(doc, "space.button-x")), px_of(value(doc, "space.button-y"))
    radius = px_of(value(doc, "radius.button"))
    w, h = BUTTON_TEXT_W + 2 * px_x, BUTTON_TEXT_H + 2 * px_y
    full_w, full_h = w + 2 * BUTTON_MARGIN, h + 2 * BUTTON_MARGIN
    x0, y0 = BUTTON_MARGIN, BUTTON_MARGIN
    guide = hex_of(value(doc, "color.ink"))
    body = [
        f'<rect width="{full_w}" height="{full_h}" fill="{paper}" data-token="color.paper"/>',
        f'<rect x="{x0}" y="{y0}" width="{w}" height="{h}" rx="{radius}" fill="{fill}" data-token="color.accent"/>',
        f'<text x="{x0 + w / 2}" y="{y0 + h / 2 + 5}" text-anchor="middle" fill="{ink}" '
        f'font-family="Barlow, sans-serif" font-size="16" data-token="color.on-accent">Charge</text>',
        f'<path d="M{x0} {y0 + h + GUIDE_TICK * 2}h{px_x}M{x0} {y0 + h + GUIDE_TICK}v{GUIDE_TICK * 2}'
        f'M{x0 + px_x} {y0 + h + GUIDE_TICK}v{GUIDE_TICK * 2}" stroke="{guide}" fill="none" data-token="space.button-x"/>',
        f'<text x="{x0 + px_x / 2}" y="{y0 + h + GUIDE_TICK * 5}" text-anchor="middle" fill="{guide}" font-size="11">{px_x}</text>',
        f'<path d="M{x0 - GUIDE_TICK * 2} {y0}v{px_y}M{x0 - GUIDE_TICK * 3} {y0}h{GUIDE_TICK * 2}'
        f'M{x0 - GUIDE_TICK * 3} {y0 + px_y}h{GUIDE_TICK * 2}" stroke="{guide}" fill="none" data-token="space.button-y"/>',
        f'<text x="{x0 - GUIDE_TICK * 3}" y="{y0 + px_y / 2 + 4}" text-anchor="end" fill="{guide}" font-size="11">{px_y}</text>',
    ]
    return svg(full_w, full_h, "".join(body), "A button drawn from the tokens, with its padding marked")


def radius_pair(paper, signal):
    """The same square with the corner of two design systems."""
    cells = []
    for name, doc, token in (("Paper", paper, "radius.button"), ("Signal", signal, "radius.0")):
        n = px_of(value(doc, token))
        cells.append(f'<li data-token="{token}"><i style="border-radius:{n}px"></i>'
                     f'<b>{name}</b><code>{token} {n} px</code></li>')
    return '<ul class="corners">' + "".join(cells) + "</ul>"


def ring_picture(doc):
    """A ring as wide as stroke.ring, in the colours of the theme."""
    width = px_of(value(doc, "stroke.ring"))
    track, bar = hex_of(value(doc, "color.rule")), hex_of(value(doc, "color.accent"))
    size = 2 * (RING_RADIUS + width)
    circ = 2 * 3.14159265 * RING_RADIUS
    c = size / 2
    body = (f'<circle cx="{c}" cy="{c}" r="{RING_RADIUS}" fill="none" stroke="{track}" stroke-width="{width}" '
            f'data-token="color.rule"/>'
            f'<circle cx="{c}" cy="{c}" r="{RING_RADIUS}" fill="none" stroke="{bar}" stroke-width="{width}" '
            f'stroke-dasharray="{circ * RING_SWEEP:.1f} {circ:.1f}" transform="rotate(-90 {c} {c})" '
            f'data-token="stroke.ring"/>')
    return svg(size, size, body, f"A ring {width} px wide")


def specimen(type_doc):
    fonts = {k: v["$value"] for k, v in members(type_doc["font"]).items()}
    rows = []
    for name in TYPE_SHOWN:
        t = value(type_doc, f"text.{name}")
        family = fonts[t["fontFamily"][6:-1]] if t["fontFamily"].startswith("{font.") else t["fontFamily"]
        size = px_of(t["fontSize"])
        rows.append(
            f'<li data-token="text.{e(name)}"><code>text.{e(name)}</code>'
            f'<span style="font-family:\'{e(family)}\',sans-serif;font-size:{size}px;font-weight:{t["fontWeight"]};'
            f'letter-spacing:{px_of(t["letterSpacing"])}px;line-height:{t["lineHeight"]}">{e(TYPE_SAMPLE)}</span>'
            f'<b>{e(family)} {size} px, {t["fontWeight"]}</b></li>')
    return '<ul class="specimen">' + "".join(rows) + "</ul>"


def bezier_path(points):
    x1, y1, x2, y2 = points
    s = CURVE_BOX
    pt = lambda x, y: f"{CURVE_PAD + x * s:g} {CURVE_PAD + (1 - y) * s:g}"
    return f"M{pt(0, 0)}C{pt(x1, y1)} {pt(x2, y2)} {pt(1, 1)}"


def easing_picture(motion, name):
    pts = value(motion, f"ease.{name}")
    ys = [0, 1, pts[1], pts[3]]
    top = CURVE_PAD + (1 - max(ys)) * CURVE_BOX
    bottom = CURVE_PAD + (1 - min(ys)) * CURVE_BOX + CURVE_PAD
    s = CURVE_BOX
    body = (f'<path d="M{CURVE_PAD} {CURVE_PAD + s}H{CURVE_PAD + s}M{CURVE_PAD} {CURVE_PAD}V{CURVE_PAD + s}" '
            f'class="axis"/><path d="{bezier_path(pts)}" class="curve" data-token="ease.{e(name)}"/>')
    box_h = max(bottom, CURVE_PAD + s + CURVE_PAD) - min(top, 0)
    return (f'<figure data-token="ease.{e(name)}">' +
            svg(CURVE_BOX + 2 * CURVE_PAD, box_h, f'<g transform="translate(0 {-min(top, 0)})">{body}</g>',
                f"The curve ease.{name}") + f'<figcaption><code>ease.{e(name)}</code> {e(compact(pts))}</figcaption></figure>')


def motion_picture(motion):
    curves = "".join(easing_picture(motion, n) for n in members(motion["ease"]))
    longest = max(px_of(v["$value"]) for v in members(motion["duration"]).values())
    bars = "".join(
        f'<li data-token="duration.{e(n)}"><code>duration.{e(n)}</code>'
        f'<i style="width:{DURATION_BAR * px_of(v["$value"]) / longest:g}px"></i><b>{px_of(v["$value"])} ms</b></li>'
        for n, v in members(motion["duration"]).items())
    return f'<div class="curves">{curves}</div><ul class="scale durations">{bars}</ul>'


def card(doc, label):
    """A device screen of one mode, drawn from the tokens of its file."""
    c = lambda n: hex_of(value(doc, f"color.{n}"))
    g, s, rd, mu, ac, on, al = (c(n) for n in MODES_SHOWN)
    pad = 12
    body = [
        f'<rect width="{CARD_W}" height="{CARD_H}" fill="{g}" data-token="color.ground"/>',
        f'<text x="{pad}" y="{pad + 14}" fill="{rd}" font-family="Barlow Condensed, sans-serif" font-weight="700" '
        f'font-size="18" data-token="color.reading">Speed</text>',
        f'<text x="{pad}" y="{pad + 30}" fill="{mu}" font-family="Barlow, sans-serif" font-size="11" '
        f'data-token="color.muted">km/h</text>',
        f'<rect x="{pad}" y="{pad + 42}" width="{CARD_W - 2 * pad}" height="22" fill="{s}" data-token="color.surface"/>',
        f'<rect x="{pad}" y="{pad + 70}" width="64" height="22" fill="{ac}" data-token="color.active"/>',
        f'<text x="{pad + 32}" y="{pad + 85}" text-anchor="middle" fill="{on}" font-family="Barlow, sans-serif" '
        f'font-weight="500" font-size="11" data-token="color.on-active">Reset</text>',
        f'<rect x="{pad + 76}" y="{pad + 70}" width="{CARD_W - 2 * pad - 76}" height="22" fill="{al}" '
        f'data-token="color.alarm"/>',
    ]
    return f'<figure>{svg(CARD_W, CARD_H, "".join(body), label)}<figcaption>{e(label)}</figcaption></figure>'


def modes_picture(day, dark):
    return f'<div class="pair">{card(day, "day.json")}{card(dark, "dark.json")}</div>'


def alias_chain(project, signal_day, signal_dark):
    docs = [project]
    rows = []
    for label, path in (("tile.bg_color", "tile.bg_color"), ("tile.text_color", "tile.text_color"),
                        ("tile.checked.bg_color", "tile.checked.bg_color"),
                        ("tile.checked.text_color", "tile.checked.text_color")):
        alias = value(project, path)
        d = hex_of(resolve([signal_day], alias))
        n = hex_of(resolve([signal_dark], alias))
        rows.append(f'<li data-token="{e(path)}"><code>{e(label)}</code><span class="arrow">&rarr;</span>'
                    f'<code>{e(alias)}</code><span class="arrow">&rarr;</span>'
                    f'<i style="--c:{d}" title="day"></i><code>{d}</code><i style="--c:{n}" title="dark"></i><code>{n}</code></li>')
    return '<ul class="chain">' + "".join(rows) + "</ul>"


def tile_svg(project, signal, checked, label):
    key = "tile.checked." if checked else "tile."
    bg = hex_of(resolve([signal], value(project, key + "bg_color")))
    fg = hex_of(resolve([signal], value(project, key + "text_color")))
    w, h = 140, 56
    body = (f'<rect width="{w}" height="{h}" fill="{bg}" data-token="{key}bg_color"/>'
            f'<text x="14" y="26" fill="{fg}" font-family="Barlow, sans-serif" font-weight="700" font-size="14" '
            f'data-token="{key}text_color">ESPRESSO</text>'
            f'<text x="14" y="46" fill="{fg}" font-family="Barlow Condensed, sans-serif" font-weight="700" '
            f'font-size="20" data-token="{key}text_color">2.20 &euro;</text>')
    return f'<figure>{svg(w, h, body, label)}<figcaption>{e(label)}</figcaption></figure>'


def looks_picture(project, signal):
    return ('<div class="pair">' + tile_svg(project, signal, False, "look tile") +
            tile_svg(project, signal, True, "look tile, checked") + "</div>")


# ---- one change, everywhere -------------------------------------------------------------------

def with_token(doc, dotted, hex_color):
    """A copy of the file with one colour token changed."""
    out = json.loads(json.dumps(doc))
    group, name = dotted.split(".")
    token = out[group][name]["$value"]
    token["hex"] = hex_color
    token["components"] = [round(int(hex_color[i:i + 2], 16) / 255, 4) for i in (1, 3, 5)]
    return out


def scene(doc, label):
    """A device screen made of tokens: every colour in it names its token in data-token."""
    c = lambda n: hex_of(value(doc, f"color.{n}"))
    g, s, rd, ac, on = c("ground"), c("surface"), c("reading"), c("active"), c("on-active")
    pad = 16
    third = (SCREEN_W - 4 * pad) // 3
    tiles = []
    for i, name in enumerate(("Espresso", "Lungo", "Latte")):
        x = pad + i * (third + pad)
        checked = i == 0
        fill, ink, tok_f, tok_i = (ac, on, "color.active", "color.on-active") if checked else (s, rd, "color.surface", "color.reading")
        tiles.append(f'<rect x="{x}" y="{pad + 36}" width="{third}" height="52" fill="{fill}" data-token="{tok_f}"/>'
                     f'<text x="{x + 8}" y="{pad + 66}" fill="{ink}" font-family="Barlow, sans-serif" font-weight="700" '
                     f'font-size="12" data-token="{tok_i}">{name}</text>')
    body = [
        f'<rect width="{SCREEN_W}" height="{SCREEN_H}" fill="{g}" data-token="color.ground"/>',
        f'<text x="{pad}" y="{pad + 16}" fill="{rd}" font-family="Barlow Condensed, sans-serif" font-weight="700" '
        f'font-size="22" data-token="color.reading">CHOOSE A DRINK</text>',
        "".join(tiles),
        f'<rect x="{pad}" y="{pad + 108}" width="120" height="40" fill="{ac}" data-token="color.active"/>',
        f'<text x="{pad + 60}" y="{pad + 133}" text-anchor="middle" fill="{on}" font-family="Barlow Condensed, sans-serif" '
        f'font-weight="700" font-size="16" data-token="color.on-active">NEXT</text>',
        f'<circle cx="{SCREEN_W - pad - 30}" cy="{pad + 128}" r="22" fill="none" stroke="{s}" stroke-width="8" '
        f'data-token="color.surface"/>'
        f'<circle cx="{SCREEN_W - pad - 30}" cy="{pad + 128}" r="22" fill="none" stroke="{ac}" stroke-width="8" '
        f'stroke-dasharray="100 200" transform="rotate(-90 {SCREEN_W - pad - 30} {pad + 128})" data-token="color.active"/>',
    ]
    return svg(SCREEN_W, SCREEN_H, "".join(body), label)


def change_pictures(dark):
    after = with_token(dark, CHANGED_TOKEN, CHANGED_TO)
    return (f'<figure>{scene(dark, "Before: color.active is Signal dark’s")}<figcaption>Before</figcaption></figure>'
            f'<figure>{scene(after, "After: color.active changed")}<figcaption>After: one token</figcaption></figure>')


def change_json(dark):
    group, name = CHANGED_TOKEN.split(".")
    after = with_token(dark, CHANGED_TOKEN, CHANGED_TO)
    old = f'    "{name}": {compact(dark[group][name])}'
    new = f'    "{name}": {compact(after[group][name])}'
    text = f'  "{group}": {{\n-{old[1:]}\n+{new[1:]}\n  }}'
    return text


# ---- the regions of the page ------------------------------------------------------------------

def regions():
    day, dark = load(SIGNAL / "day.json"), load(SIGNAL / "dark.json")
    motion, kind = load(SIGNAL / "motion.json"), load(SIGNAL / "type.json")
    paper, coffee = load(PAPER), load(COFFEE)
    day_names = list(members(paper["color"]))
    return {
        "colour-visual": swatches(paper, day_names),
        "colour-json": json_figure(PAPER, excerpt(paper, [("color", day_names)])),
        "space-visual": space_scale(paper, list(members(paper["space"]))[1:]) + button_picture(paper),
        "space-json": json_figure(PAPER, excerpt(paper, [("space", list(members(paper["space"]))[1:])])),
        "radius-visual": radius_pair(paper, day) + ring_picture(paper),
        "radius-json": json_figure(PAPER, excerpt(paper, [("radius", ["button"]), ("stroke", ["ring"])])),
        "type-visual": specimen(kind),
        "type-json": json_figure(SIGNAL / "type.json", excerpt(kind, [("font", list(members(kind["font"]))),
                                                                     ("text", ["numeral-l", "title", "body"])])),
        "motion-visual": motion_picture(motion),
        "motion-json": json_figure(SIGNAL / "motion.json", excerpt(motion, [("duration", list(members(motion["duration"]))),
                                                                          ("ease", list(members(motion["ease"])))])),
        "modes-visual": modes_picture(day, dark),
        "modes-json": json_figure(SIGNAL / "dark.json", excerpt(dark, [("color", ["ground", "surface", "reading", "active", "on-active"])])),
        "aliases-visual": alias_chain(coffee, day, dark),
        "aliases-json": json_figure(COFFEE, excerpt(coffee, [("tile", ["bg_color", "text_color", "checked.bg_color", "checked.text_color"])])),
        "looks-visual": looks_picture(coffee, day),
        "looks-json": json_figure(COFFEE, excerpt(coffee, [("tile", ["bg_color", "text_color", "pad_left", "checked.bg_color", "checked.text_color"])])),
        "change-pictures": change_pictures(dark),
        "change-json": f'<pre tabindex="0"><code>{highlight(change_json(dark))}</code></pre>',
    }


MARK = re.compile(r"(<!-- design:([\w-]+) -->)(.*?)(<!-- /design:\2 -->)", re.S)


def render(page_text, found=None):
    found = regions() if found is None else found
    names = {m.group(2) for m in MARK.finditer(page_text)}
    missing = sorted(set(found) - names)
    if missing:
        sys.exit(f"design_page: site/design.html has no region for {', '.join(missing)}: add "
                 "`<!-- design:NAME --><!-- /design:NAME -->` where it goes")
    return MARK.sub(lambda m: f"{m.group(1)}\n{found[m.group(2)]}\n{m.group(4)}" if m.group(2) in found else m.group(0),
                    page_text)


def main(arguments):
    parser = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    parser.add_argument("--check", action="store_true", help="fail when the page differs from the token files")
    options = parser.parse_args(arguments)
    text = PAGE.read_text(encoding="utf-8")
    fresh = render(text)
    if fresh == text:
        print("design_page: site/design.html is what the token files say")
        return 0
    if options.check:
        print("design_page: site/design.html differs from the token files: run python3 tools/design_page.py")
        return 1
    PAGE.write_text(fresh, encoding="utf-8")
    print("design_page: wrote site/design.html")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))

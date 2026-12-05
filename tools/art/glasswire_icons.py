#!/usr/bin/env python3
# ReImagined (GW-6): draws the Glasswire theme's button icons.
#
# Every icon is drawn from scratch here (no original art is used), at 8x and
# scaled down for clean edges, then written as uncompressed RGB TIFF at the
# same pixel size as the original file it replaces, so screen layouts do not
# move. The game picks these up through Options::ThemeFilename, which falls
# back to graphics/ for any file a theme does not ship.
#
#   python3 tools/art/glasswire_icons.py            # writes uplink/content/glasswire/
#   python3 tools/art/glasswire_icons.py --sheet x.png   # also writes a preview sheet
#
# Needs Pillow.

import argparse
import math
import os
import sys

from PIL import Image, ImageDraw, ImageFilter, ImageFont

SS = 8  # supersampling factor

# Palette from the B+ "Glasswire Classic" mockup.
BTN_TOP = (0x2A, 0x48, 0xE0)
BTN_BOTTOM = (0x0A, 0x16, 0x90)
BTN_BORDER = (0x7C, 0x96, 0xFF)
GLYPH = (0xE8, 0xED, 0xFF)
TEAL_TOP = (0x59, 0xD6, 0xD0)
TEAL_BOTTOM = (0x12, 0x80, 0x7E)
TEAL_BORDER = (0xA9, 0xF3, 0xEE)
BACKGROUND = (0x00, 0x01, 0x08)


def mix(a, b, t):
    return tuple(int(round(a[i] + (b[i] - a[i]) * t)) for i in range(3))


def lighten(c, t):
    return mix(c, (255, 255, 255), t)


def darken(c, t):
    return mix(c, (0, 0, 0), t)


STATES = {
    # state: (top, bottom, border, glyph, highlight line alpha)
    "": (BTN_TOP, BTN_BOTTOM, BTN_BORDER, GLYPH, 0.25),
    "_h": (lighten(BTN_TOP, 0.18), lighten(BTN_BOTTOM, 0.12), lighten(BTN_BORDER, 0.35), (255, 255, 255), 0.40),
    "_c": (darken(BTN_BOTTOM, 0.15), lighten(BTN_TOP, 0.05), (255, 255, 255), (255, 255, 255), 0.10),
}

TEAL_STATES = {
    "": (TEAL_TOP, TEAL_BOTTOM, TEAL_BORDER),
    "_h": ((0xB8, 0xFF, 0xFA), (0x2C, 0xC5, 0xC0), (255, 255, 255)),
    "_c": ((0x2C, 0xC5, 0xC0), (0x0A, 0x60, 0x5E), (255, 255, 255)),
}


def vgradient(draw, box, top, bottom):
    x0, y0, x1, y1 = box
    h = max(1, y1 - y0)
    for y in range(y0, y1):
        draw.line([(x0, y), (x1 - 1, y)], fill=mix(top, bottom, (y - y0) / h))


def button_base(w, h, state, top=None, bottom=None, border=None):
    """A glass button face: vertical gradient, 1 px border, top highlight."""
    t, b, br, _, hl = STATES[state]
    top = top or t
    bottom = bottom or b
    border = border or br
    W, H = w * SS, h * SS
    im = Image.new("RGB", (W, H), BACKGROUND)
    d = ImageDraw.Draw(im)
    vgradient(d, (0, 0, W, H), top, bottom)
    # inset top highlight
    d.rectangle([SS, SS, W - SS - 1, SS + SS // 2], fill=mix(top, (255, 255, 255), hl))
    # border, 1 output pixel wide
    d.rectangle([0, 0, W - 1, H - 1], outline=border, width=SS)
    return im, d


class Pen:
    """Draws in unit coordinates (0..1 across the icon's inner area)."""

    def __init__(self, draw, w, h, colour, pad=0.22):
        self.d = draw
        self.colour = colour
        self.ox = w * SS * pad
        self.oy = h * SS * pad
        self.sx = w * SS * (1 - 2 * pad)
        self.sy = h * SS * (1 - 2 * pad)
        self.unit = min(self.sx, self.sy)

    def p(self, x, y):
        return (self.ox + x * self.sx, self.oy + y * self.sy)

    def width(self, wpx):
        return max(1, int(round(wpx * SS)))

    def line(self, pts, w=1.3, colour=None):
        pts = [self.p(*q) for q in pts]
        lw = self.width(w)
        self.d.line(pts, fill=colour or self.colour, width=lw, joint="curve")
        r = lw / 2
        for (x, y) in (pts[0], pts[-1]):
            self.d.ellipse([x - r, y - r, x + r, y + r], fill=colour or self.colour)

    def poly(self, pts, colour=None, outline=None, w=1.0):
        pts = [self.p(*q) for q in pts]
        self.d.polygon(pts, fill=colour if colour is not None else self.colour,
                       outline=outline, width=self.width(w) if outline else 0)

    def rect(self, x0, y0, x1, y1, w=1.2, fill=None, colour=None):
        a, b = self.p(x0, y0), self.p(x1, y1)
        self.d.rectangle([a, b], outline=colour or self.colour, width=self.width(w), fill=fill)

    def frect(self, x0, y0, x1, y1, colour=None):
        a, b = self.p(x0, y0), self.p(x1, y1)
        self.d.rectangle([a, b], fill=colour or self.colour)

    def circle(self, cx, cy, r, w=1.2, fill=None, colour=None):
        x, y = self.p(cx, cy)
        rr = r * self.unit
        self.d.ellipse([x - rr, y - rr, x + rr, y + rr], outline=colour or self.colour,
                       width=self.width(w), fill=fill)

    def arc(self, cx, cy, r, a0, a1, w=1.2, colour=None):
        x, y = self.p(cx, cy)
        rr = r * self.unit
        self.d.arc([x - rr, y - rr, x + rr, y + rr], a0, a1, fill=colour or self.colour, width=self.width(w))


# ---- glyphs -----------------------------------------------------------------

def g_close(pen):
    pen.line([(0.1, 0.1), (0.9, 0.9)], 1.4)
    pen.line([(0.9, 0.1), (0.1, 0.9)], 1.4)


def g_add(pen):
    pen.line([(0.5, 0.05), (0.5, 0.95)], 1.4)
    pen.line([(0.05, 0.5), (0.95, 0.5)], 1.4)


def g_back(pen):
    pen.line([(0.65, 0.05), (0.2, 0.5), (0.65, 0.95)], 1.4)


def g_up(pen):
    pen.poly([(0.5, 0.15), (0.95, 0.85), (0.05, 0.85)])


def g_down(pen):
    pen.poly([(0.05, 0.15), (0.95, 0.15), (0.5, 0.85)])


def g_link(pen):
    pen.circle(0.32, 0.5, 0.28, 1.2)
    pen.circle(0.68, 0.5, 0.28, 1.2)


def g_pause(pen):
    pen.frect(0.15, 0.05, 0.38, 0.95)
    pen.frect(0.62, 0.05, 0.85, 0.95)


def g_play(pen):
    pen.poly([(0.2, 0.05), (0.9, 0.5), (0.2, 0.95)])


def g_fast(pen):
    pen.poly([(0.0, 0.1), (0.5, 0.5), (0.0, 0.9)])
    pen.poly([(0.5, 0.1), (1.0, 0.5), (0.5, 0.9)])


def g_fastest(pen):
    for x in (0.0, 0.34, 0.68):
        pen.poly([(x - 0.04, 0.12), (x + 0.32, 0.5), (x - 0.04, 0.88)])


def g_analyser(pen):
    # three nodes joined by a route, like a network map
    pen.line([(0.18, 0.2), (0.18, 0.6), (0.82, 0.6), (0.82, 0.85)], 1.1)
    pen.line([(0.18, 0.6), (0.5, 0.25)], 1.1)
    for (x, y) in ((0.18, 0.18), (0.5, 0.25), (0.82, 0.85)):
        pen.rect(x - 0.13, y - 0.13, x + 0.13, y + 0.13, 1.0, fill=BTN_BOTTOM)


def g_email(pen):
    pen.rect(0.0, 0.18, 1.0, 0.82, 1.2)
    pen.line([(0.02, 0.2), (0.5, 0.58), (0.98, 0.2)], 1.2)


def g_newmail(pen):
    pen.rect(0.0, 0.38, 1.0, 0.95, 1.2)
    pen.line([(0.0, 0.38), (0.5, 0.02), (1.0, 0.38)], 1.2)
    pen.line([(0.02, 0.4), (0.5, 0.72), (0.98, 0.4)], 1.2)


def g_finance(pen):
    pen.arc(0.5, 0.33, 0.24, 160, 360 + 10, 1.4)
    pen.arc(0.5, 0.67, 0.24, -20, 200, 1.4)
    pen.line([(0.28, 0.4), (0.72, 0.6)], 1.4)
    pen.line([(0.5, 0.0), (0.5, 1.0)], 1.1)


def g_hardware(pen):
    pen.rect(0.05, 0.05, 0.95, 0.68, 1.2)
    pen.line([(0.5, 0.7), (0.5, 0.85)], 1.2)
    pen.line([(0.22, 0.92), (0.78, 0.92)], 1.3)


def g_memory(pen):
    # memory chip
    pen.rect(0.18, 0.12, 0.82, 0.88, 1.2)
    for y in (0.25, 0.42, 0.58, 0.75):
        pen.line([(0.0, y), (0.14, y)], 1.0)
        pen.line([(0.86, y), (1.0, y)], 1.0)


def g_mission(pen):
    pen.line([(0.12, 0.0), (0.66, 0.0), (0.88, 0.22), (0.88, 1.0), (0.12, 1.0), (0.12, 0.0)], 1.2)
    for y in (0.38, 0.56, 0.74):
        pen.line([(0.3, y), (0.7, y)], 1.0)


def g_status(pen):
    pen.circle(0.5, 0.3, 0.2, 1.2)
    pen.arc(0.5, 1.05, 0.45, 200, 340, 1.3)


def g_software(pen):
    # a satellite dish, the original's idea, in thin strokes
    pen.arc(0.45, 0.55, 0.42, 110, 300, 1.6)
    pen.line([(0.16, 0.24), (0.76, 0.84)], 1.4)
    pen.line([(0.45, 0.55), (0.78, 0.22)], 1.2)
    pen.circle(0.8, 0.2, 0.06, 1.2, fill=pen.colour)
    pen.line([(0.45, 0.6), (0.3, 0.98), (0.7, 0.98), (0.55, 0.65)], 1.3)


ICONS = [
    # (file, size, glyph, pad)
    ("close.tif", (13, 13), g_close, 0.28),
    ("add.tif", (13, 13), g_add, 0.25),
    ("back.tif", (13, 13), g_back, 0.25),
    ("link.tif", (13, 13), g_link, 0.18),
    ("up.tif", (15, 15), g_up, 0.22),
    ("down.tif", (15, 15), g_down, 0.22),
    ("hud/speed0.tif", (15, 15), g_pause, 0.27),
    ("hud/speed1.tif", (15, 15), g_play, 0.27),
    ("hud/speed2.tif", (15, 15), g_fast, 0.25),
    ("hud/speed3.tif", (15, 15), g_fastest, 0.22),
    ("hud/analyser.tif", (24, 24), g_analyser, 0.2),
    ("hud/email.tif", (24, 24), g_email, 0.2),
    ("hud/newmail.tif", (24, 24), g_newmail, 0.2),
    ("hud/finance.tif", (24, 24), g_finance, 0.2),
    ("hud/hardware.tif", (24, 24), g_hardware, 0.2),
    ("hud/memory.tif", (24, 24), g_memory, 0.2),
    ("hud/mission.tif", (24, 24), g_mission, 0.2),
    ("hud/status.tif", (24, 24), g_status, 0.2),
    ("hud/software.tif", (53, 53), g_software, 0.18),
]


def make_icon(size, glyph, pad, state):
    w, h = size
    im, d = button_base(w, h, state)
    pen = Pen(d, w, h, STATES[state][3], pad)
    glyph(pen)
    return im.resize((w, h), Image.LANCZOS)


def make_bullet(state):
    """The square bullet beside remote menu options (16x16), teal as in the mockup."""
    w = h = 16
    top, bottom, border = TEAL_STATES[state]
    W = w * SS
    im = Image.new("RGB", (W, W), BACKGROUND)
    d = ImageDraw.Draw(im)
    inset = 2 * SS
    # diagonal gradient, like the mockup's 135deg fill
    face = Image.new("RGB", (W - 2 * inset, W - 2 * inset))
    fd = ImageDraw.Draw(face)
    n = face.size[0]
    for k in range(2 * n):
        fd.line([(k, 0), (0, k)], fill=mix(top, bottom, k / (2 * n)))
    if state == "_h":
        glow = Image.new("RGB", (W, W), BACKGROUND)
        gd = ImageDraw.Draw(glow)
        gd.rectangle([inset // 2, inset // 2, W - inset // 2, W - inset // 2], fill=mix(BACKGROUND, TEAL_TOP, 0.55))
        im = glow.filter(ImageFilter.GaussianBlur(SS * 1.2))
        d = ImageDraw.Draw(im)
    im.paste(face, (inset, inset))
    d.rectangle([inset, inset, W - inset - 1, W - inset - 1], outline=border, width=SS)
    return im.resize((w, h), Image.LANCZOS)


# Text badges. The original files bake these English words into the image, so
# these do too (same words, new style); they are not new strings.
BADGES = [
    # (file, size, text, top, bottom, border, text colour)
    ("accessdenied.tif", (100, 20), "ACCESS DENIED", (0xE0, 0x30, 0x3A), (0x8E, 0x0E, 0x18), (0xFF, 0x9A, 0xA0), (255, 255, 255)),
    ("accessgranted.tif", (100, 20), "ACCESS GRANTED", (0x2C, 0xC0, 0x6A), (0x0C, 0x6A, 0x34), (0x9A, 0xFF, 0xC4), (255, 255, 255)),
]


def font(root, size, weight=b"SemiBold"):
    f = ImageFont.truetype(os.path.join(root, "fonts", "Exo2-Variable.ttf"), size)
    try:
        f.set_variation_by_name(weight)
    except Exception:
        pass
    return f


def make_badge(root, size, text, top, bottom, border, ink, inset_hl=0.25):
    w, h = size
    W, H = w * SS, h * SS
    im = Image.new("RGB", (W, H), BACKGROUND)
    d = ImageDraw.Draw(im)
    vgradient(d, (0, 0, W, H), top, bottom)
    d.rectangle([SS, SS, W - SS - 1, SS + SS // 2], fill=mix(top, (255, 255, 255), inset_hl))
    d.rectangle([0, 0, W - 1, H - 1], outline=border, width=SS)
    # letter spacing like the mockup's small caps labels; shrink to fit
    px = int(h * SS * 0.55)
    while True:
        f = font(root, px)
        spacing = px * 0.08
        widths = [d.textlength(c, font=f) for c in text]
        total = sum(widths) + spacing * (len(text) - 1)
        if total <= W - 6 * SS or px <= SS * 6:
            break
        px -= SS // 2
    x = (W - total) / 2
    y = H / 2
    for c, cw in zip(text, widths):
        d.text((x, y), c, font=f, fill=ink, anchor="lm")
        x += cw + spacing
    return im.resize((w, h), Image.LANCZOS)


def save_tif(im, path):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    im.convert("RGB").save(path, format="TIFF", compression=None)


def main():
    here = os.path.dirname(os.path.abspath(__file__))
    root = os.path.normpath(os.path.join(here, "..", ".."))
    ap = argparse.ArgumentParser()
    ap.add_argument("--out", default=os.path.join(root, "uplink", "content", "glasswire"))
    ap.add_argument("--sheet", help="also write an enlarged preview sheet (PNG)")
    args = ap.parse_args()

    made = []
    for name, size, glyph, pad in ICONS:
        base, ext = os.path.splitext(name)
        for state in ("", "_h", "_c"):
            im = make_icon(size, glyph, pad, state)
            save_tif(im, os.path.join(args.out, base + state + ext))
            made.append(im)
    for state in ("", "_h", "_c"):
        im = make_bullet(state)
        save_tif(im, os.path.join(args.out, "menuscreenoption" + state + ".tif"))
        made.append(im)

    for name, size, text, top, bottom, border, ink in BADGES:
        im = make_badge(args.out, size, text, top, bottom, border, ink)
        save_tif(im, os.path.join(args.out, name))
        made.append(im)
    for state in ("", "_h", "_c"):
        top, bottom, border = TEAL_STATES[state]
        if state == "_c":
            top, bottom = bottom, top
        im = make_badge(args.out, (80, 15), "PROCEED", top, bottom, border, (255, 255, 255), 0.35)
        save_tif(im, os.path.join(args.out, "proceed" + state + ".tif"))
        made.append(im)

    if args.sheet:
        cell = 120
        cols = 9
        rows = (len(made) + cols - 1) // cols
        sheet = Image.new("RGB", (cols * cell, rows * cell), BACKGROUND)
        for i, im in enumerate(made):
            k = max(1, min(4, (cell - 8) // max(im.size)))
            big = im.resize((im.size[0] * k, im.size[1] * k), Image.NEAREST)
            sheet.paste(big, ((i % cols) * cell + 4, (i // cols) * cell + 4))
        sheet.save(args.sheet)

    print("wrote %d images to %s" % (len(made), args.out))
    return 0


if __name__ == "__main__":
    sys.exit(main())

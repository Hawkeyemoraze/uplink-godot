#!/usr/bin/env python3
# ReImagined (ZephyrOS, phase 1b): draws the hi-res ZephyrOS app icons and mark.
#
# Every icon is drawn from scratch here (no outside art), at 3x and scaled down
# for clean edges, then written as a 512 x 512 RGBA TIFF (LZW). The look is
# liquid coloured glass: a translucent tinted body that is denser at its edges,
# light pooling at the bottom (caustic), a bright refraction rim lit from the top
# left, a soft sheen, and a frosted white glyph that glows into the glass. The
# dock draws them as mipmapped textures, so they stay sharp from the resting
# 40 px tile up to a magnified tile at 4x render scale and beyond. Colours match
# the fixed per-app accents in uplink/src/reimagined/zephyr/zapps_default.cpp.
#
#   python3 tools/art/zephyr_icons.py                 # writes uplink/content/glasswire/zephyr/
#   python3 tools/art/zephyr_icons.py --sheet x.png   # also writes a preview sheet
#
# Godot shell dock icons (docs/reimagined/GODOT_SHELL.md, "Apps and assets"): 256 x 256 PNGs, one
# per dock app plus terminal, hardware, settings and logo, in the "mac" style (rounded-superellipse
# tile, vivid gradient per app from MAC_COLOURS, soft inner highlight, baked drop shadow, white
# glyph). `--style glass` draws the old liquid-glass art tinted with the tokens.gd accents instead.
# Writes only the PNGs (no TIFFs); re-run after changing a colour or a glyph, then
# `godot --headless --path godot/project --import` and commit the .png and .png.import files:
#
#   python3 tools/art/zephyr_icons.py --png-dir godot/project/assets/icons --size 256
#
# Needs Pillow and numpy (pip install pillow numpy).

import argparse
import colorsys
import math
import os
import re

import numpy as np
from PIL import Image, ImageDraw, ImageFilter

OUT = 512            # output size (px)
SS = 3               # supersampling
S = OUT * SS         # drawing size

APPS = [
    # id           accent
    ("gateway",    0x3B82F6),
    ("terminal",   0x64748B),
    ("browser",    0xF97316),
    ("mail",       0x22D3EE),
    ("network",    0x22C55E),
    ("missions",   0xEF4444),
    ("tools",      0xA855F7),
    ("monitor",    0xEC4899),
    ("market",     0xEAB308),
    ("connection", 0x14B8A6),
]

WHITE = (255, 255, 255, 255)


def rgb(hexv):
    return ((hexv >> 16) & 255, (hexv >> 8) & 255, hexv & 255)


def mix(a, b, t):
    return tuple(int(round(a[i] + (b[i] - a[i]) * t)) for i in range(3))


def lighten(c, t):
    return mix(c, (255, 255, 255), t)


def darken(c, t):
    return mix(c, (0, 0, 0), t)


def hsv_adjust(c, sat=1.0, val=1.0):
    """Scales a colour's saturation and value (keeps its hue): vivid light and deep glass."""
    h, sv, v = colorsys.rgb_to_hsv(c[0] / 255.0, c[1] / 255.0, c[2] / 255.0)
    r, g, b = colorsys.hsv_to_rgb(h, min(1.0, sv * sat), min(1.0, v * val))
    return (int(r * 255 + 0.5), int(g * 255 + 0.5), int(b * 255 + 0.5))


def vivid(c):
    return hsv_adjust(c, 1.10, 1.30)


def deep_of(c):
    return hsv_adjust(c, 1.10, 0.55)


def P(v):
    """Fraction of the icon to drawing pixels."""
    return v * S


def vgradient(size, top, bottom):
    w, h = size
    g = Image.new("RGBA", size)
    d = ImageDraw.Draw(g)
    for y in range(h):
        t = y / max(1, h - 1)
        c = mix(top, bottom, t)
        d.line([(0, y), (w, y)], fill=c + (255,))
    return g


def squircle_mask(inset=0.0, radius=0.235):
    m = Image.new("L", (S, S), 0)
    d = ImageDraw.Draw(m)
    a = P(inset)
    d.rounded_rectangle([a, a, S - 1 - a, S - 1 - a], radius=P(radius), fill=255)
    return m


def thick_line(d, pts, width, fill):
    """Polyline with round joints and round caps."""
    pts = [(P(x), P(y)) for x, y in pts]
    w = P(width)
    d.line(pts, fill=fill, width=int(w), joint="curve")
    r = w / 2
    for x, y in (pts[0], pts[-1]):
        d.ellipse([x - r, y - r, x + r, y + r], fill=fill)


def rrect(d, box, radius, fill=None, outline=None, width=0):
    x0, y0, x1, y1 = box
    d.rounded_rectangle([P(x0), P(y0), P(x1), P(y1)], radius=P(radius), fill=fill,
                        outline=outline, width=int(P(width)) if width else 0)


def circle(d, cx, cy, r, fill=None, outline=None, width=0):
    d.ellipse([P(cx - r), P(cy - r), P(cx + r), P(cy + r)], fill=fill, outline=outline,
              width=int(P(width)) if width else 0)


# ---- glyphs (white artwork on a transparent layer; 'deep' is the tile's dark accent) ----

def glyph_gateway(d, deep):
    rrect(d, (0.30, 0.30, 0.70, 0.70), 0.06, fill=WHITE)
    rrect(d, (0.39, 0.39, 0.61, 0.61), 0.03, fill=deep + (255,))
    # a few traces on the die
    for i in range(3):
        y = 0.445 + 0.055 * i
        d.line([(P(0.42), P(y)), (P(0.58), P(y))], fill=(255, 255, 255, 150), width=int(P(0.012)))
    for i in range(4):
        p = 0.355 + 0.097 * i
        rrect(d, (p - 0.022, 0.18, p + 0.022, 0.285), 0.012, fill=WHITE)
        rrect(d, (p - 0.022, 0.715, p + 0.022, 0.82), 0.012, fill=WHITE)
        rrect(d, (0.18, p - 0.022, 0.285, p + 0.022), 0.012, fill=WHITE)
        rrect(d, (0.715, p - 0.022, 0.82, p + 0.022), 0.012, fill=WHITE)


def glyph_terminal(d, deep):
    rrect(d, (0.16, 0.22, 0.84, 0.78), 0.06, fill=(8, 14, 26, 215), outline=(255, 255, 255, 220), width=0.018)
    d.line([(P(0.17), P(0.32)), (P(0.83), P(0.32))], fill=(255, 255, 255, 70), width=int(P(0.01)))
    for i, c in enumerate([(255, 95, 87), (254, 188, 46), (40, 200, 64)]):
        circle(d, 0.23 + 0.05 * i, 0.27, 0.014, fill=c + (255,))
    green = (52, 211, 153, 255)
    thick_line(d, [(0.27, 0.43), (0.37, 0.52), (0.27, 0.61)], 0.045, green)
    thick_line(d, [(0.43, 0.63), (0.62, 0.63)], 0.045, (255, 255, 255, 235))


def glyph_browser(d, deep):
    cx, cy, r = 0.5, 0.5, 0.29
    circle(d, cx, cy, r, fill=(255, 255, 255, 40))
    lw = 0.032
    circle(d, cx, cy, r, outline=WHITE, width=lw)
    # meridian ellipse and centre line
    d.ellipse([P(cx - r * 0.45), P(cy - r), P(cx + r * 0.45), P(cy + r)], outline=WHITE, width=int(P(lw)))
    d.line([(P(cx), P(cy - r)), (P(cx), P(cy + r))], fill=WHITE, width=int(P(lw)))
    # equator and two parallels, clipped to the globe
    for dy, half in ((0.0, r), (-0.15, math.sqrt(r * r - 0.15 * 0.15)), (0.15, math.sqrt(r * r - 0.15 * 0.15))):
        d.line([(P(cx - half + 0.01), P(cy + dy)), (P(cx + half - 0.01), P(cy + dy))], fill=WHITE, width=int(P(lw)))


def glyph_mail(d, deep):
    rrect(d, (0.18, 0.28, 0.82, 0.72), 0.05, fill=WHITE)
    # lower flaps
    d.polygon([(P(0.19), P(0.71)), (P(0.43), P(0.50)), (P(0.57), P(0.50)), (P(0.81), P(0.71))], fill=(226, 236, 244, 255))
    # top flap
    d.polygon([(P(0.18), P(0.29)), (P(0.5), P(0.54)), (P(0.82), P(0.29))], fill=(240, 246, 250, 255))
    d.line([(P(0.19), P(0.30)), (P(0.5), P(0.54)), (P(0.81), P(0.30))], fill=deep + (200,), width=int(P(0.018)), joint="curve")


def glyph_network(d, deep):
    nodes = [(0.5, 0.26), (0.24, 0.70), (0.76, 0.70), (0.5, 0.55)]
    links = [(0, 3), (1, 3), (2, 3), (0, 1), (0, 2), (1, 2)]
    for a, b in links:
        alpha = 255 if 3 in (a, b) else 150
        d.line([(P(nodes[a][0]), P(nodes[a][1])), (P(nodes[b][0]), P(nodes[b][1]))],
               fill=(255, 255, 255, alpha), width=int(P(0.03)))
    for i, (x, y) in enumerate(nodes):
        r = 0.085 if i == 3 else 0.07
        circle(d, x, y, r, fill=WHITE)
        circle(d, x, y, r * 0.48, fill=deep + (255,))


def glyph_missions(d, deep):
    cx, cy = 0.46, 0.54
    for r, col in ((0.29, WHITE), (0.225, deep + (255,)), (0.165, WHITE), (0.10, deep + (255,)), (0.045, WHITE)):
        circle(d, cx, cy, r, fill=col)
    # a dart in the bullseye, flying in from the top right, with two pairs of flights
    thick_line(d, [(cx + 0.015, cy - 0.015), (0.80, 0.20)], 0.032, WHITE)
    for sx, sy in ((0.755, 0.245), (0.715, 0.285)):
        thick_line(d, [(sx, sy), (sx + 0.075, sy + 0.005)], 0.026, WHITE)
        thick_line(d, [(sx, sy), (sx - 0.005, sy - 0.075)], 0.026, WHITE)


def glyph_tools(d, deep):
    w = 0.06
    thick_line(d, [(0.36, 0.30), (0.20, 0.50), (0.36, 0.70)], w, WHITE)
    thick_line(d, [(0.64, 0.30), (0.80, 0.50), (0.64, 0.70)], w, WHITE)
    thick_line(d, [(0.56, 0.24), (0.44, 0.76)], w, WHITE)


def glyph_monitor(d, deep):
    rrect(d, (0.16, 0.24, 0.84, 0.76), 0.06, fill=(20, 8, 20, 170), outline=(255, 255, 255, 120), width=0.012)
    for i in range(1, 4):
        y = 0.24 + 0.13 * i
        d.line([(P(0.18), P(y)), (P(0.82), P(y))], fill=(255, 255, 255, 40), width=int(P(0.006)))
    for i in range(1, 5):
        x = 0.16 + 0.136 * i
        d.line([(P(x), P(0.26)), (P(x), P(0.74))], fill=(255, 255, 255, 40), width=int(P(0.006)))
    pts = [(0.20, 0.54), (0.34, 0.54), (0.40, 0.40), (0.48, 0.68), (0.56, 0.32), (0.62, 0.54), (0.80, 0.54)]
    thick_line(d, pts, 0.04, WHITE)


def glyph_market(d, deep):
    bars = [(0.24, 0.58), (0.43, 0.46), (0.62, 0.33)]
    for x, top in bars:
        rrect(d, (x, top, x + 0.13, 0.78), 0.03, fill=(255, 255, 255, 235))
    thick_line(d, [(0.20, 0.50), (0.40, 0.36), (0.52, 0.42), (0.74, 0.22)], 0.035, WHITE)
    d.polygon([(P(0.80), P(0.16)), (P(0.79), P(0.29)), (P(0.67), P(0.19))], fill=WHITE)


def glyph_finance(d, deep):
    # a bank: pediment, three columns, two steps
    d.polygon([(P(0.50), P(0.17)), (P(0.80), P(0.33)), (P(0.20), P(0.33))], fill=WHITE)
    rrect(d, (0.22, 0.35, 0.78, 0.39), 0.01, fill=WHITE)
    for x in (0.27, 0.45, 0.63):
        rrect(d, (x, 0.41, x + 0.10, 0.66), 0.02, fill=(255, 255, 255, 235))
    rrect(d, (0.22, 0.68, 0.78, 0.73), 0.015, fill=WHITE)
    rrect(d, (0.17, 0.75, 0.83, 0.80), 0.015, fill=WHITE)


def glyph_connection(d, deep):
    for i in range(3):
        y0 = 0.20 + 0.205 * i
        rrect(d, (0.20, y0, 0.80, y0 + 0.17), 0.04, fill=WHITE)
        circle(d, 0.29, y0 + 0.085, 0.024, fill=(52, 211, 153, 255) if i != 1 else (254, 188, 46, 255))
        for k in range(3):
            x = 0.48 + 0.08 * k
            rrect(d, (x, y0 + 0.055, x + 0.05, y0 + 0.115), 0.012, fill=deep + (220,))


def glyph_hardware(d, deep):
    # a server rack: a cabinet with four units, each with status lights and vents, on two feet
    rrect(d, (0.25, 0.15, 0.75, 0.80), 0.05, fill=(8, 14, 26, 200), outline=WHITE, width=0.03)
    for i in range(4):
        y0 = 0.215 + 0.142 * i
        rrect(d, (0.31, y0, 0.69, y0 + 0.11), 0.025, fill=WHITE)
        circle(d, 0.365, y0 + 0.055, 0.019, fill=(52, 211, 153, 255) if i != 2 else (254, 188, 46, 255))
        for k in range(4):
            x = 0.45 + 0.055 * k
            rrect(d, (x, y0 + 0.03, x + 0.03, y0 + 0.08), 0.01, fill=deep + (220,))
    rrect(d, (0.30, 0.80, 0.38, 0.85), 0.015, fill=WHITE)
    rrect(d, (0.62, 0.80, 0.70, 0.85), 0.015, fill=WHITE)


def glyph_settings(d, deep):
    # a gear: a toothed ring around a hub with a cut-out
    cx, cy = 0.5, 0.5
    teeth = 8
    for i in range(teeth):
        a = 2 * math.pi * i / teeth
        r0, r1, hw = 0.20, 0.335, 0.055
        ca, sa = math.cos(a), math.sin(a)
        px, py = -sa * hw, ca * hw
        pts = [(cx + ca * r0 + px, cy + sa * r0 + py), (cx + ca * r1 + px * 0.8, cy + sa * r1 + py * 0.8),
               (cx + ca * r1 - px * 0.8, cy + sa * r1 - py * 0.8), (cx + ca * r0 - px, cy + sa * r0 - py)]
        d.polygon([(P(x), P(y)) for x, y in pts], fill=WHITE)
    circle(d, cx, cy, 0.265, fill=WHITE)
    circle(d, cx, cy, 0.115, fill=deep + (255,))


def glyph_status(d, deep):
    # an agent ID card: photo (head and shoulders) on the left, three text lines and a grade star
    rrect(d, (0.16, 0.26, 0.84, 0.74), 0.06, fill=WHITE)
    rrect(d, (0.22, 0.33, 0.44, 0.67), 0.03, fill=deep + (255,))
    circle(d, 0.33, 0.45, 0.055, fill=WHITE)
    d.pieslice([P(0.25), P(0.52), P(0.41), P(0.72)], 180, 360, fill=WHITE)
    rrect(d, (0.22, 0.33, 0.44, 0.67), 0.03, outline=deep + (255,), width=0.012)
    for i, w in enumerate((0.28, 0.22, 0.26)):
        y = 0.38 + 0.11 * i
        rrect(d, (0.50, y, 0.50 + w, y + 0.045), 0.02, fill=deep + (200,))


def glyph_analyser(d, deep):
    # localhost and the remote host joined by a dashed line through a shield (a security system)
    rrect(d, (0.14, 0.40, 0.30, 0.60), 0.03, fill=WHITE)
    rrect(d, (0.70, 0.40, 0.86, 0.60), 0.03, fill=WHITE)
    for x in (0.32, 0.38, 0.58, 0.64):
        rrect(d, (x, 0.485, x + 0.035, 0.515), 0.01, fill=WHITE)
    sh = [(0.50, 0.24), (0.64, 0.30), (0.62, 0.56), (0.50, 0.74), (0.38, 0.56), (0.36, 0.30)]
    d.polygon([(P(x), P(y)) for x, y in sh], fill=WHITE)
    thick_line(d, [(0.44, 0.47), (0.49, 0.54), (0.57, 0.41)], 0.035, deep + (255,))


def glyph_irc(d, deep):
    # two speech bubbles, the front one with three dots
    rrect(d, (0.36, 0.20, 0.84, 0.50), 0.08, fill=(255, 255, 255, 150))
    d.polygon([(P(0.70), P(0.49)), (P(0.78), P(0.60)), (P(0.62), P(0.49))], fill=(255, 255, 255, 150))
    rrect(d, (0.16, 0.38, 0.66, 0.70), 0.08, fill=WHITE)
    d.polygon([(P(0.26), P(0.69)), (P(0.22), P(0.82)), (P(0.38), P(0.69))], fill=WHITE)
    for k in range(3):
        circle(d, 0.29 + 0.12 * k, 0.54, 0.032, fill=deep + (255,))


def glyph_tracetracker(d, deep):
    # a trace radar: two rings and a crosshair, a sweep wedge and the blip it found
    circle(d, 0.5, 0.5, 0.30, outline=WHITE, width=0.035)
    circle(d, 0.5, 0.5, 0.17, outline=(255, 255, 255, 190), width=0.028)
    thick_line(d, [(0.5, 0.22), (0.5, 0.78)], 0.018, (255, 255, 255, 150))
    thick_line(d, [(0.22, 0.5), (0.78, 0.5)], 0.018, (255, 255, 255, 150))
    d.pieslice([P(0.20), P(0.20), P(0.80), P(0.80)], 280, 340, fill=(255, 255, 255, 120))
    thick_line(d, [(0.5, 0.5), (0.70, 0.29)], 0.03, WHITE)
    circle(d, 0.5, 0.5, 0.035, fill=WHITE)
    circle(d, 0.64, 0.36, 0.045, fill=WHITE)


GLYPHS = {
    "settings": glyph_settings,
    "gateway": glyph_gateway, "terminal": glyph_terminal, "browser": glyph_browser,
    "mail": glyph_mail, "network": glyph_network, "missions": glyph_missions,
    "tools": glyph_tools, "monitor": glyph_monitor, "market": glyph_market,
    "connection": glyph_connection, "hardware": glyph_hardware, "finance": glyph_finance,
    "status": glyph_status, "analyser": glyph_analyser, "irc": glyph_irc,
    "tracetracker": glyph_tracetracker,
}


# ---- liquid glass ------------------------------------------------------------------------

YY, XX = np.mgrid[0:S, 0:S].astype(np.float32) / S


def blur(a, radius):
    """Gaussian blur of a 0..1 float map (radius as a fraction of the icon)."""
    im = Image.fromarray(np.clip(a * 255.0 + 0.5, 0, 255).astype(np.uint8), "L")
    return np.asarray(im.filter(ImageFilter.GaussianBlur(P(radius))), dtype=np.float32) / 255.0


def mask_arr(inset=0.0, radius=0.235):
    return np.asarray(squircle_mask(inset, radius), dtype=np.float32) / 255.0


def ellipse_arr(cx, cy, rx, ry, soft):
    m = Image.new("L", (S, S), 0)
    ImageDraw.Draw(m).ellipse([P(cx - rx), P(cy - ry), P(cx + rx), P(cy + ry)], fill=255)
    return blur(np.asarray(m, dtype=np.float32) / 255.0, soft)


class Canvas:
    """Premultiplied float RGBA, composited with "over"."""

    def __init__(self):
        self.p = np.zeros((S, S, 3), np.float32)
        self.a = np.zeros((S, S), np.float32)

    def over(self, colour, alpha):
        # colour: (r, g, b) 0..255 or an (S, S, 3) array; alpha: (S, S) 0..1
        c = np.asarray(colour, np.float32) / 255.0
        alpha = np.clip(alpha, 0.0, 1.0)
        self.p = c * alpha[..., None] + self.p * ( 1.0 - alpha[..., None] )
        self.a = alpha + self.a * ( 1.0 - alpha )

    def image(self):
        a = np.clip(self.a, 0.0, 1.0)
        rgb = np.where(a[..., None] > 1e-4, self.p / np.maximum(a[..., None], 1e-4), 0.0)
        out = np.dstack([np.clip(rgb, 0, 1) * 255.0, a * 255.0])
        return Image.fromarray((out + 0.5).astype(np.uint8), "RGBA")


def gradient(c0, c1, t):
    c0 = np.asarray(c0, np.float32)
    c1 = np.asarray(c1, np.float32)
    return c0 + ( c1 - c0 ) * t[..., None]


def tile(top, bottom, glyph_fn, deep):
    accent = mix(top, bottom, 0.5)
    M = mask_arr()

    # light comes from the top left: k is +1 on the top-left edge, -1 on the bottom right
    vx, vy = XX - 0.5, YY - 0.5
    norm = np.sqrt(vx * vx + vy * vy) + 1e-6
    k = ( -vx - vy ) / ( norm * math.sqrt(2.0) )
    lit = np.clip(k, 0, 1) ** 1.4
    back = np.clip(-k, 0, 1) ** 1.4

    # how close to the rim (the glass is thicker, so denser and brighter, near its edges)
    edge = np.clip(( 1.0 - blur(M, 0.05) ) * 2.4, 0, 1) * M

    cv = Canvas()

    # 1. the tinted body: clear in the middle, denser towards the rim, vivid at the top left
    #    and deep at the bottom right
    t = np.clip(XX * 0.35 + YY * 0.65, 0, 1)
    body = gradient(vivid(top), deep_of(bottom), t)
    cv.over(body, M * ( 0.58 + 0.36 * edge ))

    # 2. light pooling at the bottom (caustic), the glass focusing what comes in at the top
    cv.over(vivid(lighten(bottom, 0.25)), ellipse_arr(0.55, 0.97, 0.44, 0.20, 0.08) * M * 0.75)
    cv.over(vivid(lighten(top, 0.20)), ellipse_arr(0.26, 0.12, 0.30, 0.12, 0.08) * M * 0.35)

    # 3. the luminous inner edge, strongest where the light enters and leaves
    edge_thin = np.clip(( 1.0 - blur(M, 0.025) ) * 2.4, 0, 1) * M
    cv.over(vivid(lighten(accent, 0.30)), edge_thin * ( 0.10 + 0.40 * lit + 0.35 * back ))

    # 4. the glyph: frosted white glass that glows into the body and casts a deep shadow
    art = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    glyph_fn(ImageDraw.Draw(art), deep)
    g = np.asarray(art, dtype=np.float32) / 255.0
    ga = g[..., 3]
    cv.over(vivid(lighten(accent, 0.15)), blur(ga, 0.045) * M * 0.40)          # glow
    sh = np.roll(blur(ga, 0.014), int(P(0.018)), axis=0)
    cv.over(deep_of(darken(accent, 0.35)), sh * M * 0.55)                      # depth shadow
    tv = np.clip(( YY - 0.2 ) / 0.6, 0, 1)
    white = ( g[..., 0] > 0.92 ) & ( g[..., 1] > 0.92 ) & ( g[..., 2] > 0.92 )
    # white parts are glass too: slightly see-through, tinted towards the bottom, with a
    # brighter edge where they bend the light; coloured parts (screens, cut-outs) stay solid
    tint = gradient((255, 255, 255), lighten(vivid(accent), 0.50), tv)
    grgb = np.where(white[..., None], tint, g[..., :3] * 255.0)
    galpha = np.where(white, 0.86 - 0.06 * tv, 0.98)
    cv.over(grgb, ga * galpha * M)
    gedge = ga * np.clip(1.0 - ( blur(ga, 0.006) - 0.45 ) * 2.5, 0, 1)
    cv.over((255, 255, 255), np.where(white, gedge, 0.0) * M * 0.75)
    top_edge = np.clip(ga - np.roll(ga, int(P(0.008)), axis=0), 0, 1)          # light catching the glyph's top edges
    cv.over((255, 255, 255), blur(top_edge, 0.003) * M * 0.95)

    # 5. a tinted reflection across the top, over the glyph too (it sits inside the glass),
    #    and glints where the curve of the glass catches the light
    sheen = ellipse_arr(0.40, -0.04, 0.58, 0.26, 0.06) * np.clip(1.0 - YY * 2.2, 0, 1)
    cv.over(lighten(vivid(top), 0.55), sheen * M * 0.16)
    band = blur(np.clip(mask_arr(0.024, 0.212) - mask_arr(0.042, 0.196), 0, 1), 0.006)
    cv.over((255, 255, 255), band * M * 0.70 * lit ** 4)
    cv.over(vivid(lighten(bottom, 0.45)), band * M * 0.55 * back ** 4)

    # 6. the refraction rim: a crisp bright line lit from the top left, vivid where it leaves
    ring = np.clip(M - mask_arr(0.014, 0.225), 0, 1)
    ring = blur(ring, 0.003) * M
    cv.over((255, 255, 255), ring * ( 0.04 + 0.90 * lit ))
    cv.over(vivid(lighten(bottom, 0.35)), ring * 0.80 * back)
    hair = np.clip(M - mask_arr(0.005, 0.232), 0, 1)
    cv.over((255, 255, 255), hair * ( 0.22 + 0.60 * lit ))

    return cv.image().resize((OUT, OUT), Image.LANCZOS)


def app_icon(accent, glyph=None):
    c = rgb(accent)
    return tile(lighten(c, 0.24), darken(c, 0.22), glyph or GLYPHS_FOR[accent], darken(c, 0.35))


def logo():
    top, bottom = rgb(0x2EE6A8), rgb(0x7C5CFF)

    def glyph(d, deep):
        # a "Z" drawn as one gust: two strokes joined by a diagonal, with a short wind trail
        thick_line(d, [(0.28, 0.30), (0.70, 0.30), (0.30, 0.70), (0.72, 0.70)], 0.075, WHITE)
        thick_line(d, [(0.16, 0.50), (0.40, 0.50)], 0.035, (255, 255, 255, 170))
        thick_line(d, [(0.60, 0.50), (0.84, 0.50)], 0.035, (255, 255, 255, 170))

    return tile(top, bottom, glyph, darken(bottom, 0.3))


GLYPHS_FOR = {accent: GLYPHS[name] for name, accent in APPS}


def save_tif(im, path):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    im.save(path, format="TIFF", compression="tiff_lzw")


# ---- Godot shell dock icons ----------------------------------------------------------------

TOKENS = os.path.join(os.path.dirname(__file__), "..", "..", "godot", "project", "shell", "theme", "tokens.gd")

# icon id -> (glyph, accent key in tokens.gd ACCENTS; None = ACCENT_DEFAULT). "classic" uses terminal.
GODOT_ICONS = [
    ("monitor", "monitor"), ("network", "network"), ("connection", "connection"),
    ("tools", "tools"), ("mail", "mail"), ("missions", "missions"), ("browser", "browser"),
    ("gateway", "gateway"), ("market", "market"), ("finance", "finance"), ("terminal", None), ("hardware", None),
    ("status", "status"), ("analyser", "analyser"), ("irc", "irc"), ("tracetracker", "tracetracker"),
]


def read_accents(path):
    """ACCENTS {id: 0xRRGGBB} and ACCENT_DEFAULT from tokens.gd (Color("#rrggbb") entries)."""
    text = open(path, encoding="utf-8").read()
    block = re.search(r"const ACCENTS := \{(.*?)\}", text, re.S)
    if not block:
        raise SystemExit("error: no ACCENTS in %s" % path)
    accents = {k: int(v, 16) for k, v in re.findall(r'"(\w+)":\s*Color\("#([0-9a-fA-F]{6})"\)', block.group(1))}
    dflt = re.search(r'const ACCENT_DEFAULT := Color\("#([0-9a-fA-F]{6})"\)', text)
    if not dflt:
        raise SystemExit("error: no ACCENT_DEFAULT in %s" % path)
    return accents, int(dflt.group(1), 16)


# The "mac" style (default for --png-dir): a rounded-superellipse tile on a transparent canvas
# with a soft drop shadow baked into the margin, a rich vivid top-to-bottom gradient per app, a
# soft inner highlight and hairline rim, and a clean white glyph with a small shadow. Hand-picked
# vivid colour pairs per icon (top, bottom), loosely following the tokens.gd accent hues.
MAC_COLOURS = {
    "monitor": (0x5AC8FA, 0x0A5FD6), "network": (0x6EE38C, 0x0E9F4E),
    "connection": (0xFFC24D, 0xFF5E0A), "tools": (0xD08CFF, 0x7428E8),
    "mail": (0xFF8A80, 0xE01E3C), "missions": (0xFFE45C, 0xFF9500),
    "browser": (0x4CEBD8, 0x0B8F9A), "gateway": (0x8DB2FF, 0x3550D8),
    "market": (0xFF86BE, 0xD81B72), "terminal": (0x5A6070, 0x16181E),
    "hardware": (0x9AA6FF, 0x4B3FD0), "settings": (0xD3D8E0, 0x6B7382),
    "logo": (0x2EE6A8, 0x7C5CFF), "finance": (0xF7D774, 0xB8790F),
    "status": (0x4FE0D2, 0x007C80), "analyser": (0xFF9E7A, 0xD93A12), "irc": (0xE7A6F0, 0x9B3DB8),
    "tracetracker": (0xFF6F91, 0xB0103A),
}
MAC_BOX = (0.085, 0.065, 0.915, 0.895)   # tile rectangle in the canvas (x0, y0, x1, y1)
MAC_N = 5.0                              # superellipse exponent (squircle)


def superellipse_arr(box, n=MAC_N, grow=0.0):
    """0/1 map of a superellipse filling box (supersampled, so it is smooth once scaled down)."""
    x0, y0, x1, y1 = box
    cx, cy = (x0 + x1) / 2, (y0 + y1) / 2
    hw, hh = (x1 - x0) / 2 + grow, (y1 - y0) / 2 + grow
    u = np.abs(XX - cx) / hw
    v = np.abs(YY - cy) / hh
    return ((u ** n + v ** n) <= 1.0).astype(np.float32)


def mac_tile(top, bottom, glyph_fn, deep):
    x0, y0, x1, y1 = MAC_BOX
    M = superellipse_arr(MAC_BOX)
    cv = Canvas()
    # 1. baked drop shadow: a wide soft ambient one and a tighter contact one, both below the tile
    amb = np.roll(blur(M, 0.035), int(P(0.03)), axis=0)
    cv.over((0, 0, 0), amb * 0.30)
    con = np.roll(blur(M, 0.010), int(P(0.010)), axis=0)
    cv.over((0, 0, 0), con * 0.28)
    # 2. body: a rich vertical gradient, slightly diagonal
    t = np.clip(((YY - y0) / (y1 - y0)) * 0.85 + ((XX - x0) / (x1 - x0)) * 0.15, 0, 1)
    cv.over(gradient(top, bottom, t ** 1.1), M)
    # 3. a soft glow from the top and a gentle darkening at the bottom
    glow = ellipse_arr(0.5, y0 - 0.02, 0.48, 0.30, 0.10)
    cv.over(lighten(top, 0.55), glow * M * 0.38)
    shade = np.clip((YY - (y1 - 0.22)) / 0.22, 0, 1) ** 2
    cv.over(darken(bottom, 0.25), shade * M * 0.30)
    # 4. the glyph: white artwork scaled into the tile, with a small soft shadow under it
    art = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    glyph_fn(ImageDraw.Draw(art), deep)
    tw, th = int(P(x1 - x0)), int(P(y1 - y0))
    placed = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    placed.alpha_composite(art.resize((tw, th), Image.LANCZOS), (int(P(x0)), int(P(y0))))
    g = np.asarray(placed, dtype=np.float32) / 255.0
    ga = g[..., 3]
    sh = np.roll(blur(ga, 0.012), int(P(0.014)), axis=0)
    cv.over(darken(bottom, 0.45), sh * M * 0.45)
    white = (g[..., 0] > 0.92) & (g[..., 1] > 0.92) & (g[..., 2] > 0.92)
    tv = np.clip((YY - y0) / (y1 - y0), 0, 1)
    tint = gradient((255, 255, 255), lighten(top, 0.80), tv)       # white with the faintest tint at the bottom
    grgb = np.where(white[..., None], tint, g[..., :3] * 255.0)
    cv.over(grgb, ga * M)
    # 5. the inner highlight: a bright hairline along the top rim fading down the sides, a darker
    #    one along the bottom, and a faint sheen over the upper half
    inner = superellipse_arr(MAC_BOX, grow=-0.006)
    rim = blur(np.clip(M - inner, 0, 1), 0.002) * M
    top_w = np.clip(1.0 - (YY - y0) / ((y1 - y0) * 0.55), 0, 1) ** 1.5
    bot_w = np.clip((YY - (y0 + (y1 - y0) * 0.6)) / ((y1 - y0) * 0.4), 0, 1) ** 1.5
    cv.over((255, 255, 255), rim * top_w * 0.75)
    cv.over(darken(bottom, 0.5), rim * bot_w * 0.35)
    sheen = np.clip(1.0 - (YY - y0) / ((y1 - y0) * 0.5), 0, 1) ** 2
    cv.over((255, 255, 255), sheen * M * 0.10)
    return cv.image()


def mac_icon(icon_id, glyph_fn):
    top, bottom = (rgb(c) for c in MAC_COLOURS[icon_id])
    return mac_tile(top, bottom, glyph_fn, darken(mix(top, bottom, 0.6), 0.15))


def logo_glyph(d, deep):
    # a "Z" drawn as one gust: two strokes joined by a diagonal, with a short wind trail
    thick_line(d, [(0.28, 0.30), (0.70, 0.30), (0.30, 0.70), (0.72, 0.70)], 0.075, WHITE)
    thick_line(d, [(0.16, 0.50), (0.40, 0.50)], 0.035, (255, 255, 255, 170))
    thick_line(d, [(0.60, 0.50), (0.84, 0.50)], 0.035, (255, 255, 255, 170))


GODOT_MAC_ICONS = ["monitor", "network", "connection", "tools", "mail", "missions", "browser",
                   "gateway", "market", "finance", "status", "analyser", "irc", "terminal", "hardware", "settings", "tracetracker"]


def write_godot_pngs(out_dir, size, tokens, style="mac"):
    os.makedirs(out_dir, exist_ok=True)
    icons = []
    if style == "mac":
        for icon_id in GODOT_MAC_ICONS:
            icons.append((icon_id, mac_icon(icon_id, GLYPHS[icon_id])))
        icons.append(("logo", mac_icon("logo", logo_glyph)))
    else:
        accents, dflt = read_accents(tokens)
        for icon_id, key in GODOT_ICONS:
            accent = accents.get(key, dflt) if key else dflt
            icons.append((icon_id, app_icon(accent, GLYPHS[icon_id])))
        icons.append(("logo", logo()))
    for icon_id, im in icons:
        path = os.path.join(out_dir, icon_id + ".png")
        im.resize((size, size), Image.LANCZOS).save(path, format="PNG", optimize=True)
        print(path)
    return [im for _, im in icons]


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--out", default=os.path.join(os.path.dirname(__file__), "..", "..", "uplink", "content", "glasswire", "zephyr"))
    ap.add_argument("--sheet", help="also write a preview sheet (PNG)")
    ap.add_argument("--png-dir", help="write the Godot shell dock icons as PNGs here instead of the TIFFs")
    ap.add_argument("--size", type=int, default=256, help="PNG size in pixels (default 256)")
    ap.add_argument("--style", choices=["mac", "glass"], default="mac",
                    help="PNG icon style: mac (squircle tile, vivid gradient, baked shadow; default) or glass")
    ap.add_argument("--tokens", default=TOKENS, help="tokens.gd to read the app accents from")
    args = ap.parse_args()

    if args.png_dir:
        icons = write_godot_pngs(args.png_dir, args.size, args.tokens, args.style)
        if args.sheet:
            write_sheet(icons, args.sheet)
        return

    icons = []
    for name, accent in APPS:
        im = app_icon(accent)
        save_tif(im, os.path.join(args.out, name + ".tif"))
        icons.append(im)
    lg = logo()
    save_tif(lg, os.path.join(args.out, "logo.tif"))
    icons.append(lg)

    if args.sheet:
        write_sheet(icons, args.sheet)


def write_sheet(icons, path):
    """Preview: the icons at 256 px on the game's backdrop, then a dock row at 80 px."""
    cols, cell, pad = 6, 256, 28
    rows = ( len(icons) + cols - 1 ) // cols
    w = pad + cols * ( cell + pad )
    h = pad + rows * ( cell + pad ) + 150
    yy, xx = np.mgrid[0:h, 0:w].astype(np.float32)
    t = np.clip(( xx / w ) * 0.6 + ( yy / h ) * 0.4, 0, 1)[..., None]
    bg = np.asarray((10, 40, 44), np.float32) * ( 1 - t ) + np.asarray((34, 20, 60), np.float32) * t
    sheet = Image.fromarray(bg.astype(np.uint8), "RGB").convert("RGBA")
    for i, im in enumerate(icons):
        x = pad + ( i % cols ) * ( cell + pad )
        y = pad + ( i // cols ) * ( cell + pad )
        sheet.alpha_composite(im.resize((cell, cell), Image.LANCZOS), (x, y))
    # a dock shelf with the icons at 80 px
    n, size, gap = len(icons), 80, 14
    shelf_w = n * size + ( n - 1 ) * gap + 2 * 16
    sx, sy = ( w - shelf_w ) // 2, h - 130
    shelf = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    ImageDraw.Draw(shelf).rounded_rectangle([sx, sy, sx + shelf_w, sy + size + 32], radius=26,
                                            fill=(20, 28, 40, 170), outline=(255, 255, 255, 40), width=2)
    sheet.alpha_composite(shelf)
    for i, im in enumerate(icons):
        sheet.alpha_composite(im.resize((size, size), Image.LANCZOS), (sx + 16 + i * ( size + gap ), sy + 16))
    sheet.save(path)


if __name__ == "__main__":
    main()

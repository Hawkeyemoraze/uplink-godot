# Glasswire Classic UI theme

The approved restyle: the original layout and deep blue palette, with translucent
glass panels, glow on live and alert elements, and smooth type. It ships as a new
theme next to the original look, which stays selectable. Every engine feature below
is switched on by the theme or an option and falls back to the original drawing.

Plan (one small PR each): GW-1 smooth text, GW-2 theme fonts, GW-3 theme style flags
and draw primitives, GW-4 the Glasswire theme folder, GW-5 sharp scaling, GW-6
background blur, GW-7 per-screen passes, GW-8 make it the default.

## GW-1 Smooth text

| Option | Default | Meaning |
|---|---|---|
| `graphics_smoothtext` | `1` | Antialiased glyphs. `0` draws the original 1-bit pixel glyphs. Applies at once from Options → Graphics. |

`lib/gucci` holds each font slot as an `FTFont`: an `FTGLPixmapFont` (antialiased,
alpha-blended in the current colour) or the original `FTGLBitmapFont`.
`GciSetSmoothText()` picks the kind for fonts loaded afterwards; `Init_Fonts` reads
the option. Text widths and baselines are the same in both modes.

## GW-2 Theme fonts

A theme's `theme.txt` may name fonts, one line per slot:

```
Font <slot> <file> [pixel size]
```

| Slot | Used by | Default (Dungeon) |
|---|---|---|
| `small` | `HELVETICA_10`, most text | 9 px |
| `normal` | `HELVETICA_12` | 11 px |
| `large` | `HELVETICA_18`, titles | 16 px |
| `mono` | `GCI_FONT_MONO` (new), logs, IPs, tables | 11 px |
| `display` | `GCI_FONT_DISPLAY` (new), big screen titles | 22 px |

`<file>` is relative to the theme folder and must stay inside it. A missing or broken
font falls back to Dungeon at the default size. A locale that brings its own font
(for its glyphs) wins over the theme. Changing the theme reloads the fonts at once.
Parsing lives in `uplink/src/reimagined/ui/themefonts.*` (tests: `ri_gw2_tests`).

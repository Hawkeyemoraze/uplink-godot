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

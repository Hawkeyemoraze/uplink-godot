# UI scaling (A1)

The game draws on a **logical screen** in the original pixel coordinates. `lib/gucci`
renders that into an off-screen framebuffer and presents it enlarged into the real
window; mouse positions are mapped back before the game sees them. Nothing in the
game's drawing code changed, so `glScissor`, `glReadPixels`, `glBitmap` and
`glDrawPixels` sites keep working in logical pixels.

| Mode | Logical screen | Real window |
|---|---|---|
| Windowed | the configured resolution | logical × scale (resizable; the picture is letterboxed) |
| Fullscreen, borderless | desktop ÷ scale | the desktop |
| Fullscreen, exclusive | display mode ÷ scale | the configured display mode |

## Options (Options → Graphics, or the command line)

| Option | Default | Meaning |
|---|---|---|
| `graphics_uiscale` | `0` | Interface size in percent (`200` = double). `0` = automatic (below). |
| `graphics_integerscale` | `0` | Whole multiples only, nearest-neighbour: every pixel stays sharp. |
| `graphics_dpiaware` | `1` | With `uiscale 0`: never smaller than the Windows display scale. |

Automatic size (`uiscale 0`): a window grows to fill most of the desktop
(1024x768 becomes about 180% on a 1440p display); fullscreen aims for a logical
screen about 540 lines high and uses a whole multiple when one is close (1080p and
4K become exactly 2x and 4x of 960x540; 1440p becomes 267%, also 960x540). Larger
logical screens (720 and 800 lines were tried) left the text too small to read on a
1080p laptop. Every screen has to fit 960x540; the hard minimum is still 640x480.

The main menu, login and loading screens place their parts with `SX()`/`SY()`. Those
factors are set from the logical screen in `opengl_initialise`, not from the configured
resolution, so these screens stay centred and on screen at any scale.

The game starts in borderless desktop fullscreen (`graphics_fullscreen 1`,
`graphics_borderless 1`), so the first launch already fills the display at its own
aspect ratio with the automatic size. Options files from before this default are
switched to it once (marker option `graphics_displaysetup`); after that the player's
choice on the options screen is kept. Start windowed with `uplink.exe -graphics_fullscreen`.

All three need a restart. Examples:

```
uplink.exe +graphics_fullscreen !graphics_uiscale 200      # 4K display: 1920x1080 logical, doubled
uplink.exe !graphics_uiscale 150 -graphics_integerscale    # fractional scale, slightly softer
```

The scale is reduced automatically when the result would not fit: a window must fit
the desktop, and the logical screen never drops below 640x480 (960x540 for the
automatic choice). Fractional scales use "sharp bilinear" filtering (nearest up to
the next whole multiple, then linear down).

The process is per-monitor DPI aware, so Windows never bitmap-stretches the window.

## Fallbacks

`graphics_safemode`, or a driver without framebuffer objects (OpenGL < 3.0 and no
`EXT_framebuffer_object` + `EXT_framebuffer_blit`), turns scaling off: the game
draws straight to the window at its real size, as before A1.

## For code in other tracks

- Keep using `graphics_screenwidth` / `graphics_screenheight` for layout: during a
  session they hold the logical size.
- Mouse callbacks and `get_mouseX/Y` are logical. Never call SDL directly.
- `GciGetPresentationScale()` gives the current enlargement if a feature needs it
  (for example to pick a higher resolution map texture later).

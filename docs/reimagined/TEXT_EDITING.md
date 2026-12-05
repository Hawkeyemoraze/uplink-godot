# Text editing and clipboard (A2)

Every editable Eclipse button (`EclMakeButtonEditable`) now has a caret and a
selection. Focus still follows the mouse, as in the original: the field under the
pointer receives the keys.

| Input | Action |
|---|---|
| Left / Right | Move the caret one character |
| Ctrl+Left / Ctrl+Right | Jump a word |
| Home / End | Start / end of the line (with Ctrl: of the whole text) |
| Shift + any of the above | Extend the selection |
| Click | Place the caret; Shift+click or drag selects |
| Ctrl+A | Select all |
| Ctrl+C, Ctrl+Insert | Copy |
| Ctrl+X, Shift+Delete | Cut |
| Ctrl+V, Shift+Insert | Paste (one-line fields get the text on one line) |
| Backspace / Delete | Delete the selection or one character (with Ctrl: one word) |
| Esc | Clear the field (unchanged) |

## Where the code is

- `lib/gucci/gucci_sdl.cpp`: sends the editing keys to the special-key handler as
  `GCI_KEY_LEFT` … `GCI_KEY_PASTE`; `GciGetKeyModifiers()`,
  `GciGetClipboardText()`, `GciSetClipboardText()` (UTF-8).
- `uplink/src/app/opengl_interface.cpp`: the edit state (`textedit_*`),
  `textbutton_keypress`, `textbutton_specialkey`, `textbutton_mousedown/drag/up`.
  `text_draw` draws the selection and the caret (still the `_` of the original).
- `uplink/src/app/opengl.cpp`: routes keys and mouse to those functions.

Offsets are bytes into the caption and always sit on UTF-8 character boundaries
(D1-core text path).

## Notes for new screens

- Draw an editable field with `textbutton_draw`, `textbox_draw` or `text_draw` and
  it gets all of this for free.
- A field with its own draw function that never calls `text_draw` (masked
  passwords, the large login name) shows no caret, so it keeps typing at the end;
  select all, copy, cut and paste still work there.

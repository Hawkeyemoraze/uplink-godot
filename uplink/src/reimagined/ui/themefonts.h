// ReImagined (GW-2): fonts chosen by the current theme.
//
// A theme's theme.txt may contain lines of the form
//
//     Font <slot> <file> [pixel size]
//
// where <slot> is one of the names below and <file> is relative to the theme
// folder (for example "fonts/Exo2-Medium.ttf"). Unknown slots and malformed lines
// are ignored, so older games simply treat them as unused colour names.
// Slots the theme leaves out keep the game's own font (Dungeon) at its usual size.

#ifndef RI_UI_THEMEFONTS_H
#define RI_UI_THEMEFONTS_H

enum RiThemeFontSlot {
    RI_FONT_SLOT_SMALL = 0,      // HELVETICA_10: most body text (default 9 px)
    RI_FONT_SLOT_NORMAL,         // HELVETICA_12 (default 11 px)
    RI_FONT_SLOT_LARGE,          // HELVETICA_18: titles (default 16 px)
    RI_FONT_SLOT_MONO,           // GCI_FONT_MONO: logs, IPs, tables (default 11 px)
    RI_FONT_SLOT_DISPLAY,        // GCI_FONT_DISPLAY: big screen titles (default 22 px)
    RI_FONT_SLOT_COUNT
};

// Forget every theme font (called before a theme.txt is read).
void RiThemeFontsReset ();

// Reads one theme.txt line. Returns true if it was a Font line (valid or not),
// so the caller does not also treat it as a colour.
bool RiThemeFontsParseLine ( const char *line );

// The theme's file for a slot (relative to the theme folder), or NULL.
const char *RiThemeFontFile ( int slot );

// Pixel size for a slot: the theme's, else the default.
int RiThemeFontSize ( int slot );

// Default pixel size for a slot.
int RiThemeFontDefaultSize ( int slot );

// Slot name as used in theme.txt ("small", "normal", "large", "mono", "display").
const char *RiThemeFontSlotName ( int slot );

#endif

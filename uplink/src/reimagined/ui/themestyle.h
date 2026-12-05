// ReImagined (GW-3): drawing style switches chosen by the current theme.
//
// A theme's theme.txt may contain lines of the form
//
//     Style <key> <value>
//
// Known keys (all optional; anything else is kept but unused):
//
//     buttons   classic | glass     shape of buttons and text boxes
//     glow      0 | 1               soft glow around highlighted glass buttons
//     opacity   10..100             glass fill opacity in percent (default 70)
//
// The original theme has no Style lines, so every switch reads as "classic".

#ifndef RI_UI_THEMESTYLE_H
#define RI_UI_THEMESTYLE_H

// Forget every style switch (called before a theme.txt is read).
void RiThemeStyleReset ();

// Reads one theme.txt line. Returns true if it was a Style line (valid or not),
// so the caller does not also treat it as a colour.
bool RiThemeStyleParseLine ( const char *line );

// The value for a key, or NULL when the theme does not set it.
const char *RiThemeStyleGet ( const char *key );

// True when the key is set to this value (case-insensitive).
bool RiThemeStyleIs ( const char *key, const char *value );

// The value as a whole number, or fallback when unset or not a number.
int RiThemeStyleInt ( const char *key, int fallback );

// Shorthands for the switches the renderer checks.
bool RiThemeGlassButtons ();
bool RiThemeGlow ();
bool RiThemeBlur ();              // GW-8: Style blur 1 (needs glass); the graphics_blur option can still turn it off
float RiThemeGlassOpacity ();     // 0.1 .. 1.0

#endif

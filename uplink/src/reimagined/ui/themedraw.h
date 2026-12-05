// ReImagined (GW-3): drawing primitives for the glass theme style.
//
// Plain OpenGL 1.x quads with alpha blending, in logical screen pixels, so they
// work with A1 scaling, safe mode and the software renderer CI uses. Each call
// saves and restores the GL state it changes.

#ifndef RI_UI_THEMEDRAW_H
#define RI_UI_THEMEDRAW_H

struct RiRGB { float r, g, b; };

// Mix of two colours; t = 0 gives a, t = 1 gives b.
RiRGB RiMix ( RiRGB a, RiRGB b, float t );

// Filled rectangle, top colour fading to bottom colour.
void RiDrawVGradient ( int x, int y, int w, int h, RiRGB top, float topAlpha, RiRGB bottom, float bottomAlpha );

// 1 px outline inside the rectangle, drawn as quads (no glLineWidth).
void RiDrawOutline ( int x, int y, int w, int h, RiRGB colour, float alpha );

// Soft glow around the outside of the rectangle, radius px wide.
void RiDrawGlow ( int x, int y, int w, int h, RiRGB colour, float alpha, int radius );

// A theme colour by name, or fallback if the theme does not define it (no warning).
RiRGB RiThemeColour ( const char *name, RiRGB fallback );

// Glass button or text box background in the theme's button colours. Draws the
// glow outside the rectangle, so call it before setting a scissor box.
void RiDrawGlassButtonGlow ( int x, int y, int w, int h, bool highlighted, bool clicked );
void RiDrawGlassButton ( int x, int y, int w, int h, bool highlighted, bool clicked );

// ReImagined (GW-6): glass panel (message boxes, scrolling text boxes) in the
// theme's PanelBackground colours, with the GlassBorder edge and a soft glow.
// The glow is outside the rectangle, so draw before setting a scissor box.
void RiDrawGlassPanel ( int x, int y, int w, int h, bool glow );

#endif

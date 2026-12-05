// ReImagined (GW-5): sharp scaling support for pixel-based GL calls.
//
// With sharp scaling the scene is drawn at GciGetRenderScale() times the logical size,
// while the game keeps passing logical pixel values. glScissor and glLineWidth take
// window pixels, so the game build force-includes this header (see CMakeLists.txt) and
// they are routed through gucci, which multiplies by the render scale. At render scale 1
// (sharp scaling off, safe mode, no enlargement) the calls are unchanged.
//
// The header pulls in the platform GL header first so the redirect never touches its
// declarations.

#ifndef GUCCI_PIXEL_H
#define GUCCI_PIXEL_H

#ifdef __cplusplus

#ifdef WIN32
#include <winsock2.h>
#include <windows.h>
#endif
#include <GL/gl.h>

void GciScissor ( GLint x, GLint y, GLsizei width, GLsizei height );
void GciLineWidth ( GLfloat width );

#define glScissor   GciScissor
#define glLineWidth GciLineWidth

#endif // __cplusplus

#endif // GUCCI_PIXEL_H

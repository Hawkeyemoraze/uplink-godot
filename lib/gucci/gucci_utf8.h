// ReImagined (D1-core): UTF-8 text path for Gucci.
//
// All text that reaches the renderer is treated as UTF-8. The Dev CD's own text
// is 8-bit Windows-1252/Latin-1 (string literals, typed input, old saves), so the
// decoder is lenient: every byte that is not part of a valid UTF-8 sequence is
// taken as a Windows-1252 character. That way old 8-bit strings, new UTF-8
// locale strings and strings that mix both (a translated template with a typed
// Latin-1 agent name pasted in) all render correctly.

#ifndef _included_gucci_utf8_h
#define _included_gucci_utf8_h

#include <stddef.h>
#include <string>

// Decodes one character starting at text[0]. Returns the number of bytes used
// (at least 1 unless *text is 0) and stores the code point in *codepoint.
// Invalid or truncated UTF-8 consumes one byte, decoded as Windows-1252.
int GciUtf8Decode ( const char *text, unsigned int *codepoint );

// Appends the UTF-8 encoding of codepoint to out.
void GciUtf8Append ( std::string &out, unsigned int codepoint );

// True if text is pure 7-bit ASCII (the fast path: nothing to convert).
bool GciIsAscii ( const char *text );

// Rewrites text as clean, valid UTF-8 (see the lenient rules above).
// Returns text itself when it is already clean, otherwise out.c_str().
const char *GciNormaliseText ( const char *text, std::string &out );

// Number of characters (code points) in text, with the same lenient decoding.
int GciUtf8Length ( const char *text );

// Byte offset of the start of the character that contains byte offset `offset`,
// so a byte position never ends up in the middle of a multi-byte character.
size_t GciUtf8CharStart ( const char *text, size_t offset );

// Copies at most dstsize-1 bytes of src into dst without cutting a multi-byte
// character in half, and always zero-terminates (if dstsize > 0).
void GciUtf8Copy ( char *dst, const char *src, size_t dstsize );

#endif

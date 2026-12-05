// ReImagined (D1-core): UTF-8 text path for Gucci. See gucci_utf8.h.
// Keep this file 7-bit ASCII: MSVC compiles the tree with /source-charset:windows-1252.

#include <string.h>

#include "gucci_utf8.h"

// Windows-1252 0x80..0x9F (Latin-1 has C1 control codes there; the Dev CD's
// Windows build used 1252, so curly quotes and dashes come out right).
static const unsigned short cp1252_high [32] = {
	0x20AC, 0xFFFD, 0x201A, 0x0192, 0x201E, 0x2026, 0x2020, 0x2021,
	0x02C6, 0x2030, 0x0160, 0x2039, 0x0152, 0xFFFD, 0x017D, 0xFFFD,
	0xFFFD, 0x2018, 0x2019, 0x201C, 0x201D, 0x2022, 0x2013, 0x2014,
	0x02DC, 0x2122, 0x0161, 0x203A, 0x0153, 0xFFFD, 0x017E, 0x0178
};

static unsigned int Cp1252ToUnicode ( unsigned char c )
{
	if ( c >= 0x80 && c < 0xA0 ) return cp1252_high [c - 0x80];
	return c;
}

int GciUtf8Decode ( const char *text, unsigned int *codepoint )
{
	const unsigned char *s = (const unsigned char *) text;
	unsigned char c = s[0];

	if ( c == 0 )    { *codepoint = 0; return 0; }
	if ( c < 0x80 )  { *codepoint = c; return 1; }

	int extra;
	unsigned int cp, min;
	if      ( (c & 0xE0) == 0xC0 ) { extra = 1; cp = c & 0x1F; min = 0x80; }
	else if ( (c & 0xF0) == 0xE0 ) { extra = 2; cp = c & 0x0F; min = 0x800; }
	else if ( (c & 0xF8) == 0xF0 ) { extra = 3; cp = c & 0x07; min = 0x10000; }
	else { *codepoint = Cp1252ToUnicode ( c ); return 1; }

	for ( int i = 1; i <= extra; ++i ) {
		if ( (s[i] & 0xC0) != 0x80 ) { *codepoint = Cp1252ToUnicode ( c ); return 1; }
		cp = (cp << 6) | (s[i] & 0x3F);
	}

	// Reject overlong forms, UTF-16 surrogates and out-of-range values.
	if ( cp < min || cp > 0x10FFFF || (cp >= 0xD800 && cp <= 0xDFFF) ) {
		*codepoint = Cp1252ToUnicode ( c );
		return 1;
	}

	*codepoint = cp;
	return extra + 1;
}

void GciUtf8Append ( std::string &out, unsigned int cp )
{
	if ( cp < 0x80 ) {
		out += (char) cp;
	}
	else if ( cp < 0x800 ) {
		out += (char) (0xC0 | (cp >> 6));
		out += (char) (0x80 | (cp & 0x3F));
	}
	else if ( cp < 0x10000 ) {
		out += (char) (0xE0 | (cp >> 12));
		out += (char) (0x80 | ((cp >> 6) & 0x3F));
		out += (char) (0x80 | (cp & 0x3F));
	}
	else {
		out += (char) (0xF0 | (cp >> 18));
		out += (char) (0x80 | ((cp >> 12) & 0x3F));
		out += (char) (0x80 | ((cp >> 6) & 0x3F));
		out += (char) (0x80 | (cp & 0x3F));
	}
}

bool GciIsAscii ( const char *text )
{
	for ( const unsigned char *s = (const unsigned char *) text; *s; ++s )
		if ( *s >= 0x80 ) return false;
	return true;
}

const char *GciNormaliseText ( const char *text, std::string &out )
{
	if ( !text ) return "";
	if ( GciIsAscii ( text ) ) return text;

	// Already valid UTF-8? Then nothing to do either.
	bool clean = true;
	const char *p = text;
	while ( *p ) {
		unsigned int cp;
		int n = GciUtf8Decode ( p, &cp );
		if ( n == 1 && (unsigned char) *p >= 0x80 ) { clean = false; break; }
		p += n;
	}
	if ( clean ) return text;

	out.clear ();
	out.reserve ( strlen ( text ) * 2 );
	p = text;
	while ( *p ) {
		unsigned int cp;
		p += GciUtf8Decode ( p, &cp );
		GciUtf8Append ( out, cp );
	}
	return out.c_str ();
}

int GciUtf8Length ( const char *text )
{
	int count = 0;
	unsigned int cp;
	while ( *text ) {
		text += GciUtf8Decode ( text, &cp );
		++count;
	}
	return count;
}

size_t GciUtf8CharStart ( const char *text, size_t offset )
{
	const unsigned char *s = (const unsigned char *) text;
	if ( (s[offset] & 0xC0) != 0x80 ) return offset;

	// Walk back over at most 3 continuation bytes, then check that the
	// sequence starting there really covers `offset`.
	size_t start = offset;
	for ( int i = 0; i < 3 && start > 0 && (s[start] & 0xC0) == 0x80; ++i )
		--start;

	unsigned int cp;
	int n = GciUtf8Decode ( text + start, &cp );
	if ( start + n > offset ) return start;
	return offset;
}

void GciUtf8Copy ( char *dst, const char *src, size_t dstsize )
{
	if ( dstsize == 0 ) return;
	size_t used = 0;
	unsigned int cp;
	while ( src[used] ) {
		int n = GciUtf8Decode ( src + used, &cp );
		if ( used + n > dstsize - 1 ) break;
		used += n;
	}
	memcpy ( dst, src, used );
	dst[used] = '\0';
}

// ReImagined (D1-core): minimal JSON reader for locale files. See ut_json.h.
// Keep this file 7-bit ASCII: MSVC compiles the tree with /source-charset:windows-1252.

#include <stdio.h>
#include <string.h>

#include "reimagined/localization/ut_json.h"

namespace {

class Parser
{
public:
	Parser ( const std::string &t, UtJsonPairs &o, std::vector<std::string> *w )
		: text ( t ), pos ( 0 ), out ( o ), warnings ( w ), depth ( 0 ) {}

	bool Run ( std::string &error )
	{
		// Skip a UTF-8 BOM.
		if ( text.compare ( 0, 3, "\xEF\xBB\xBF" ) == 0 ) pos = 3;
		SkipSpace ();
		if ( !ParseObject ( "" ) ) { error = err; return false; }
		SkipSpace ();
		if ( pos != text.size () ) { Fail ( "unexpected data after the top-level object" ); error = err; return false; }
		return true;
	}

private:
	const std::string &text;
	size_t pos;
	UtJsonPairs &out;
	std::vector<std::string> *warnings;
	std::string err;
	int depth;

	int Line () const
	{
		int line = 1;
		for ( size_t i = 0; i < pos && i < text.size (); ++i )
			if ( text[i] == '\n' ) ++line;
		return line;
	}

	bool Fail ( const char *message )
	{
		if ( err.empty () ) {
			char buf [256];
			snprintf ( buf, sizeof ( buf ), "line %d: %s", Line (), message );
			err = buf;
		}
		return false;
	}

	void Warn ( const std::string &message )
	{
		if ( !warnings ) return;
		char buf [32];
		snprintf ( buf, sizeof ( buf ), "line %d: ", Line () );
		warnings->push_back ( buf + message );
	}

	void SkipSpace ()
	{
		while ( pos < text.size () ) {
			char c = text[pos];
			if ( c == ' ' || c == '\t' || c == '\r' || c == '\n' ) ++pos;
			else break;
		}
	}

	bool Expect ( char c )
	{
		SkipSpace ();
		if ( pos < text.size () && text[pos] == c ) { ++pos; return true; }
		char buf [32];
		snprintf ( buf, sizeof ( buf ), "expected '%c'", c );
		return Fail ( buf );
	}

	static void AppendUtf8 ( std::string &s, unsigned int cp )
	{
		if ( cp < 0x80 ) s += (char) cp;
		else if ( cp < 0x800 ) { s += (char) (0xC0 | (cp >> 6)); s += (char) (0x80 | (cp & 0x3F)); }
		else if ( cp < 0x10000 ) {
			s += (char) (0xE0 | (cp >> 12)); s += (char) (0x80 | ((cp >> 6) & 0x3F)); s += (char) (0x80 | (cp & 0x3F));
		}
		else {
			s += (char) (0xF0 | (cp >> 18)); s += (char) (0x80 | ((cp >> 12) & 0x3F));
			s += (char) (0x80 | ((cp >> 6) & 0x3F)); s += (char) (0x80 | (cp & 0x3F));
		}
	}

	bool ParseHex4 ( unsigned int &v )
	{
		if ( pos + 4 > text.size () ) return Fail ( "truncated \\u escape" );
		v = 0;
		for ( int i = 0; i < 4; ++i ) {
			char c = text[pos++];
			v <<= 4;
			if      ( c >= '0' && c <= '9' ) v |= c - '0';
			else if ( c >= 'a' && c <= 'f' ) v |= c - 'a' + 10;
			else if ( c >= 'A' && c <= 'F' ) v |= c - 'A' + 10;
			else return Fail ( "bad hex digit in \\u escape" );
		}
		return true;
	}

	bool ParseString ( std::string &s )
	{
		SkipSpace ();
		if ( pos >= text.size () || text[pos] != '"' ) return Fail ( "expected a string" );
		++pos;
		s.clear ();
		while ( true ) {
			if ( pos >= text.size () ) return Fail ( "unterminated string" );
			char c = text[pos++];
			if ( c == '"' ) return true;
			if ( (unsigned char) c < 0x20 ) return Fail ( "raw control character in string (use \\n)" );
			if ( c != '\\' ) { s += c; continue; }
			if ( pos >= text.size () ) return Fail ( "unterminated escape" );
			char e = text[pos++];
			switch ( e ) {
				case '"':  s += '"';  break;
				case '\\': s += '\\'; break;
				case '/':  s += '/';  break;
				case 'b':  s += '\b'; break;
				case 'f':  s += '\f'; break;
				case 'n':  s += '\n'; break;
				case 'r':  s += '\r'; break;
				case 't':  s += '\t'; break;
				case 'u': {
					unsigned int cp;
					if ( !ParseHex4 ( cp ) ) return false;
					if ( cp >= 0xD800 && cp <= 0xDBFF ) {
						unsigned int lo;
						if ( pos + 2 > text.size () || text[pos] != '\\' || text[pos+1] != 'u' )
							return Fail ( "unpaired UTF-16 surrogate" );
						pos += 2;
						if ( !ParseHex4 ( lo ) ) return false;
						if ( lo < 0xDC00 || lo > 0xDFFF ) return Fail ( "unpaired UTF-16 surrogate" );
						cp = 0x10000 + ((cp - 0xD800) << 10) + (lo - 0xDC00);
					}
					else if ( cp >= 0xDC00 && cp <= 0xDFFF ) {
						return Fail ( "unpaired UTF-16 surrogate" );
					}
					if ( cp == 0 ) return Fail ( "\\u0000 is not allowed" );
					AppendUtf8 ( s, cp );
					break;
				}
				default: return Fail ( "unknown escape sequence" );
			}
		}
	}

	// Skips any JSON value we don't use (numbers, literals, arrays).
	bool SkipValue ()
	{
		SkipSpace ();
		if ( pos >= text.size () ) return Fail ( "expected a value" );
		char c = text[pos];
		if ( c == '"' ) { std::string dummy; return ParseString ( dummy ); }
		if ( c == '[' || c == '{' ) {
			if ( ++depth > 64 ) return Fail ( "nesting too deep" );
			char close = (c == '[') ? ']' : '}';
			++pos;
			SkipSpace ();
			if ( pos < text.size () && text[pos] == close ) { ++pos; --depth; return true; }
			while ( true ) {
				if ( c == '{' ) {
					std::string k;
					if ( !ParseString ( k ) || !Expect ( ':' ) ) return false;
				}
				if ( !SkipValue () ) return false;
				SkipSpace ();
				if ( pos < text.size () && text[pos] == ',' ) { ++pos; continue; }
				if ( !Expect ( close ) ) return false;
				--depth;
				return true;
			}
		}
		// number / true / false / null
		size_t start = pos;
		while ( pos < text.size () && strchr ( "+-.0123456789eEtruefalsn", text[pos] ) ) ++pos;
		if ( pos == start ) return Fail ( "unexpected character" );
		return true;
	}

	bool ParseObject ( const std::string &prefix )
	{
		if ( ++depth > 64 ) return Fail ( "nesting too deep" );
		if ( !Expect ( '{' ) ) return false;
		SkipSpace ();
		if ( pos < text.size () && text[pos] == '}' ) { ++pos; --depth; return true; }

		while ( true ) {
			std::string key;
			if ( !ParseString ( key ) ) return false;
			if ( key.empty () ) return Fail ( "empty key" );
			if ( !Expect ( ':' ) ) return false;

			std::string full = prefix.empty () ? key : prefix + "." + key;

			SkipSpace ();
			if ( pos >= text.size () ) return Fail ( "expected a value" );
			char c = text[pos];
			if ( c == '{' ) {
				if ( !ParseObject ( full ) ) return false;
			}
			else if ( c == '"' ) {
				std::string value;
				if ( !ParseString ( value ) ) return false;
				out.push_back ( std::make_pair ( full, value ) );
			}
			else {
				Warn ( "value of '" + full + "' is not a string or object; ignored" );
				if ( !SkipValue () ) return false;
			}

			SkipSpace ();
			if ( pos < text.size () && text[pos] == ',' ) { ++pos; continue; }
			if ( !Expect ( '}' ) ) return false;
			--depth;
			return true;
		}
	}
};

} // namespace

bool UtJsonParseFlat ( const std::string &text, UtJsonPairs &out,
                       std::string &error, std::vector<std::string> *warnings )
{
	out.clear ();
	Parser parser ( text, out, warnings );
	return parser.Run ( error );
}

std::string UtJsonEscape ( const std::string &text )
{
	std::string s;
	s.reserve ( text.size () + 8 );
	for ( size_t i = 0; i < text.size (); ++i ) {
		unsigned char c = (unsigned char) text[i];
		switch ( c ) {
			case '"':  s += "\\\""; break;
			case '\\': s += "\\\\"; break;
			case '\n': s += "\\n";  break;
			case '\r': s += "\\r";  break;
			case '\t': s += "\\t";  break;
			default:
				if ( c < 0x20 ) {
					char buf [8];
					snprintf ( buf, sizeof ( buf ), "\\u%04x", c );
					s += buf;
				}
				else s += (char) c;
		}
	}
	return s;
}

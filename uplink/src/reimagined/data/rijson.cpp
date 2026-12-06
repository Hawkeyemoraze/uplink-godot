// ReImagined (D2-a): small JSON reader. See rijson.h.

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "reimagined/data/rijson.h"

// --------------------------------------------------------------------------
// RiJson accessors

const RiJson *RiJson::Get ( const char *key ) const
{
    if ( type != OBJECT || !key ) return NULL;
    for ( size_t i = 0; i < members.size (); ++i )
        if ( members[i].first == key )
            return &members[i].second;
    return NULL;
}

int RiJson::GetInt ( const char *key, int def, bool *ok ) const
{
    const RiJson *v = Get ( key );
    if ( !v ) return def;
    if ( !v->IsNumber () ) { if ( ok ) *ok = false; return def; }
    double d = v->number;
    if ( d > 2147483647.0 || d < -2147483648.0 ) { if ( ok ) *ok = false; return def; }
    return (int) ( d < 0 ? d - 0.5 : d + 0.5 );
}

bool RiJson::GetBool ( const char *key, bool def, bool *ok ) const
{
    const RiJson *v = Get ( key );
    if ( !v ) return def;
    if ( !v->IsBool () ) { if ( ok ) *ok = false; return def; }
    return v->boolean;
}

std::string RiJson::GetString ( const char *key, const char *def, bool *ok ) const
{
    const RiJson *v = Get ( key );
    if ( !v ) return def ? std::string ( def ) : std::string ();
    if ( !v->IsString () ) { if ( ok ) *ok = false; return def ? std::string ( def ) : std::string (); }
    return v->string;
}

const char *RiJson::TypeName ( Type t )
{
    switch ( t ) {
        case NUL:    return "null";
        case BOOL:   return "boolean";
        case NUMBER: return "number";
        case STRING: return "string";
        case ARRAY:  return "array";
        case OBJECT: return "object";
    }
    return "?";
}

// --------------------------------------------------------------------------
// Parser

namespace {

struct Parser
{
    const char *p;
    const char *end;
    int line;
    std::string error;

    bool Fail ( const char *msg )
    {
        if ( error.empty () ) {
            char buf[256];
            snprintf ( buf, sizeof(buf), "line %d: %s", line, msg );
            error = buf;
        }
        return false;
    }

    // Skips whitespace and comments.
    bool SkipSpace ()
    {
        while ( p < end ) {
            char c = *p;
            if ( c == '\n' ) { ++line; ++p; }
            else if ( c == ' ' || c == '\t' || c == '\r' ) ++p;
            else if ( c == '/' && p + 1 < end && p[1] == '/' ) {
                while ( p < end && *p != '\n' ) ++p;
            }
            else if ( c == '/' && p + 1 < end && p[1] == '*' ) {
                p += 2;
                while ( p < end && !( *p == '*' && p + 1 < end && p[1] == '/' ) ) {
                    if ( *p == '\n' ) ++line;
                    ++p;
                }
                if ( p >= end ) return Fail ( "unterminated /* comment" );
                p += 2;
            }
            else break;
        }
        return true;
    }

    static void AppendUtf8 ( std::string &s, unsigned long cp )
    {
        if ( cp < 0x80 ) s += (char) cp;
        else if ( cp < 0x800 ) {
            s += (char) ( 0xC0 | ( cp >> 6 ) );
            s += (char) ( 0x80 | ( cp & 0x3F ) );
        }
        else if ( cp < 0x10000 ) {
            s += (char) ( 0xE0 | ( cp >> 12 ) );
            s += (char) ( 0x80 | ( ( cp >> 6 ) & 0x3F ) );
            s += (char) ( 0x80 | ( cp & 0x3F ) );
        }
        else {
            s += (char) ( 0xF0 | ( cp >> 18 ) );
            s += (char) ( 0x80 | ( ( cp >> 12 ) & 0x3F ) );
            s += (char) ( 0x80 | ( ( cp >> 6 ) & 0x3F ) );
            s += (char) ( 0x80 | ( cp & 0x3F ) );
        }
    }

    bool Hex4 ( unsigned long &out )
    {
        if ( end - p < 4 ) return Fail ( "truncated \\u escape" );
        out = 0;
        for ( int i = 0; i < 4; ++i ) {
            char c = *p++;
            out <<= 4;
            if ( c >= '0' && c <= '9' ) out |= c - '0';
            else if ( c >= 'a' && c <= 'f' ) out |= c - 'a' + 10;
            else if ( c >= 'A' && c <= 'F' ) out |= c - 'A' + 10;
            else return Fail ( "bad \\u escape" );
        }
        return true;
    }

    bool ParseString ( std::string &out )
    {
        // *p == '"'
        ++p;
        out.clear ();
        while ( true ) {
            if ( p >= end ) return Fail ( "unterminated string" );
            char c = *p++;
            if ( c == '"' ) return true;
            if ( c == '\n' ) return Fail ( "newline inside a string (use \\n, or an array of lines)" );
            if ( c != '\\' ) { out += c; continue; }
            if ( p >= end ) return Fail ( "unterminated string" );
            char e = *p++;
            switch ( e ) {
                case '"':  out += '"';  break;
                case '\\': out += '\\'; break;
                case '/':  out += '/';  break;
                case 'b':  out += '\b'; break;
                case 'f':  out += '\f'; break;
                case 'n':  out += '\n'; break;
                case 'r':  out += '\r'; break;
                case 't':  out += '\t'; break;
                case 'u': {
                    unsigned long cp;
                    if ( !Hex4 ( cp ) ) return false;
                    if ( cp >= 0xD800 && cp <= 0xDBFF ) {
                        unsigned long lo;
                        if ( end - p < 6 || p[0] != '\\' || p[1] != 'u' ) return Fail ( "unpaired surrogate in \\u escape" );
                        p += 2;
                        if ( !Hex4 ( lo ) ) return false;
                        if ( lo < 0xDC00 || lo > 0xDFFF ) return Fail ( "unpaired surrogate in \\u escape" );
                        cp = 0x10000 + ( ( cp - 0xD800 ) << 10 ) + ( lo - 0xDC00 );
                    }
                    AppendUtf8 ( out, cp );
                    break;
                }
                default: return Fail ( "unknown escape in string" );
            }
        }
    }

    bool ParseValue ( RiJson &v, int depth )
    {
        if ( depth > 64 ) return Fail ( "nesting too deep" );
        if ( !SkipSpace () ) return false;
        if ( p >= end ) return Fail ( "unexpected end of file" );
        v.line = line;
        char c = *p;

        if ( c == '{' ) {
            v.type = RiJson::OBJECT;
            ++p;
            while ( true ) {
                if ( !SkipSpace () ) return false;
                if ( p >= end ) return Fail ( "unterminated object" );
                if ( *p == '}' ) { ++p; return true; }
                if ( *p != '"' ) return Fail ( "expected a \"key\" in object" );
                std::string key;
                if ( !ParseString ( key ) ) return false;
                if ( !SkipSpace () ) return false;
                if ( p >= end || *p != ':' ) return Fail ( "expected ':' after key" );
                ++p;
                v.members.push_back ( std::make_pair ( key, RiJson () ) );
                if ( !ParseValue ( v.members.back ().second, depth + 1 ) ) return false;
                if ( !SkipSpace () ) return false;
                if ( p < end && *p == ',' ) { ++p; continue; }
                if ( p < end && *p == '}' ) { ++p; return true; }
                return Fail ( "expected ',' or '}' in object" );
            }
        }
        if ( c == '[' ) {
            v.type = RiJson::ARRAY;
            ++p;
            while ( true ) {
                if ( !SkipSpace () ) return false;
                if ( p >= end ) return Fail ( "unterminated array" );
                if ( *p == ']' ) { ++p; return true; }
                v.items.push_back ( RiJson () );
                if ( !ParseValue ( v.items.back (), depth + 1 ) ) return false;
                if ( !SkipSpace () ) return false;
                if ( p < end && *p == ',' ) { ++p; continue; }
                if ( p < end && *p == ']' ) { ++p; return true; }
                return Fail ( "expected ',' or ']' in array" );
            }
        }
        if ( c == '"' ) {
            v.type = RiJson::STRING;
            return ParseString ( v.string );
        }
        if ( c == '-' || ( c >= '0' && c <= '9' ) ) {
            const char *start = p;
            if ( *p == '-' ) ++p;
            while ( p < end && ( ( *p >= '0' && *p <= '9' ) || *p == '.' || *p == 'e' || *p == 'E' || *p == '+' || *p == '-' ) ) ++p;
            std::string num ( start, p - start );
            char *stop = NULL;
            v.type = RiJson::NUMBER;
            v.number = strtod ( num.c_str (), &stop );
            if ( !stop || *stop != '\0' ) return Fail ( "bad number" );
            return true;
        }
        if ( end - p >= 4 && strncmp ( p, "true", 4 ) == 0 )  { p += 4; v.type = RiJson::BOOL; v.boolean = true;  return true; }
        if ( end - p >= 5 && strncmp ( p, "false", 5 ) == 0 ) { p += 5; v.type = RiJson::BOOL; v.boolean = false; return true; }
        if ( end - p >= 4 && strncmp ( p, "null", 4 ) == 0 )  { p += 4; v.type = RiJson::NUL; return true; }
        return Fail ( "unexpected character" );
    }
};

}   // namespace

bool RiJsonParse ( const std::string &text, RiJson &out, std::string &error )
{
    Parser ps;
    ps.p = text.data ();
    ps.end = text.data () + text.size ();
    ps.line = 1;

    if ( ps.end - ps.p >= 3 && (unsigned char) ps.p[0] == 0xEF && (unsigned char) ps.p[1] == 0xBB && (unsigned char) ps.p[2] == 0xBF )
        ps.p += 3;

    out = RiJson ();
    bool ok = ps.ParseValue ( out, 0 ) && ps.SkipSpace ();
    if ( ok && ps.p < ps.end ) ok = ps.Fail ( "unexpected text after the end of the document" );
    if ( !ok ) { error = ps.error; out = RiJson (); }
    return ok;
}

bool RiReadWholeFile ( const char *path, std::string &out )
{
    out.clear ();
    if ( !path ) return false;
    FILE *f = fopen ( path, "rb" );
    if ( !f ) return false;
    char buf[8192];
    size_t n;
    while ( ( n = fread ( buf, 1, sizeof(buf), f ) ) > 0 )
        out.append ( buf, n );
    fclose ( f );
    return true;
}


// ---- building and writing (saves v2) ----------------------------------------------

RiJson &RiJson::Set ( const char *key, const RiJson &value )
{
    if ( type != OBJECT ) { type = OBJECT; members.clear (); }
    for ( size_t i = 0; i < members.size (); ++i )
        if ( members [i].first == key ) { members [i].second = value; return *this; }
    members.push_back ( std::make_pair ( std::string ( key ), value ) );
    return *this;
}

RiJson *RiJson::GetMutable ( const char *key )
{
    if ( type != OBJECT ) return NULL;
    for ( size_t i = 0; i < members.size (); ++i )
        if ( members [i].first == key ) return &members [i].second;
    return NULL;
}

bool RiJson::Remove ( const char *key )
{
    if ( type != OBJECT ) return false;
    for ( size_t i = 0; i < members.size (); ++i )
        if ( members [i].first == key ) { members.erase ( members.begin () + i ); return true; }
    return false;
}

static void RiJsonWriteString ( std::string &out, const std::string &s )
{
    out += '"';
    for ( size_t i = 0; i < s.size (); ++i ) {
        unsigned char c = (unsigned char) s [i];
        switch ( c ) {
            case '"':  out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default:
                if ( c < 0x20 ) { char b [8]; snprintf ( b, sizeof ( b ), "\\u%04x", c ); out += b; }
                else out += (char) c;   // UTF-8 bytes pass through
        }
    }
    out += '"';
}

static void RiJsonWriteValue ( std::string &out, const RiJson &v, bool pretty, int depth )
{
    std::string pad  = pretty ? "\n" + std::string ( (size_t) ( depth + 1 ) * 2, ' ' ) : "";
    std::string pad0 = pretty ? "\n" + std::string ( (size_t) depth * 2, ' ' ) : "";
    switch ( v.type ) {
        case RiJson::NUL:    out += "null"; break;
        case RiJson::BOOL:   out += v.boolean ? "true" : "false"; break;
        case RiJson::NUMBER: {
            char b [40];
            double d = v.number;
            if ( d == d && d >= -9007199254740992.0 && d <= 9007199254740992.0 && d == (double) (long long) d )
                snprintf ( b, sizeof ( b ), "%lld", (long long) d );
            else if ( d != d || d > 1.7e308 || d < -1.7e308 )
                snprintf ( b, sizeof ( b ), "null" );          // JSON has no NaN or infinity
            else
                snprintf ( b, sizeof ( b ), "%.17g", d );
            out += b;
            break;
        }
        case RiJson::STRING: RiJsonWriteString ( out, v.string ); break;
        case RiJson::ARRAY:
            out += '[';
            for ( size_t i = 0; i < v.items.size (); ++i ) {
                if ( i ) out += ',';
                out += pad;
                RiJsonWriteValue ( out, v.items [i], pretty, depth + 1 );
            }
            if ( !v.items.empty () ) out += pad0;
            out += ']';
            break;
        case RiJson::OBJECT:
            out += '{';
            for ( size_t i = 0; i < v.members.size (); ++i ) {
                if ( i ) out += ',';
                out += pad;
                RiJsonWriteString ( out, v.members [i].first );
                out += pretty ? ": " : ":";
                RiJsonWriteValue ( out, v.members [i].second, pretty, depth + 1 );
            }
            if ( !v.members.empty () ) out += pad0;
            out += '}';
            break;
    }
}

std::string RiJsonWrite ( const RiJson &value, bool pretty )
{
    std::string out;
    RiJsonWriteValue ( out, value, pretty, 0 );
    return out;
}

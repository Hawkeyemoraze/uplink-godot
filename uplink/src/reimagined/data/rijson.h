// ReImagined (D2-a): small JSON reader for game data and mod manifests.
//
// Builds a read-only tree. Accepts plain JSON plus two conveniences for
// hand-written mod files: // and /* */ comments, and a trailing comma before
// a closing ] or }. Strings stay UTF-8 (\uXXXX escapes are decoded to UTF-8).
// A UTF-8 byte order mark is skipped.

#ifndef _included_reimagined_rijson_h
#define _included_reimagined_rijson_h

#include <string>
#include <vector>
#include <utility>

class RiJson
{
public:
    enum Type { NUL = 0, BOOL, NUMBER, STRING, ARRAY, OBJECT };

    RiJson () : type(NUL), boolean(false), number(0.0), line(0) {}

    Type        type;
    bool        boolean;
    double      number;
    std::string string;
    std::vector<RiJson> items;                                 // ARRAY
    std::vector< std::pair<std::string, RiJson> > members;     // OBJECT, in file order
    int         line;                                          // where the value starts (1-based)

    bool IsNull   () const { return type == NUL; }
    bool IsBool   () const { return type == BOOL; }
    bool IsNumber () const { return type == NUMBER; }
    bool IsString () const { return type == STRING; }
    bool IsArray  () const { return type == ARRAY; }
    bool IsObject () const { return type == OBJECT; }

    // Object member lookup; NULL if this is not an object or the key is missing.
    const RiJson *Get ( const char *key ) const;
    bool Has ( const char *key ) const { return Get ( key ) != NULL; }

    // Typed member access with defaults. 'ok' (optional) is cleared when the
    // member exists but has the wrong type.
    int         GetInt    ( const char *key, int def, bool *ok = NULL ) const;
    bool        GetBool   ( const char *key, bool def, bool *ok = NULL ) const;
    std::string GetString ( const char *key, const char *def, bool *ok = NULL ) const;

    static const char *TypeName ( Type t );

    // ---- building (saves v2, docs/reimagined/SAVES.md) ----
    static RiJson Object ()                     { RiJson j; j.type = OBJECT; return j; }
    static RiJson Array  ()                     { RiJson j; j.type = ARRAY; return j; }
    static RiJson Num    ( double v )           { RiJson j; j.type = NUMBER; j.number = v; return j; }
    static RiJson Str    ( const std::string &v ) { RiJson j; j.type = STRING; j.string = v; return j; }
    static RiJson Str    ( const char *v )        { return Str ( std::string ( v ? v : "" ) ); }   // also takes an RiString field (TEXT.md)
    static RiJson Bool   ( bool v )             { RiJson j; j.type = BOOL; j.boolean = v; return j; }
    // Sets (or replaces) an object member and returns *this, so calls chain.
    RiJson &Set  ( const char *key, const RiJson &value );
    RiJson &Push ( const RiJson &value )        { items.push_back ( value ); return *this; }
    // Mutable member lookup (for migrations); NULL when missing.
    RiJson *GetMutable ( const char *key );
    // Removes a member; true if it was there.
    bool Remove ( const char *key );
};

// Parses 'text'. Returns true on success; on failure 'error' holds "line N: message".
bool RiJsonParse ( const std::string &text, RiJson &out, std::string &error );

// Writes 'value' as JSON (members in their stored order, so output is deterministic).
// Whole numbers within +-2^53 are written without a fraction. pretty adds newlines and
// two-space indents.
std::string RiJsonWrite ( const RiJson &value, bool pretty = false );

// Reads a whole file into 'out' (binary). Returns false if it can't be opened.
bool RiReadWholeFile ( const char *path, std::string &out );

#endif

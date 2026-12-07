// ReImagined (UTF-8 strings phase, docs/reimagined/TEXT.md): a growable UTF-8 text field.
//
// RiString replaces the engine's fixed `char name [SIZE_...]` fields. It holds any length of UTF-8, so a long
// name, template or translation is never cut or asserted on. It reads like the old array where code only reads
// it (strcmp, printf through .c_str (), passing to a `const char *` parameter), and it refuses the old writes at
// compile time, so every place that wrote into the array has to be changed on purpose:
//
//   field = text;                  // was UplinkStrncpy ( field, text, sizeof ( field ) ) or strcpy
//   printf ( "%s", field.c_str () );  // a class through "..." is undefined: tools/dev/check-varargs.sh catches it
//   SaveDynamicString ( field, file ) / LoadDynamicStringStatic ( field, ANY, file )   // see app/serialise.h
//
// Never take sizeof() of an RiString (it is the size of the object, not of the text): tools/dev/check-text-fields.sh.
// There is no conversion to `char *`: make the receiving parameter `const char *` instead.
#ifndef REIMAGINED_TEXT_RISTRING_H
#define REIMAGINED_TEXT_RISTRING_H

#include <stddef.h>
#include <string>

class RiString
{
public:
    RiString () {}
    explicit RiString ( const char *text ) : s_ ( text ? text : "" ) {}
    explicit RiString ( const std::string &text ) : s_ ( text ) {}

    RiString &operator= ( const char *text )
    {
        if ( !text ) s_.clear ();
        else if ( text != s_.c_str () ) s_ = std::string ( text );   // a copy, so text may point into s_
        return *this;
    }
    RiString &operator= ( const std::string &text ) { s_ = text; return *this; }

    operator const char * () const      { return s_.c_str (); }
    const char *c_str () const          { return s_.c_str (); }
    const std::string &str () const     { return s_; }
    size_t size () const                { return s_.size (); }
    size_t length () const              { return s_.size (); }
    bool empty () const                 { return s_.empty (); }
    void clear ()                       { s_.clear (); }

private:
    std::string s_;
};

// Comparisons compare the text (an old char [N] compared with == compared addresses, which no code relied on).
inline bool operator== ( const RiString &a, const RiString &b )    { return a.str () == b.str (); }
inline bool operator== ( const RiString &a, const std::string &b ) { return a.str () == b; }
inline bool operator== ( const std::string &a, const RiString &b ) { return a == b.str (); }
inline bool operator== ( const RiString &a, const char *b )        { return b && a.str () == b; }
inline bool operator== ( const char *a, const RiString &b )        { return a && b.str () == a; }
inline bool operator!= ( const RiString &a, const RiString &b )    { return !( a == b ); }
inline bool operator!= ( const RiString &a, const std::string &b ) { return !( a == b ); }
inline bool operator!= ( const std::string &a, const RiString &b ) { return !( a == b ); }
inline bool operator!= ( const RiString &a, const char *b )        { return !( a == b ); }
inline bool operator!= ( const char *a, const RiString &b )        { return !( a == b ); }
// Joining with std::string gives a std::string.
inline std::string operator+ ( const std::string &a, const RiString &b ) { return a + b.str (); }
inline std::string operator+ ( const RiString &a, const std::string &b ) { return a.str () + b; }
inline std::string operator+ ( const char *a, const RiString &b )        { return std::string ( a ? a : "" ) + b.str (); }
inline std::string operator+ ( const RiString &a, const char *b )        { return a.str () + ( b ? b : "" ); }

#endif

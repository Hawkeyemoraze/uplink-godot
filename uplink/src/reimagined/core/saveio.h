// ReImagined: small helpers for save-extension payloads (little-endian, as fwrite on x86/x64).
// Header only. Strings are length-prefixed; readers reject absurd lengths.

#ifndef _included_reimagined_saveio_h
#define _included_reimagined_saveio_h

#include <stdio.h>
#include <stdint.h>
#include <string>

inline void RiWriteInt ( FILE *f, int32_t v )            { fwrite ( &v, 4, 1, f ); }
inline void RiWriteI64 ( FILE *f, int64_t v )            { fwrite ( &v, 8, 1, f ); }
inline void RiWriteStr ( FILE *f, const std::string &s ) { RiWriteInt ( f, (int32_t) s.size () ); if ( !s.empty () ) fwrite ( s.data (), 1, s.size (), f ); }

inline bool RiReadInt ( FILE *f, int32_t &v ) { return fread ( &v, 4, 1, f ) == 1; }
inline bool RiReadI64 ( FILE *f, int64_t &v ) { return fread ( &v, 8, 1, f ) == 1; }
inline bool RiReadStr ( FILE *f, std::string &s, int32_t maxlen = 1 << 20 )
{
    int32_t n = 0;
    if ( !RiReadInt ( f, n ) || n < 0 || n > maxlen ) return false;
    s.resize ( (size_t) n );
    return n == 0 || fread ( &s [0], 1, (size_t) n, f ) == (size_t) n;
}
// Element count with a sanity limit.
inline bool RiReadCount ( FILE *f, int32_t &n, int32_t maxcount = 100000 ) { return RiReadInt ( f, n ) && n >= 0 && n <= maxcount; }

#endif

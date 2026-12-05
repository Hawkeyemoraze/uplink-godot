// ReImagined (C3): see serules.h

#include <stdint.h>
#include <string>
#include <map>

#include "reimagined/c3/serules.h"

struct Susp { int points; int day; };
static std::map<std::string, Susp> g_susp;

static std::string Key ( const char *s )
{
    std::string k;
    for ( ; s && *s; ++s ) k += (char) ( ( *s >= 'A' && *s <= 'Z' ) ? *s + 32 : *s );
    return k;
}

int RiSeTier ( float version )
{
    int t = (int) version;
    return t < 1 ? 1 : ( t > 3 ? 3 : t );
}

void RiSeCompanyProfile ( const char *company, RiSeProfile *out )
{
    std::string k = Key ( company );
    uint32_t h = 2166136261u;
    for ( size_t i = 0; i < k.size (); ++i ) { h ^= (unsigned char) k [i]; h *= 16777619u; }
    for ( int i = 0; i < RI_SE_PRETEXTS; ++i ) {
        // mix per trait so all four differ
        uint32_t x = h ^ ( (uint32_t) ( i + 1 ) * 0x9E3779B1u );
        x ^= x >> 15; x *= 0x2C1B3C6Du; x ^= x >> 12;
        out->trait [i] = 20 + (int) ( ( x & 0xFF ) * 60 / 255 );
    }
}

int RiSeChance ( float version, int channel, int pretext, const RiSeProfile &profile, int suspicion )
{
    if ( pretext < 0 || pretext >= RI_SE_PRETEXTS ) return 5;
    int c = 10 + profile.trait [pretext] / 2 + ( channel == RI_SE_PHONE ? 10 : 0 ) + 5 * RiSeTier ( version ) - 10 * suspicion;
    return c < 5 ? 5 : ( c > 90 ? 90 : c );
}

int RiSeMinSecurity ( float version )   { return 4 - RiSeTier ( version ); }

int RiSeActionForSuspicion ( int suspicion )
{
    if ( suspicion >= RI_SE_LOCKOUT_AT ) return RI_SE_ACTION_ALERT;
    if ( suspicion == 2 ) return RI_SE_ACTION_PASSWORDCHANGE;
    return RI_SE_ACTION_NONE;
}

int RiSeDay ( int day, int month, int year ) { return year * 372 + ( month - 1 ) * 31 + day; }

int RiSeSuspicion ( const char *company, int today, float decayScale )
{
    std::map<std::string, Susp>::iterator it = g_susp.find ( Key ( company ) );
    if ( it == g_susp.end () ) return 0;
    int elapsed = today - it->second.day;
    if ( decayScale < 0.0f ) decayScale = 0.0f;
    int p = it->second.points - ( elapsed > 0 ? (int) ( elapsed * decayScale / 2.0f ) : 0 );
    return p < 0 ? 0 : p;
}

int RiSeAddSuspicion ( const char *company, int today, float decayScale )
{
    int p = RiSeSuspicion ( company, today, decayScale ) + 1;
    Susp s; s.points = p; s.day = today;
    g_susp [Key ( company )] = s;
    return p;
}

void RiSeClear () { g_susp.clear (); }
bool RiSeHasState () { return !g_susp.empty (); }

void RiSeSave ( FILE *f )
{
    int32_t v = (int32_t) g_susp.size ();
    fwrite ( &v, 4, 1, f );
    for ( std::map<std::string, Susp>::iterator it = g_susp.begin (); it != g_susp.end (); ++it ) {
        int32_t n = (int32_t) it->first.size ();
        fwrite ( &n, 4, 1, f );
        fwrite ( it->first.data (), 1, it->first.size (), f );
        v = it->second.points; fwrite ( &v, 4, 1, f );
        v = it->second.day;    fwrite ( &v, 4, 1, f );
    }
}

bool RiSeLoad ( FILE *f )
{
    g_susp.clear ();
    int32_t count;
    if ( fread ( &count, 4, 1, f ) != 1 || count < 0 || count > 4096 ) return false;
    for ( int32_t i = 0; i < count; ++i ) {
        int32_t n, points, day;
        if ( fread ( &n, 4, 1, f ) != 1 || n <= 0 || n > 128 ) return false;
        std::string k ( (size_t) n, ' ' );
        if ( fread ( &k [0], 1, (size_t) n, f ) != (size_t) n ) return false;
        if ( fread ( &points, 4, 1, f ) != 1 || fread ( &day, 4, 1, f ) != 1 ) return false;
        Susp s; s.points = points < 0 ? 0 : points; s.day = day;
        g_susp [k] = s;
    }
    return true;
}

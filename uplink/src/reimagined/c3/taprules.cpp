// ReImagined (C3): see taprules.h

#include <stdint.h>
#include <string.h>
#include "reimagined/c3/taprules.h"

static std::vector<RiTap> g_taps;
static bool g_sweepScheduled = false;

struct Scripted { std::string ip, subject, body; };
static std::vector<Scripted> g_scripted;
#define RI_TAP_SCRIPTED_MAX 32
#define RI_TAP_TEXT_MAX     1024

int RiTapTier ( float version )
{
    int t = (int) version;
    return t < 1 ? 1 : ( t > 3 ? 3 : t );
}

int RiTapMaxTaps ( float version )        { return RiTapTier ( version ); }
int RiTapCaptureChance ( float version )  { return 30 + 10 * RiTapTier ( version ); }
int RiTapFine ( float version )           { return 1000 * RiTapTier ( version ); }

int RiTapDiscoveryChance ( float version, int age )
{
    int base = 15 - 3 * RiTapTier ( version );          // 12, 9, 6
    if ( age < 0 ) age = 0;
    int c = base + age / 5;                             // +1% per 5 days
    return c > 40 ? 40 : c;
}

int RiTapPickKind ( float version, int roll )
{
    int kinds [4], n = 0;
    kinds [n++] = RI_TAPKIND_EMAIL;
    if ( RiTapTier ( version ) >= 2 ) kinds [n++] = RI_TAPKIND_LOGIN;
    if ( RiTapTier ( version ) >= 3 ) { kinds [n++] = RI_TAPKIND_FILE; kinds [n++] = RI_TAPKIND_RIVAL; }
    if ( roll < 0 ) roll = -roll;
    return kinds [roll % n];
}

int RiTapRouteCheck ( int index, int routesize )
{
    return ( index >= 1 && index <= routesize - 2 ) ? RI_TAPINSTALL_OK : RI_TAPINSTALL_NOTROUTE;
}

int RiTapCount () { return (int) g_taps.size (); }
const RiTap *RiTapAt ( int i ) { return ( i >= 0 && i < (int) g_taps.size () ) ? &g_taps [i] : 0; }
void RiTapRemove ( int i ) { if ( i >= 0 && i < (int) g_taps.size () ) g_taps.erase ( g_taps.begin () + i ); }
void RiTapAgeAll () { for ( size_t i = 0; i < g_taps.size (); ++i ) g_taps [i].age++; }
void RiTapClear () { g_taps.clear (); g_scripted.clear (); g_sweepScheduled = false; }

bool RiTapAddCapture ( const char *ip, const char *subject, const char *body )
{
    if ( !ip || !*ip || !subject || !*subject || !body ) return false;
    if ( strlen ( subject ) > 120 || strlen ( body ) > RI_TAP_TEXT_MAX || strlen ( ip ) > 64 ) return false;
    if ( g_scripted.size () >= RI_TAP_SCRIPTED_MAX ) return false;
    Scripted s; s.ip = ip; s.subject = subject; s.body = body;
    g_scripted.push_back ( s );
    return true;
}

bool RiTapTakeScripted ( const char *ip, std::string *subject, std::string *body )
{
    if ( !ip ) return false;
    for ( size_t i = 0; i < g_scripted.size (); ++i ) {
        if ( g_scripted [i].ip != ip ) continue;
        if ( subject ) *subject = g_scripted [i].subject;
        if ( body ) *body = g_scripted [i].body;
        g_scripted.erase ( g_scripted.begin () + i );
        return true;
    }
    return false;
}

int RiTapScriptedCount () { return (int) g_scripted.size (); }
bool RiTapSweepScheduled () { return g_sweepScheduled; }
void RiTapSetSweepScheduled ( bool s ) { g_sweepScheduled = s; }

int RiTapInstall ( const char *ip, float version, int routeindex, int routesize )
{
    if ( !ip || !*ip || RiTapRouteCheck ( routeindex, routesize ) != RI_TAPINSTALL_OK ) return RI_TAPINSTALL_NOTROUTE;
    for ( size_t i = 0; i < g_taps.size (); ++i )
        if ( g_taps [i].ip == ip ) return RI_TAPINSTALL_EXISTS;
    if ( (int) g_taps.size () >= RiTapMaxTaps ( version ) ) return RI_TAPINSTALL_LIMIT;
    RiTap t;
    t.ip = ip; t.version = RiTapTier ( version ); t.age = 0;
    g_taps.push_back ( t );
    return RI_TAPINSTALL_OK;
}

void RiTapSave ( FILE *f )
{
    int32_t v = g_sweepScheduled ? 1 : 0;
    fwrite ( &v, 4, 1, f );
    v = (int32_t) g_taps.size ();
    fwrite ( &v, 4, 1, f );
    for ( size_t i = 0; i < g_taps.size (); ++i ) {
        int32_t n = (int32_t) g_taps [i].ip.size ();
        fwrite ( &n, 4, 1, f );
        fwrite ( g_taps [i].ip.data (), 1, g_taps [i].ip.size (), f );
        v = g_taps [i].version; fwrite ( &v, 4, 1, f );
        v = g_taps [i].age;     fwrite ( &v, 4, 1, f );
    }
    // v2: scripted captures
    v = (int32_t) g_scripted.size ();
    fwrite ( &v, 4, 1, f );
    for ( size_t i = 0; i < g_scripted.size (); ++i ) {
        const std::string *parts [3] = { &g_scripted [i].ip, &g_scripted [i].subject, &g_scripted [i].body };
        for ( int p = 0; p < 3; ++p ) {
            int32_t n = (int32_t) parts [p]->size ();
            fwrite ( &n, 4, 1, f );
            fwrite ( parts [p]->data (), 1, parts [p]->size (), f );
        }
    }
}

bool RiTapLoad ( FILE *f, int version )
{
    g_taps.clear ();
    g_scripted.clear ();
    int32_t sched, count;
    if ( fread ( &sched, 4, 1, f ) != 1 || fread ( &count, 4, 1, f ) != 1 || count < 0 || count > 3 ) return false;
    for ( int32_t i = 0; i < count; ++i ) {
        int32_t n, ver, age;
        if ( fread ( &n, 4, 1, f ) != 1 || n <= 0 || n > 64 ) return false;
        std::string ip ( (size_t) n, ' ' );
        if ( fread ( &ip [0], 1, (size_t) n, f ) != (size_t) n ) return false;
        if ( fread ( &ver, 4, 1, f ) != 1 || fread ( &age, 4, 1, f ) != 1 ) return false;
        RiTap t; t.ip = ip; t.version = RiTapTier ( (float) ver ); t.age = age < 0 ? 0 : age;
        g_taps.push_back ( t );
    }
    g_sweepScheduled = sched != 0;
    if ( version >= 2 ) {
        int32_t sc;
        if ( fread ( &sc, 4, 1, f ) != 1 || sc < 0 || sc > RI_TAP_SCRIPTED_MAX ) return false;
        for ( int32_t i = 0; i < sc; ++i ) {
            std::string parts [3];
            for ( int p = 0; p < 3; ++p ) {
                int32_t n;
                if ( fread ( &n, 4, 1, f ) != 1 || n < 0 || n > RI_TAP_TEXT_MAX ) return false;
                parts [p].assign ( (size_t) n, ' ' );
                if ( n > 0 && fread ( &parts [p][0], 1, (size_t) n, f ) != (size_t) n ) return false;
            }
            Scripted s; s.ip = parts [0]; s.subject = parts [1]; s.body = parts [2];
            g_scripted.push_back ( s );
        }
    }
    return true;
}

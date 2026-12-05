// ReImagined: named bounce routes, last route, remembered credentials (task A4). See routes.h.

#include "reimagined/routes/routes.h"
#include "reimagined/core/saveext.h"

#include <stdint.h>
#include <string.h>
#include <cctype>
#include <map>

static std::vector<RiRoute>                 g_routes;
static std::vector<std::string>             g_last;
static std::map<std::string, std::vector<RiCred> > g_creds;

static void ResetRoutes () { g_routes.clear (); g_last.clear (); }
static void ResetCreds ()  { g_creds.clear (); }
void RiRoutesResetAll () { ResetRoutes (); ResetCreds (); }

static std::string Lower ( const std::string &s )
{
    std::string r = s;
    for ( size_t i = 0; i < r.size (); ++i ) r [i] = (char) tolower ( (unsigned char) r [i] );
    return r;
}

bool RiRouteSanitizeName ( const char *in, std::string &out )
{
    out.clear ();
    if ( !in ) return false;
    for ( const char *p = in; *p && out.size () < RI_ROUTE_NAME_MAX; ++p ) {
        unsigned char c = (unsigned char) *p;
        if ( ( c < 128 && isalnum ( c ) ) || c == ' ' || c == '-' || c == '_' ) out += (char) c;
    }
    size_t b = out.find_first_not_of ( ' ' );
    if ( b == std::string::npos ) { out.clear (); return false; }
    size_t e = out.find_last_not_of ( ' ' );
    out = out.substr ( b, e - b + 1 );
    return true;
}

int RiRouteCount () { return (int) g_routes.size (); }

const RiRoute *RiRouteAt ( int index )
{
    return ( index >= 0 && index < (int) g_routes.size () ) ? &g_routes [index] : NULL;
}

const RiRoute *RiRouteFind ( const char *name )
{
    std::string clean;
    if ( !RiRouteSanitizeName ( name, clean ) ) return NULL;
    std::string key = Lower ( clean );
    for ( size_t i = 0; i < g_routes.size (); ++i )
        if ( Lower ( g_routes [i].name ) == key ) return &g_routes [i];
    return NULL;
}

bool RiRouteSave ( const char *name, const std::vector<std::string> &ips )
{
    std::string clean;
    if ( !RiRouteSanitizeName ( name, clean ) ) return false;
    if ( ips.empty () || ips.size () > RI_ROUTE_HOPS_MAX ) return false;
    std::string key = Lower ( clean );
    for ( size_t i = 0; i < g_routes.size (); ++i )
        if ( Lower ( g_routes [i].name ) == key ) {
            g_routes [i].name = clean;
            g_routes [i].ips = ips;
            return true;
        }
    if ( g_routes.size () >= RI_ROUTES_MAX ) return false;
    RiRoute r;
    r.name = clean;
    r.ips = ips;
    g_routes.push_back ( r );
    return true;
}

bool RiRouteRemove ( const char *name )
{
    std::string clean;
    if ( !RiRouteSanitizeName ( name, clean ) ) return false;
    std::string key = Lower ( clean );
    for ( size_t i = 0; i < g_routes.size (); ++i )
        if ( Lower ( g_routes [i].name ) == key ) { g_routes.erase ( g_routes.begin () + i ); return true; }
    return false;
}

const std::vector<std::string> &RiRouteLast () { return g_last; }

void RiRouteNoteConnected ( const std::vector<std::string> &ips )
{
    if ( ips.empty () || ips.size () > RI_ROUTE_HOPS_MAX ) return;
    g_last = ips;
}

void RiCredRemember ( const char *ip, const char *user, const char *pass )
{
    if ( !ip || !*ip || !pass || !*pass ) return;
    if ( !user ) user = "";
    if ( strlen ( ip ) > 64 || strlen ( user ) > 64 || strlen ( pass ) > 64 ) return;
    if ( g_creds.find ( ip ) == g_creds.end () && g_creds.size () >= RI_CRED_IPS_MAX ) return;
    std::vector<RiCred> &list = g_creds [ip];
    for ( size_t i = 0; i < list.size (); ++i )
        if ( list [i].user == user && list [i].pass == pass ) {       // already known: move to front
            RiCred c = list [i];
            list.erase ( list.begin () + i );
            list.insert ( list.begin (), c );
            return;
        }
    RiCred c;
    c.user = user;
    c.pass = pass;
    list.insert ( list.begin (), c );
    if ( list.size () > RI_CREDS_PER_IP ) list.resize ( RI_CREDS_PER_IP );
}

const std::vector<RiCred> *RiCredGet ( const char *ip )
{
    if ( !ip ) return NULL;
    std::map<std::string, std::vector<RiCred> >::const_iterator it = g_creds.find ( ip );
    return ( it == g_creds.end () || it->second.empty () ) ? NULL : &it->second;
}

bool RiCredForget ( const char *ip, int index )
{
    if ( !ip ) return false;
    std::map<std::string, std::vector<RiCred> >::iterator it = g_creds.find ( ip );
    if ( it == g_creds.end () || index < 0 || index >= (int) it->second.size () ) return false;
    it->second.erase ( it->second.begin () + index );
    if ( it->second.empty () ) g_creds.erase ( it );
    return true;
}

// ---- save extension ---------------------------------------------------------

static void WriteInt ( FILE *f, int32_t v ) { fwrite ( &v, 4, 1, f ); }
static void WriteStr ( FILE *f, const std::string &s ) { WriteInt ( f, (int32_t) s.size () ); fwrite ( s.data (), 1, s.size (), f ); }
static bool ReadInt ( FILE *f, int32_t &v ) { return fread ( &v, 4, 1, f ) == 1; }
static bool ReadStr ( FILE *f, std::string &s )
{
    int32_t n;
    if ( !ReadInt ( f, n ) || n < 0 || n > 256 ) return false;
    s.assign ( (size_t) n, '\0' );
    return n == 0 || fread ( &s [0], 1, (size_t) n, f ) == (size_t) n;
}

static void Routes_Save ( FILE *f )
{
    WriteInt ( f, (int32_t) g_routes.size () );
    for ( size_t i = 0; i < g_routes.size (); ++i ) {
        WriteStr ( f, g_routes [i].name );
        WriteInt ( f, (int32_t) g_routes [i].ips.size () );
        for ( size_t j = 0; j < g_routes [i].ips.size (); ++j ) WriteStr ( f, g_routes [i].ips [j] );
    }
    WriteInt ( f, (int32_t) g_last.size () );
    for ( size_t j = 0; j < g_last.size (); ++j ) WriteStr ( f, g_last [j] );
}

static bool Routes_Load ( FILE *f, int )
{
    int32_t n;
    if ( !ReadInt ( f, n ) || n < 0 || n > RI_ROUTES_MAX ) return false;
    for ( int32_t i = 0; i < n; ++i ) {
        RiRoute r;
        int32_t hops;
        if ( !ReadStr ( f, r.name ) || !ReadInt ( f, hops ) || hops < 0 || hops > RI_ROUTE_HOPS_MAX ) return false;
        for ( int32_t j = 0; j < hops; ++j ) { std::string ip; if ( !ReadStr ( f, ip ) ) return false; r.ips.push_back ( ip ); }
        g_routes.push_back ( r );
    }
    int32_t last;
    if ( !ReadInt ( f, last ) || last < 0 || last > RI_ROUTE_HOPS_MAX ) return false;
    for ( int32_t j = 0; j < last; ++j ) { std::string ip; if ( !ReadStr ( f, ip ) ) return false; g_last.push_back ( ip ); }
    return true;
}

static void Creds_Save ( FILE *f )
{
    WriteInt ( f, (int32_t) g_creds.size () );
    for ( std::map<std::string, std::vector<RiCred> >::const_iterator it = g_creds.begin (); it != g_creds.end (); ++it ) {
        WriteStr ( f, it->first );
        WriteInt ( f, (int32_t) it->second.size () );
        for ( size_t i = 0; i < it->second.size (); ++i ) { WriteStr ( f, it->second [i].user ); WriteStr ( f, it->second [i].pass ); }
    }
}

static bool Creds_Load ( FILE *f, int )
{
    int32_t n;
    if ( !ReadInt ( f, n ) || n < 0 || n > RI_CRED_IPS_MAX ) return false;
    for ( int32_t i = 0; i < n; ++i ) {
        std::string ip;
        int32_t count;
        if ( !ReadStr ( f, ip ) || !ReadInt ( f, count ) || count < 0 || count > RI_CREDS_PER_IP ) return false;
        std::vector<RiCred> list;
        for ( int32_t k = 0; k < count; ++k ) { RiCred c; if ( !ReadStr ( f, c.user ) || !ReadStr ( f, c.pass ) ) return false; list.push_back ( c ); }
        g_creds [ip] = list;
    }
    return true;
}

static bool Routes_ShouldSave () { return !g_routes.empty () || !g_last.empty (); }
static bool Creds_ShouldSave ()  { return !g_creds.empty (); }

static RiSaveExtRegistrar g_routesReg ( "A4.routes", 1, Routes_Save, Routes_Load, ResetRoutes, Routes_ShouldSave );
static RiSaveExtRegistrar g_credsReg  ( "A4.creds",  1, Creds_Save,  Creds_Load,  ResetCreds, Creds_ShouldSave );

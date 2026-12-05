// ReImagined: heat table (F-HEAT). See heat.h.

#include <string.h>

#include <algorithm>
#include <map>

#include "reimagined/heat/heat.h"
#include "reimagined/tutorial/training.h"

static std::map<std::string, double> &Table ()
{
    static std::map<std::string, double> table;
    return table;
}

static double Clamp ( double v )
{
    return v < 0.0 ? 0.0 : ( v > RI_HEAT_MAX ? (double) RI_HEAT_MAX : v );
}

static bool ValidKey ( const char *key )
{
    return key && key [0] && strlen ( key ) < RI_HEAT_KEY_MAX;
}

int RiHeatGet ( const char *key )
{
    if ( !ValidKey ( key ) ) return 0;
    std::map<std::string, double>::const_iterator it = Table ().find ( key );
    return it == Table ().end () ? 0 : (int) ( it->second + 0.5 );
}

void RiHeatSet ( const char *key, double value )
{
    if ( !ValidKey ( key ) ) return;
    value = Clamp ( value );
    if ( value <= 0.0 ) Table ().erase ( key );
    else                Table () [key] = value;
}

void RiHeatAdd ( const char *key, double amount, const char *reason )
{
    if ( !ValidKey ( key ) ) return;
    if ( !strncmp ( key, "corp:", 5 ) && RiIsTrainingCompany ( key + 5 ) ) return;       // C6: nothing on the range is noticed
    std::map<std::string, double>::const_iterator it = Table ().find ( key );
    double now = it == Table ().end () ? 0.0 : it->second;
    RiHeatSet ( key, now + amount );
    if ( reason ) printf ( "ReImagined: heat %s %+d (%s), now %d\n", key, (int) amount, reason, RiHeatGet ( key ) );
}

void RiHeatRaiseTo ( const char *key, double value )
{
    if ( !ValidKey ( key ) ) return;
    if ( !strncmp ( key, "corp:", 5 ) && RiIsTrainingCompany ( key + 5 ) ) return;
    std::map<std::string, double>::const_iterator it = Table ().find ( key );
    if ( it == Table ().end () || it->second < value ) RiHeatSet ( key, value );
}

int RiHeatCount ()
{
    return (int) Table ().size ();
}

static bool Hotter ( const RiHeatEntry &a, const RiHeatEntry &b )
{
    if ( a.heat != b.heat ) return a.heat > b.heat;
    return a.key < b.key;
}

int RiHeatTop ( int n, std::vector<RiHeatEntry> &out )
{
    out.clear ();
    for ( std::map<std::string, double>::const_iterator it = Table ().begin (); it != Table ().end (); ++it ) {
        RiHeatEntry e;
        e.key = it->first;
        e.heat = it->second;
        out.push_back ( e );
    }
    std::sort ( out.begin (), out.end (), Hotter );
    if ( n >= 0 && (int) out.size () > n ) out.resize ( n );
    return (int) out.size ();
}

int RiHeatTotal ()
{
    std::vector<RiHeatEntry> top;
    RiHeatTop ( 3, top );
    double total = 0.0, weight = 1.0;
    for ( size_t i = 0; i < top.size (); ++i ) {
        total += top [i].heat * weight;
        weight *= 0.5;
    }
    return (int) ( Clamp ( total ) + 0.5 );
}

void RiHeatDecay ( double amount )
{
    std::map<std::string, double> &t = Table ();
    for ( std::map<std::string, double>::iterator it = t.begin (); it != t.end (); ) {
        it->second -= amount;
        if ( it->second <= 0.0 ) t.erase ( it++ );
        else ++it;
    }
}

void RiHeatClear ()
{
    Table ().clear ();
}

int RiHeatKind ( const char *key )
{
    if ( !key ) return RI_HEAT_KIND_OTHER;
    if ( strcmp ( key, "feds" ) == 0 )             return RI_HEAT_KIND_FEDS;
    if ( strncmp ( key, "agent:", 6 ) == 0 )       return RI_HEAT_KIND_AGENT;
    if ( strncmp ( key, "corp:", 5 ) == 0 )        return RI_HEAT_KIND_CORP;
    if ( strncmp ( key, "faction:", 8 ) == 0 )     return RI_HEAT_KIND_FACTION;
    return RI_HEAT_KIND_OTHER;
}

std::string RiHeatName ( const char *key )
{
    if ( !key ) return "";
    const char *colon = strchr ( key, ':' );
    return colon ? std::string ( colon + 1 ) : std::string ( key );
}

std::string RiHeatKey ( int kind, const char *name )
{
    switch ( kind ) {
        case RI_HEAT_KIND_FEDS:     return "feds";
        case RI_HEAT_KIND_AGENT:    return std::string ( "agent:" ) + ( name ? name : "" );
        case RI_HEAT_KIND_CORP:     return std::string ( "corp:" ) + ( name ? name : "" );
        case RI_HEAT_KIND_FACTION:  return std::string ( "faction:" ) + ( name ? name : "" );
        default:                    return name ? name : "";
    }
}

// ---- save payload: int32 count, then { int32 keylen, key, double heat } -------

void RiHeatSave ( FILE *file )
{
    int count = (int) Table ().size ();
    fwrite ( &count, sizeof ( count ), 1, file );
    for ( std::map<std::string, double>::const_iterator it = Table ().begin (); it != Table ().end (); ++it ) {
        int len = (int) it->first.size ();
        fwrite ( &len, sizeof ( len ), 1, file );
        fwrite ( it->first.data (), 1, len, file );
        fwrite ( &it->second, sizeof ( double ), 1, file );
    }
}

bool RiHeatLoad ( FILE *file )
{
    Table ().clear ();
    int count = 0;
    if ( fread ( &count, sizeof ( count ), 1, file ) != 1 || count < 0 || count > 100000 ) return false;
    for ( int i = 0; i < count; ++i ) {
        int len = 0;
        if ( fread ( &len, sizeof ( len ), 1, file ) != 1 || len <= 0 || len >= RI_HEAT_KEY_MAX ) return false;
        char key [RI_HEAT_KEY_MAX];
        if ( fread ( key, 1, len, file ) != (size_t) len ) return false;
        key [len] = '\0';
        double heat = 0.0;
        if ( fread ( &heat, sizeof ( double ), 1, file ) != 1 ) return false;
        RiHeatSet ( key, heat );
    }
    return true;
}

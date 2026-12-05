// ReImagined (A10): see achievements.h

#include "reimagined/achievements/achievements.h"
#include "reimagined/data/rijson.h"
#include "reimagined/stats/lifestats.h"

static std::vector<RiAchDef> g_defs;

static std::string UnlockKey ( const std::string &id ) { return "ach." + id; }

void RiAchClear () { g_defs.clear (); }
int  RiAchCount () { return (int) g_defs.size (); }
const RiAchDef *RiAchAt ( int i ) { return ( i >= 0 && i < (int) g_defs.size () ) ? &g_defs [i] : 0; }

const RiAchDef *RiAchFind ( const char *id )
{
    for ( size_t i = 0; id && i < g_defs.size (); ++i ) if ( g_defs [i].id == id ) return &g_defs [i];
    return 0;
}

bool RiAchAddFromJson ( const RiJson &e, std::string &error )
{
    if ( !e.IsObject () ) { error = "an achievement must be an object"; return false; }
    std::string id = e.GetString ( "id", "" );
    if ( id.empty () || id.find ( ' ' ) != std::string::npos ) { error = "an achievement needs an \"id\" without spaces"; return false; }

    for ( size_t i = 0; i < g_defs.size (); ++i ) {
        if ( g_defs [i].id != id ) continue;
        if ( e.GetBool ( "remove", false ) ) { g_defs.erase ( g_defs.begin () + i ); return true; }
        RiAchDef &d = g_defs [i];                       // patch
        d.title = e.GetString ( "title", d.title.c_str () );
        d.description = e.GetString ( "description", d.description.c_str () );
        if ( e.Has ( "award" ) ) { d.kind = RI_ACH_AWARD; d.award = e.GetInt ( "award", d.award ); }
        if ( e.Has ( "stat" ) )  { d.kind = RI_ACH_STAT;  d.key = e.GetString ( "stat", "" ); d.min = e.GetInt ( "min", (int) d.min ); }
        return true;
    }
    if ( e.GetBool ( "remove", false ) ) return true;

    RiAchDef d;
    d.id = id;
    d.title = e.GetString ( "title", id.c_str () );
    d.description = e.GetString ( "description", "" );
    d.award = 0; d.min = 1;
    if ( e.Has ( "award" ) ) {
        d.kind = RI_ACH_AWARD;
        d.award = e.GetInt ( "award", -1 );
        if ( d.award < 0 || d.award > 31 ) { error = "\"award\" must be 0 to 31 (" + id + ")"; return false; }
    }
    else if ( e.Has ( "stat" ) ) {
        d.kind = RI_ACH_STAT;
        d.key = e.GetString ( "stat", "" );
        d.min = e.GetInt ( "min", 1 );
        if ( d.key.empty () || d.key.find ( ' ' ) != std::string::npos ) { error = "\"stat\" must be a stat key (" + id + ")"; return false; }
    }
    else { error = "needs \"award\" or \"stat\" (" + id + ")"; return false; }
    g_defs.push_back ( d );
    return true;
}

bool RiAchUnlocked ( const char *id ) { return RiStatGet ( UnlockKey ( id ? id : "" ).c_str () ) > 0; }

int RiAchUnlockedCount ()
{
    int n = 0;
    for ( size_t i = 0; i < g_defs.size (); ++i ) if ( RiAchUnlocked ( g_defs [i].id.c_str () ) ) ++n;
    return n;
}

int RiAchEvaluate ( unsigned awardmask, std::vector<int> &newly )
{
    int count = 0;
    for ( size_t i = 0; i < g_defs.size (); ++i ) {
        const RiAchDef &d = g_defs [i];
        if ( RiAchUnlocked ( d.id.c_str () ) ) continue;
        bool met = d.kind == RI_ACH_AWARD ? ( ( awardmask >> d.award ) & 1u ) != 0 : RiStatGet ( d.key.c_str () ) >= d.min;
        if ( !met ) continue;
        RiStatAdd ( UnlockKey ( d.id ).c_str (), 1 );
        newly.push_back ( (int) i );
        ++count;
    }
    return count;
}

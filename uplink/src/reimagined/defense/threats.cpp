// ReImagined (C1): saved state of the defensive game. See threats.h.

#include <string.h>

#include "reimagined/defense/threats.h"

void RiThreat::Clear ()
{
    active = false;
    attacker.clear ();
    alias.clear ();
    strike = RI_STRIKE_NONE;
    stage = RI_STAGE_NONE;
    signs = 0;
    reconStart = 0;
    warningMinutes = 0;
    strikeAt = 0;
    strikeStart = 0;
    progress = 0.0;
    lossesApplied = 0;
    traceLevel = 0;
    traceProgress = 0.0;
    probeAddress.clear ();
}

void RiDefState::Reset ()
{
    threat.Clear ();
    rivals.clear ();
    log.clear ();
    damage.clear ();
    backup.clear ();
    backupMinute = -1;
    agentStart = -1;
    lastThreatEnd = -1;
    lastNow = -1;
    floodUntil = -1;
    inboundUntil = -1;
    gatewayKnown = false;
    framePlantedAt = -1;
    frameBy.clear ();
    bountyUntil = -1;
    bountyBy.clear ();
    plantedFile = false;
    bountyHunted = false;
    threatsSeen = 0;
}

void RiDefState::AddLog ( long long minute, int type, const char *arg )
{
    RiDefLog e;
    e.minute = minute;
    e.type = type;
    e.arg = arg ? arg : "";
    log.push_back ( e );
    if ( log.size () > RI_DEFLOG_MAX ) log.erase ( log.begin (), log.begin () + ( log.size () - RI_DEFLOG_MAX ) );
}

RiRival *RiDefState::FindRival ( const char *key )
{
    if ( !key ) return NULL;
    for ( size_t i = 0; i < rivals.size (); ++i ) if ( rivals [i].key == key ) return &rivals [i];
    return NULL;
}

RiRival *RiDefState::FindRivalByIp ( const char *ip )
{
    if ( !ip || !ip [0] ) return NULL;
    for ( size_t i = 0; i < rivals.size (); ++i ) if ( rivals [i].ip == ip ) return &rivals [i];
    return NULL;
}

RiRival *RiDefState::TouchRival ( const char *key, const char *alias )
{
    RiRival *r = FindRival ( key );
    if ( r ) return r;
    RiRival n;
    n.key = key ? key : "";
    n.alias = alias ? alias : "";
    rivals.push_back ( n );
    return &rivals.back ();
}

int RiDefState::FindDamage ( int type, const char *title, float version ) const
{
    if ( !title ) return -1;
    for ( size_t i = 0; i < damage.size (); ++i ) {
        if ( damage [i].type != type || damage [i].file.title != title ) continue;
        if ( version >= 0.0f && damage [i].file.version != version ) continue;
        return (int) i;
    }
    return -1;
}

RiDefState &RiDefStateGet ()
{
    static RiDefState state;
    return state;
}

// ---- save payload ---------------------------------------------------------------

namespace {

void W32 ( FILE *f, int v )                 { fwrite ( &v, sizeof ( v ), 1, f ); }
void W64 ( FILE *f, long long v )           { fwrite ( &v, sizeof ( v ), 1, f ); }
void WD  ( FILE *f, double v )              { fwrite ( &v, sizeof ( v ), 1, f ); }
void WS  ( FILE *f, const std::string &s )  { W32 ( f, (int) s.size () ); if ( !s.empty () ) fwrite ( s.data (), 1, s.size (), f ); }

bool R32 ( FILE *f, int &v )                { return fread ( &v, sizeof ( v ), 1, f ) == 1; }
bool R64 ( FILE *f, long long &v )          { return fread ( &v, sizeof ( v ), 1, f ) == 1; }
bool RD  ( FILE *f, double &v )             { return fread ( &v, sizeof ( v ), 1, f ) == 1; }
bool RB  ( FILE *f, bool &v )               { int i = 0; if ( !R32 ( f, i ) ) return false; v = i != 0; return true; }
bool RS  ( FILE *f, std::string &s )
{
    int len = 0;
    if ( !R32 ( f, len ) || len < 0 || len > 4096 ) return false;
    s.assign ( (size_t) len, '\0' );
    return len == 0 || fread ( &s [0], 1, (size_t) len, f ) == (size_t) len;
}

void WFile ( FILE *f, const RiDefFile &d )
{
    WS ( f, d.title );
    W32 ( f, d.type ); W32 ( f, d.size ); W32 ( f, d.encrypted ); W32 ( f, d.compressed ); W32 ( f, d.softwareType );
    WD ( f, d.version );
}

bool RFile ( FILE *f, RiDefFile &d )
{
    double version = 1.0;
    if ( !RS ( f, d.title ) || !R32 ( f, d.type ) || !R32 ( f, d.size ) || !R32 ( f, d.encrypted ) ||
         !R32 ( f, d.compressed ) || !R32 ( f, d.softwareType ) || !RD ( f, version ) ) return false;
    d.version = (float) version;
    return true;
}

bool RCount ( FILE *f, int &n, int max )    { return R32 ( f, n ) && n >= 0 && n <= max; }

}

void RiDefState::Save ( FILE *f ) const
{
    const RiThreat &t = threat;
    W32 ( f, t.active ? 1 : 0 );
    WS ( f, t.attacker ); WS ( f, t.alias );
    W32 ( f, t.strike ); W32 ( f, t.stage ); W32 ( f, t.signs );
    W64 ( f, t.reconStart ); W32 ( f, t.warningMinutes ); W64 ( f, t.strikeAt ); W64 ( f, t.strikeStart );
    WD ( f, t.progress ); W32 ( f, t.lossesApplied ); W32 ( f, t.traceLevel ); WD ( f, t.traceProgress );
    WS ( f, t.probeAddress );

    W32 ( f, (int) rivals.size () );
    for ( size_t i = 0; i < rivals.size (); ++i ) {
        const RiRival &r = rivals [i];
        WS ( f, r.key ); WS ( f, r.alias ); WS ( f, r.ip );
        W32 ( f, r.encounters ); W32 ( f, r.jailed ? 1 : 0 ); W32 ( f, r.feudOver ? 1 : 0 );
    }

    W32 ( f, (int) log.size () );
    for ( size_t i = 0; i < log.size (); ++i ) { W64 ( f, log [i].minute ); W32 ( f, log [i].type ); WS ( f, log [i].arg ); }

    W32 ( f, (int) damage.size () );
    for ( size_t i = 0; i < damage.size (); ++i ) { W32 ( f, damage [i].type ); WFile ( f, damage [i].file ); W64 ( f, damage [i].repairDoneAt ); }

    W32 ( f, (int) backup.size () );
    for ( size_t i = 0; i < backup.size (); ++i ) WFile ( f, backup [i] );

    W64 ( f, backupMinute ); W64 ( f, agentStart ); W64 ( f, lastThreatEnd ); W64 ( f, lastNow );
    W64 ( f, floodUntil ); W64 ( f, inboundUntil );
    W32 ( f, gatewayKnown ? 1 : 0 );
    W64 ( f, framePlantedAt ); WS ( f, frameBy );
    W64 ( f, bountyUntil ); WS ( f, bountyBy );
    W32 ( f, plantedFile ? 1 : 0 );
    W32 ( f, threatsSeen );
    W32 ( f, bountyHunted ? 1 : 0 );            // v2
}

bool RiDefState::Load ( FILE *f, int version )
{
    Reset ();
    if ( version < 1 ) return false;

    RiThreat &t = threat;
    int n = 0;
    if ( !RB ( f, t.active ) || !RS ( f, t.attacker ) || !RS ( f, t.alias ) ||
         !R32 ( f, t.strike ) || !R32 ( f, t.stage ) || !R32 ( f, t.signs ) ||
         !R64 ( f, t.reconStart ) || !R32 ( f, t.warningMinutes ) || !R64 ( f, t.strikeAt ) || !R64 ( f, t.strikeStart ) ||
         !RD ( f, t.progress ) || !R32 ( f, t.lossesApplied ) || !R32 ( f, t.traceLevel ) || !RD ( f, t.traceProgress ) ||
         !RS ( f, t.probeAddress ) ) return false;

    if ( !RCount ( f, n, 10000 ) ) return false;
    rivals.resize ( (size_t) n );
    for ( int i = 0; i < n; ++i ) {
        RiRival &r = rivals [i];
        if ( !RS ( f, r.key ) || !RS ( f, r.alias ) || !RS ( f, r.ip ) ||
             !R32 ( f, r.encounters ) || !RB ( f, r.jailed ) || !RB ( f, r.feudOver ) ) return false;
    }

    if ( !RCount ( f, n, 10000 ) ) return false;
    log.resize ( (size_t) n );
    for ( int i = 0; i < n; ++i )
        if ( !R64 ( f, log [i].minute ) || !R32 ( f, log [i].type ) || !RS ( f, log [i].arg ) ) return false;

    if ( !RCount ( f, n, 10000 ) ) return false;
    damage.resize ( (size_t) n );
    for ( int i = 0; i < n; ++i )
        if ( !R32 ( f, damage [i].type ) || !RFile ( f, damage [i].file ) || !R64 ( f, damage [i].repairDoneAt ) ) return false;

    if ( !RCount ( f, n, 10000 ) ) return false;
    backup.resize ( (size_t) n );
    for ( int i = 0; i < n; ++i ) if ( !RFile ( f, backup [i] ) ) return false;

    if ( !R64 ( f, backupMinute ) || !R64 ( f, agentStart ) || !R64 ( f, lastThreatEnd ) || !R64 ( f, lastNow ) ||
         !R64 ( f, floodUntil ) || !R64 ( f, inboundUntil ) || !RB ( f, gatewayKnown ) ||
         !R64 ( f, framePlantedAt ) || !RS ( f, frameBy ) || !R64 ( f, bountyUntil ) || !RS ( f, bountyBy ) ||
         !RB ( f, plantedFile ) || !R32 ( f, threatsSeen ) ) return false;
    if ( version >= 2 && !RB ( f, bountyHunted ) ) return false;

    if ( t.strike < RI_STRIKE_NONE || t.strike >= RI_STRIKE_COUNT || t.stage < RI_STAGE_NONE || t.stage > RI_STAGE_STRIKE ) return false;
    return true;
}

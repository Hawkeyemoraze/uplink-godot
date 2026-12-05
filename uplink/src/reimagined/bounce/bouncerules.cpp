// ReImagined: bounce routing rules. See bouncerules.h and docs/reimagined/design/BOUNCE_ROUTING.md.

#include <math.h>
#include <stdint.h>
#include <string.h>

#include <algorithm>

#include "reimagined/data/rijson.h"
#include "reimagined/bounce/bouncerules.h"

// ---- config ---------------------------------------------------------------------------------

RiBounceConfig::RiBounceConfig () { Reset (); }

void RiBounceConfig::Reset ()
{
    tierByType.clear ();
    tierByType [RI_BOUNCE_CT_PUBLICACCESS] = RI_BOUNCE_TIER_OPEN;
    tierByType [RI_BOUNCE_CT_BANK]         = RI_BOUNCE_TIER_OPEN;
    tierByType [RI_BOUNCE_CT_INTERNAL]     = RI_BOUNCE_TIER_LOGIN;
    tierByType [RI_BOUNCE_CT_PERSONAL]     = RI_BOUNCE_TIER_LOGIN;
    tierByType [RI_BOUNCE_CT_PHONE]        = RI_BOUNCE_TIER_LOGIN;
    tierByType [RI_BOUNCE_CT_MAINFRAME]    = RI_BOUNCE_TIER_ADMIN;
    tierByType [RI_BOUNCE_CT_LAN]          = RI_BOUNCE_TIER_ADMIN;
    tierDefault = RI_BOUNCE_TIER_LOGIN;
    heavyGuard = 10;
    governmentAdmin = true;
    overrides.clear ();

    botnetTrace = 1.25;
    backdoorTrace = 1.5;
    guardBands [0] = 1; guardBands [1] = 5; guardBands [2] = 10;

    baseMs = 6.0;
    msPerUnit = 0.25;
    bwScaleMs = 1200.0;
    bwMinFactor = 0.35;

    outageHour [0] = 0.0010; outageHour [1] = 0.0015; outageHour [2] = 0.0020;
    outageOwned = 0.0005;
    outageAnon = 0.0020;
    outageLiveMult = 4.0;
    outageMinHours = 1;
    outageMaxHours = 8;
    patchDaily = 0.005;
    rerouteSeconds = 30;

    planHopsDefault = 6;
    planMinHops = 3;

    anonymizers.clear ();
}

const RiAnonymizer *RiBounceConfig::FindAnonymizer ( const std::string &id ) const
{
    for ( size_t i = 0; i < anonymizers.size (); ++i )
        if ( anonymizers [i].id == id ) return &anonymizers [i];
    return NULL;
}

namespace {

struct Merger
{
    const RiJson *obj;
    const std::string *source;
    const char *section;
    std::vector<std::string> *warnings;

    void Warn ( const char *key, const char *what )
    {
        warnings->push_back ( *source + ": " + section + "." + key + " " + what + " (kept the previous value)" );
    }
    const RiJson *Num ( const char *key, double lo, double hi )
    {
        const RiJson *v = obj ? obj->Get ( key ) : NULL;
        if ( !v ) return NULL;
        if ( !v->IsNumber () || v->number < lo || v->number > hi ) { Warn ( key, "is out of range" ); return NULL; }
        return v;
    }
    void Int ( const char *key, int &out, int lo, int hi )
    {
        const RiJson *v = Num ( key, lo, hi );
        if ( v ) out = (int) floor ( v->number + 0.5 );
    }
    void Dbl ( const char *key, double &out, double lo, double hi )
    {
        const RiJson *v = Num ( key, lo, hi );
        if ( v ) out = v->number;
    }
    void Bool ( const char *key, bool &out )
    {
        const RiJson *v = obj ? obj->Get ( key ) : NULL;
        if ( !v ) return;
        if ( !v->IsBool () ) { Warn ( key, "must be true or false" ); return; }
        out = v->boolean;
    }
};

int TierFromName ( const std::string &s )
{
    if ( s == "open" )  return RI_BOUNCE_TIER_OPEN;
    if ( s == "login" ) return RI_BOUNCE_TIER_LOGIN;
    if ( s == "admin" ) return RI_BOUNCE_TIER_ADMIN;
    return -1;
}

int TypeFromName ( const std::string &s )
{
    if ( s == "public_access" ) return RI_BOUNCE_CT_PUBLICACCESS;
    if ( s == "internal" )      return RI_BOUNCE_CT_INTERNAL;
    if ( s == "mainframe" )     return RI_BOUNCE_CT_MAINFRAME;
    if ( s == "bank" )          return RI_BOUNCE_CT_BANK;
    if ( s == "personal" )      return RI_BOUNCE_CT_PERSONAL;
    if ( s == "phone" )         return RI_BOUNCE_CT_PHONE;
    if ( s == "lan" )           return RI_BOUNCE_CT_LAN;
    return -1;
}

}

void RiBounceConfig::Apply ( const RiJson &root, const std::string &source, std::vector<std::string> &warnings )
{
    Merger m; m.source = &source; m.warnings = &warnings;

    m.obj = root.Get ( "tiers" ); m.section = "tiers";
    if ( m.obj ) {
        const RiJson *bt = m.obj->Get ( "by_type" );
        if ( bt && bt->IsObject () ) {
            for ( size_t i = 0; i < bt->members.size (); ++i ) {
                int type = TypeFromName ( bt->members [i].first );
                int tier = bt->members [i].second.IsString () ? TierFromName ( bt->members [i].second.string ) : -1;
                if ( type < 0 || tier < 0 ) { m.Warn ( ( "by_type." + bt->members [i].first ).c_str (), "is not a known type and tier" ); continue; }
                tierByType [type] = tier;
            }
        }
        const RiJson *d = m.obj->Get ( "default" );
        if ( d ) {
            int tier = d->IsString () ? TierFromName ( d->string ) : -1;
            if ( tier < 0 ) m.Warn ( "default", "must be open, login or admin" );
            else tierDefault = tier;
        }
        m.Int ( "heavy_guard", heavyGuard, 1, 1000 );
        m.Bool ( "government_admin", governmentAdmin );
        const RiJson *ov = m.obj->Get ( "overrides" );
        if ( ov && ov->IsObject () ) {
            for ( size_t i = 0; i < ov->members.size (); ++i ) {
                int tier = ov->members [i].second.IsString () ? TierFromName ( ov->members [i].second.string ) : -1;
                if ( tier < 0 ) { m.Warn ( ( "overrides." + ov->members [i].first ).c_str (), "must be open, login or admin" ); continue; }
                overrides [ov->members [i].first] = tier;
            }
        }
    }

    m.obj = root.Get ( "quality" ); m.section = "quality";
    m.Dbl ( "botnet_trace", botnetTrace, 0.1, 10 );
    m.Dbl ( "backdoor_trace", backdoorTrace, 0.1, 10 );
    m.Int ( "guard_light", guardBands [0], 0, 1000 );
    m.Int ( "guard_medium", guardBands [1], 0, 1000 );
    m.Int ( "guard_heavy", guardBands [2], 0, 1000 );

    m.obj = root.Get ( "latency" ); m.section = "latency";
    m.Dbl ( "base_ms", baseMs, 0, 1000 );
    m.Dbl ( "ms_per_unit", msPerUnit, 0, 100 );
    m.Dbl ( "bandwidth_scale_ms", bwScaleMs, 1, 100000 );
    m.Dbl ( "bandwidth_min_factor", bwMinFactor, 0.01, 1 );

    m.obj = root.Get ( "outages" ); m.section = "outages";
    {
        double pct;
        pct = outageHour [0] * 100; m.Dbl ( "open_pct_hour", pct, 0, 100 ); outageHour [0] = pct / 100;
        pct = outageHour [1] * 100; m.Dbl ( "login_pct_hour", pct, 0, 100 ); outageHour [1] = pct / 100;
        pct = outageHour [2] * 100; m.Dbl ( "admin_pct_hour", pct, 0, 100 ); outageHour [2] = pct / 100;
        pct = outageOwned * 100;    m.Dbl ( "owned_pct_hour", pct, 0, 100 ); outageOwned = pct / 100;
        pct = outageAnon * 100;     m.Dbl ( "anonymizer_pct_hour", pct, 0, 100 ); outageAnon = pct / 100;
        pct = patchDaily * 100;     m.Dbl ( "patch_pct_day", pct, 0, 100 ); patchDaily = pct / 100;
    }
    m.Dbl ( "live_route_mult", outageLiveMult, 0, 100 );
    m.Int ( "min_hours", outageMinHours, 1, 240 );
    m.Int ( "max_hours", outageMaxHours, 1, 240 );
    if ( outageMaxHours < outageMinHours ) outageMaxHours = outageMinHours;
    m.Int ( "reroute_seconds", rerouteSeconds, 5, 600 );

    m.obj = root.Get ( "planner" ); m.section = "planner";
    m.Int ( "hops_default", planHopsDefault, 1, RI_BOUNCE_MAX_HOPS );
    m.Int ( "min_hops", planMinHops, 0, RI_BOUNCE_MAX_HOPS );

    const RiJson *an = root.Get ( "anonymizers" );
    if ( an && an->IsArray () ) {
        for ( size_t i = 0; i < an->items.size (); ++i ) {
            const RiJson &row = an->items [i];
            m.obj = &row; m.section = "anonymizers";
            RiAnonymizer a;
            a.id = row.GetString ( "id", "" );
            if ( a.id.empty () ) { m.Warn ( "id", "is missing" ); continue; }
            const RiAnonymizer *old = FindAnonymizer ( a.id );
            if ( old ) a = *old;
            a.name = row.GetString ( "name", a.name.empty () ? a.id.c_str () : a.name.c_str () );
            m.Int ( "hops", a.hops, 1, 20 );
            m.Dbl ( "trace_mult", a.traceMult, 1, 20 );
            m.Dbl ( "latency_ms", a.latencyMs, 0, 5000 );
            m.Int ( "daily_cost", a.dailyCost, 0, 10000000 );
            m.Int ( "rating", a.rating, 0, 20 );
            bool replaced = false;
            for ( size_t k = 0; k < anonymizers.size (); ++k )
                if ( anonymizers [k].id == a.id ) { anonymizers [k] = a; replaced = true; }
            if ( !replaced ) anonymizers.push_back ( a );
        }
    }
}

// ---- knowledge -----------------------------------------------------------------------------

int RiBounceTier ( const RiBounceConfig &c, const RiBounceFacts &f )
{
    std::map<std::string, int>::const_iterator ov = c.overrides.find ( f.ip );
    if ( ov != c.overrides.end () ) return ov->second;

    std::map<int, int>::const_iterator t = c.tierByType.find ( f.type );
    int tier = ( t != c.tierByType.end () ) ? t->second : c.tierDefault;

    // Servers of unknown type with an open front screen are public (InterNIC and friends).
    if ( t == c.tierByType.end () && !f.frontLogin && tier == RI_BOUNCE_TIER_LOGIN ) tier = RI_BOUNCE_TIER_OPEN;

    // Public front ends (banks, InterNIC, public access servers) stay open however well guarded;
    // anything else that is heavily guarded or run by the government needs admin.
    if ( tier != RI_BOUNCE_TIER_OPEN ) {
        if ( f.guard >= c.heavyGuard ) tier = RI_BOUNCE_TIER_ADMIN;
        if ( f.government && c.governmentAdmin ) tier = RI_BOUNCE_TIER_ADMIN;
    }
    return tier;
}

bool RiBounceHasLogin ( const RiBounceFacts &f )
{
    if ( f.owned != RI_BOUNCE_OWN_NONE ) return true;
    if ( f.patched ) return false;
    return f.access != -1 || f.remembered;
}

bool RiBounceHasAdmin ( const RiBounceFacts &f )
{
    if ( f.owned != RI_BOUNCE_OWN_NONE ) return true;
    if ( f.patched ) return false;
    return f.access == 1;
}

int RiBounceCheck ( const RiBounceConfig &c, const RiBounceFacts &f, bool enforce )
{
    if ( !f.known ) return RI_BOUNCE_UNKNOWN;
    if ( f.offline ) return RI_BOUNCE_OFFLINE;
    if ( !enforce ) return RI_BOUNCE_OK;
    switch ( RiBounceTier ( c, f ) ) {
        case RI_BOUNCE_TIER_OPEN:  return RI_BOUNCE_OK;
        case RI_BOUNCE_TIER_LOGIN: return RiBounceHasLogin ( f ) ? RI_BOUNCE_OK : RI_BOUNCE_NEEDLOGIN;
        default:                   return RiBounceHasAdmin ( f ) ? RI_BOUNCE_OK : RI_BOUNCE_NEEDADMIN;
    }
}

// ---- quality ---------------------------------------------------------------------------------

double RiBounceOwnedTraceMult ( const RiBounceConfig &c, int owned )
{
    if ( owned == RI_BOUNCE_OWN_BOTNET )   return c.botnetTrace;
    if ( owned == RI_BOUNCE_OWN_BACKDOOR ) return c.backdoorTrace;
    return 1.0;
}

int RiBounceLogs ( const RiBounceFacts &f )
{
    if ( f.owned != RI_BOUNCE_OWN_NONE ) return RI_BOUNCE_LOGS_NONE;
    if ( f.access == 1 && !f.patched ) return RI_BOUNCE_LOGS_WIPEABLE;
    return RI_BOUNCE_LOGS_KEPT;
}

int RiBounceGuardBand ( const RiBounceConfig &c, int guard )
{
    int band = 0;
    for ( int i = 0; i < 3; ++i ) if ( guard >= c.guardBands [i] ) band = i + 1;
    return band;
}

// ---- latency ---------------------------------------------------------------------------------

double RiBounceHopLatency ( const RiBounceConfig &c, int x1, int y1, int x2, int y2 )
{
    double dx = x2 - x1, dy = y2 - y1;
    return c.baseMs + sqrt ( dx * dx + dy * dy ) * c.msPerUnit;
}

double RiBounceRouteLatency ( const RiBounceConfig &c, const std::vector< std::pair<int,int> > &pts, double extraMs )
{
    double ms = extraMs;
    for ( size_t i = 1; i < pts.size (); ++i )
        ms += RiBounceHopLatency ( c, pts [i-1].first, pts [i-1].second, pts [i].first, pts [i].second );
    return ms;
}

double RiBounceBandwidthFactor ( const RiBounceConfig &c, double latencyMs )
{
    double f = 1.0 - latencyMs / c.bwScaleMs;
    if ( f < c.bwMinFactor ) f = c.bwMinFactor;
    if ( f > 1.0 ) f = 1.0;
    return f;
}

// ---- planner -----------------------------------------------------------------------------------

int RiBounceLogsBack ( const std::vector<int> &logs )
{
    for ( size_t i = 0; i < logs.size (); ++i )
        if ( logs [i] == RI_BOUNCE_LOGS_NONE ) return 0;
    return (int) logs.size ();
}

namespace {

struct Cand { int index; int logs; double trace; };

bool ByTrace ( const Cand &a, const Cand &b )
{
    if ( a.trace != b.trace ) return a.trace > b.trace;
    return a.index < b.index;
}

bool ByLogs ( const Cand &a, const Cand &b )
{
    if ( a.logs != b.logs ) return a.logs < b.logs;
    return ByTrace ( a, b );
}

}

RiBouncePlanResult RiBouncePlan ( const RiBounceConfig &c, const std::vector<RiBounceFacts> &cands,
                                  int gx, int gy, int tx, int ty, int mode, int maxHops, bool enforce )
{
    RiBouncePlanResult r;
    if ( maxHops > RI_BOUNCE_MAX_HOPS ) maxHops = RI_BOUNCE_MAX_HOPS;
    if ( maxHops <= 0 ) return r;

    std::vector<Cand> pool;
    for ( size_t i = 0; i < cands.size (); ++i ) {
        if ( RiBounceCheck ( c, cands [i], enforce ) != RI_BOUNCE_OK ) continue;
        Cand k; k.index = (int) i; k.logs = RiBounceLogs ( cands [i] ); k.trace = cands [i].traceSeconds;
        pool.push_back ( k );
    }

    std::vector<int> chosen;
    if ( mode == RI_BOUNCE_PLAN_LOGS ) {
        std::sort ( pool.begin (), pool.end (), ByLogs );
        for ( size_t i = 0; i < pool.size () && (int) chosen.size () < maxHops; ++i ) {
            if ( pool [i].logs == RI_BOUNCE_LOGS_KEPT && (int) chosen.size () >= c.planMinHops ) break;
            chosen.push_back ( pool [i].index );
        }
    }
    else {
        std::sort ( pool.begin (), pool.end (), ByTrace );
        for ( size_t i = 0; i < pool.size () && (int) chosen.size () < maxHops; ++i )
            chosen.push_back ( pool [i].index );
    }

    // Order nearest-next from the gateway; the last pick is the one closest to the target
    // among what is left, so the route ends near it.
    int cx = gx, cy = gy;
    std::vector<int> left = chosen;
    while ( !left.empty () ) {
        size_t best = 0;
        double bestd = -1;
        for ( size_t i = 0; i < left.size (); ++i ) {
            const RiBounceFacts &f = cands [left [i]];
            double dx = f.x - cx, dy = f.y - cy;
            double d = dx * dx + dy * dy;
            // with two left, prefer leaving the one nearer the target for last
            if ( left.size () == 2 ) {
                const RiBounceFacts &o = cands [left [1 - i]];
                double ox = o.x - tx, oy = o.y - ty;
                d += ox * ox + oy * oy;
            }
            if ( bestd < 0 || d < bestd ) { bestd = d; best = i; }
        }
        r.hops.push_back ( left [best] );
        cx = cands [left [best]].x; cy = cands [left [best]].y;
        left.erase ( left.begin () + best );
    }

    std::vector< std::pair<int,int> > pts;
    std::vector<int> logs;
    pts.push_back ( std::make_pair ( gx, gy ) );
    for ( size_t i = 0; i < r.hops.size (); ++i ) {
        const RiBounceFacts &f = cands [r.hops [i]];
        r.traceSeconds += f.traceSeconds;
        logs.push_back ( RiBounceLogs ( f ) );
        pts.push_back ( std::make_pair ( f.x, f.y ) );
    }
    pts.push_back ( std::make_pair ( tx, ty ) );
    r.latencyMs = RiBounceRouteLatency ( c, pts, 0 );
    r.logsBack = RiBounceLogsBack ( logs );
    return r;
}

// ---- outages ----------------------------------------------------------------------------------------

double RiBounceOutageChance ( const RiBounceConfig &c, int tier, int owned, bool live, double knob )
{
    double p;
    if ( owned != RI_BOUNCE_OWN_NONE ) p = c.outageOwned;
    else p = c.outageHour [ tier < 0 ? 0 : tier > 2 ? 2 : tier ];
    if ( live ) p *= c.outageLiveMult;
    p *= knob;
    if ( p < 0 ) p = 0;
    if ( p > 1 ) p = 1;
    return p;
}

int RiBounceOutageHours ( const RiBounceConfig &c, int roll )
{
    if ( roll < 0 ) roll = -roll;
    int span = c.outageMaxHours - c.outageMinHours + 1;
    return c.outageMinHours + roll % span;
}

// ---- state ----------------------------------------------------------------------------------------

void RiBounceState::Reset ()
{
    offlineUntil.clear ();
    patched.clear ();
    anonymizer.clear ();
    anonPaidDay = -1;
    liveAnon.clear ();
    droppedIp.clear ();
    rerouteDeadline = 0;
}

bool RiBounceState::IsOffline ( const std::string &ip, long long minuteNow ) const
{
    std::map<std::string, long long>::const_iterator i = offlineUntil.find ( ip );
    return i != offlineUntil.end () && minuteNow < i->second;
}

bool RiBounceState::IsPatched ( const std::string &ip ) const
{
    return std::find ( patched.begin (), patched.end (), ip ) != patched.end ();
}

void RiBounceState::SetPatched ( const std::string &ip, bool on )
{
    std::vector<std::string>::iterator i = std::find ( patched.begin (), patched.end (), ip );
    if ( on && i == patched.end () ) patched.push_back ( ip );
    if ( !on && i != patched.end () ) patched.erase ( i );
}

void RiBounceState::Expire ( long long minuteNow )
{
    for ( std::map<std::string, long long>::iterator i = offlineUntil.begin (); i != offlineUntil.end (); ) {
        if ( minuteNow >= i->second ) offlineUntil.erase ( i++ );
        else ++i;
    }
}

namespace {

#define RI_BOUNCE_LIST_MAX 100000

void PutI ( FILE *f, int v )                   { int32_t x = v; fwrite ( &x, 4, 1, f ); }
void PutL ( FILE *f, long long v )             { int64_t x = v; fwrite ( &x, 8, 1, f ); }
void PutS ( FILE *f, const std::string &s )    { PutI ( f, (int) s.size () ); if ( !s.empty () ) fwrite ( s.data (), 1, s.size (), f ); }
bool GetI ( FILE *f, int &v )                  { int32_t x; if ( fread ( &x, 4, 1, f ) != 1 ) return false; v = x; return true; }
bool GetL ( FILE *f, long long &v )            { int64_t x; if ( fread ( &x, 8, 1, f ) != 1 ) return false; v = (long long) x; return true; }
bool GetS ( FILE *f, std::string &s )
{
    int n;
    if ( !GetI ( f, n ) || n < 0 || n > 4096 ) return false;
    s.assign ( (size_t) n, '\0' );
    return n == 0 || fread ( &s [0], 1, (size_t) n, f ) == (size_t) n;
}

}

void RiBounceState::Save ( FILE *f ) const
{
    PutI ( f, (int) offlineUntil.size () );
    for ( std::map<std::string, long long>::const_iterator i = offlineUntil.begin (); i != offlineUntil.end (); ++i ) {
        PutS ( f, i->first );
        PutL ( f, i->second );
    }
    PutI ( f, (int) patched.size () );
    for ( size_t i = 0; i < patched.size (); ++i ) PutS ( f, patched [i] );
    PutS ( f, anonymizer );
    PutI ( f, anonPaidDay );
    PutS ( f, liveAnon );
    PutS ( f, droppedIp );
    PutL ( f, rerouteDeadline );
}

bool RiBounceState::Load ( FILE *f, int version )
{
    Reset ();
    if ( version < 1 ) return false;
    int n;
    if ( !GetI ( f, n ) || n < 0 || n > RI_BOUNCE_LIST_MAX ) return false;
    for ( int i = 0; i < n; ++i ) {
        std::string ip; long long until;
        if ( !GetS ( f, ip ) || !GetL ( f, until ) ) return false;
        offlineUntil [ip] = until;
    }
    if ( !GetI ( f, n ) || n < 0 || n > RI_BOUNCE_LIST_MAX ) return false;
    for ( int i = 0; i < n; ++i ) {
        std::string ip;
        if ( !GetS ( f, ip ) ) return false;
        patched.push_back ( ip );
    }
    if ( !GetS ( f, anonymizer ) || !GetI ( f, anonPaidDay ) || !GetS ( f, liveAnon ) ||
         !GetS ( f, droppedIp ) || !GetL ( f, rerouteDeadline ) ) return false;
    return true;
}

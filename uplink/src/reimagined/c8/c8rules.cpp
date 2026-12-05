// ReImagined (C8): pure rules, see c8rules.h.

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "reimagined/c8/c8rules.h"
#include "reimagined/data/rijson.h"

RiC8Tuning::RiC8Tuning ()
{
    RiC8TuningDefaults ( *this );
}

void RiC8TuningDefaults ( RiC8Tuning &t )
{
    t.receiptPer = 4000;
    t.receiptMax = 8;
    t.dailyPer   = 25000;
    t.dailyMax   = 6;

    t.dirtyMissions.clear ();
    t.dirtyMissions ["changeaccount"]  = 1.0;
    t.dirtyMissions ["frameuser"]      = 0.5;
    t.dirtyMissions ["removeuser"]     = 0.5;
    t.dirtyMissions ["removecomputer"] = 0.5;
    t.dirtyMissions ["removecompany"]  = 0.5;

    const RiTumblerTier tiers [RI_TUMBLER_VERSIONS] = {
        { 0.12,  25000, 12, 0.08,  false },
        { 0.08,  80000,  6, 0.04,  true  },
        { 0.05, 250000,  2, 0.015, true  },
    };
    for ( int i = 0; i < RI_TUMBLER_VERSIONS; ++i ) t.tumbler [i] = tiers [i];
    t.leadHeat = 5.0;

    t.stuffSameDb [0] = 0.45; t.stuffSameDb [1] = 0.60; t.stuffSameDb [2] = 0.75;
    t.stuffPerCode = 0.10;    t.stuffCodesMax = 0.30;
    t.stuffPerOtherDb = 0.03; t.stuffOtherMax = 0.15;
    t.stuffCap = 0.90;
    t.stuffPolicyBase = 1.1;  t.stuffPolicyPerLevel = 0.1;
    t.stuffTicksPerDifficulty = 40;
    t.stuffLockoutHours = 24;

    t.dbChanceInternal = 35;  t.dbChanceMainframe = 50;
    t.dbEncryptChance = 40;
    t.dbSizeMin = 2;          t.dbSizeMax = 6;
}

// ---- data ------------------------------------------------------------------------------

static void Int ( const RiJson &o, const char *key, int &v, int lo, int hi, const std::string &source, std::vector<std::string> &w )
{
    const RiJson *j = o.Get ( key );
    if ( !j ) return;
    if ( !j->IsNumber () || j->number < lo || j->number > hi ) { w.push_back ( source + ": \"" + key + "\" must be a number in range (kept)" ); return; }
    v = (int) j->number;
}

static void Dbl ( const RiJson &o, const char *key, double &v, double lo, double hi, const std::string &source, std::vector<std::string> &w )
{
    const RiJson *j = o.Get ( key );
    if ( !j ) return;
    if ( !j->IsNumber () || j->number < lo || j->number > hi ) { w.push_back ( source + ": \"" + key + "\" must be a number in range (kept)" ); return; }
    v = j->number;
}

static void MergeStuff ( const RiJson &root, const std::string &source, RiC8Tuning &t, std::vector<std::string> &w );

void RiC8TuningMerge ( const RiJson &root, const std::string &source, RiC8Tuning &t, std::vector<std::string> &w )
{
    MergeStuff ( root, source, t, w );
    const RiJson *d = root.Get ( "dirty" );
    if ( d && d->IsObject () ) {
        Int ( *d, "receipt_per", t.receiptPer, 1, 100000000, source, w );
        Int ( *d, "receipt_max", t.receiptMax, 0, 100, source, w );
        Int ( *d, "daily_per",   t.dailyPer,   1, 100000000, source, w );
        Int ( *d, "daily_max",   t.dailyMax,   0, 100, source, w );
        const RiJson *m = d->Get ( "missions" );
        if ( m && m->IsObject () ) {
            for ( size_t i = 0; i < m->members.size (); ++i ) {
                const RiJson &v = m->members [i].second;
                if ( !v.IsNumber () || v.number < 0.0 || v.number > 1.0 ) { w.push_back ( source + ": dirty share for \"" + m->members [i].first + "\" must be 0..1 (kept)" ); continue; }
                t.dirtyMissions [m->members [i].first] = v.number;
            }
        }
    }

    const RiJson *tu = root.Get ( "tumbler" );
    if ( tu && tu->IsObject () ) {
        Dbl ( *tu, "lead_heat", t.leadHeat, 0.0, 100.0, source, w );
        const RiJson *vs = tu->Get ( "versions" );
        if ( vs && vs->IsArray () ) {
            for ( size_t i = 0; i < vs->items.size () && i < RI_TUMBLER_VERSIONS; ++i ) {
                const RiJson &v = vs->items [i];
                if ( !v.IsObject () ) { w.push_back ( source + ": tumbler version entries must be objects (skipped)" ); continue; }
                RiTumblerTier &tier = t.tumbler [i];
                Dbl ( v, "fee",          tier.fee,         0.0, 0.9, source, w );
                Int ( v, "daily_cap",    tier.dailyCap,    0, 100000000, source, w );
                Int ( v, "settle_hours", tier.settleHours, 0, 24 * 30, source, w );
                Dbl ( v, "lead_chance",  tier.leadChance,  0.0, 1.0, source, w );
                tier.autoMode = v.GetBool ( "auto", tier.autoMode );
            }
        }
    }
}

static void Pct ( const RiJson &o, const char *key, int &v, const std::string &source, std::vector<std::string> &w )
{
    Int ( o, key, v, 0, 100, source, w );
}

static void MergeStuff ( const RiJson &root, const std::string &source, RiC8Tuning &t, std::vector<std::string> &w )
{
    const RiJson *s = root.Get ( "stuffing" );
    if ( s && s->IsObject () ) {
        const RiJson *same = s->Get ( "same_db" );
        if ( same ) {
            if ( !same->IsArray () || same->items.size () != RI_TUMBLER_VERSIONS ) w.push_back ( source + ": \"same_db\" must be an array of 3 chances (kept)" );
            else for ( int i = 0; i < RI_TUMBLER_VERSIONS; ++i ) {
                const RiJson &v = same->items [i];
                if ( v.IsNumber () && v.number >= 0.0 && v.number <= 1.0 ) t.stuffSameDb [i] = v.number;
                else w.push_back ( source + ": \"same_db\" entries must be 0..1 (kept)" );
            }
        }
        Dbl ( *s, "per_code",        t.stuffPerCode,        0.0, 1.0, source, w );
        Dbl ( *s, "codes_max",       t.stuffCodesMax,       0.0, 1.0, source, w );
        Dbl ( *s, "per_other_db",    t.stuffPerOtherDb,     0.0, 1.0, source, w );
        Dbl ( *s, "other_max",       t.stuffOtherMax,       0.0, 1.0, source, w );
        Dbl ( *s, "cap",             t.stuffCap,            0.0, 1.0, source, w );
        Dbl ( *s, "policy_base",     t.stuffPolicyBase,     0.0, 2.0, source, w );
        Dbl ( *s, "policy_per_level", t.stuffPolicyPerLevel, 0.0, 1.0, source, w );
        Int ( *s, "ticks_per_difficulty", t.stuffTicksPerDifficulty, 1, 100000, source, w );
        Int ( *s, "lockout_hours",   t.stuffLockoutHours,   0, 24 * 30, source, w );
    }
    const RiJson *d = root.Get ( "user_dbs" );
    if ( d && d->IsObject () ) {
        Pct ( *d, "chance_internal",  t.dbChanceInternal, source, w );
        Pct ( *d, "chance_mainframe", t.dbChanceMainframe, source, w );
        Pct ( *d, "encrypt_chance",   t.dbEncryptChance, source, w );
        Int ( *d, "size_min", t.dbSizeMin, 1, 20, source, w );
        Int ( *d, "size_max", t.dbSizeMax, 1, 20, source, w );
        if ( t.dbSizeMax < t.dbSizeMin ) { w.push_back ( source + ": user_dbs size_max below size_min (raised)" ); t.dbSizeMax = t.dbSizeMin; }
    }
}

// ---- dirty money ---------------------------------------------------------------------------

double RiDirtyReceiptHeat ( const RiC8Tuning &t, long long credits, double knob )
{
    if ( credits <= 0 || knob <= 0.0 || t.receiptMax <= 0 ) return 0.0;
    long long steps = ( credits + t.receiptPer - 1 ) / t.receiptPer;
    if ( steps < 1 ) steps = 1;
    if ( steps > t.receiptMax ) steps = t.receiptMax;
    return (double) steps * knob;
}

double RiDirtyDailyHeat ( const RiC8Tuning &t, long long dirty, double knob )
{
    if ( dirty <= 0 || knob <= 0.0 ) return 0.0;
    long long steps = dirty / t.dailyPer;
    if ( steps > t.dailyMax ) steps = t.dailyMax;
    return (double) steps * knob;
}

double RiDirtyMissionShare ( const RiC8Tuning &t, const char *name )
{
    if ( !name ) return 0.0;
    std::map<std::string, double>::const_iterator it = t.dirtyMissions.find ( name );
    return it == t.dirtyMissions.end () ? 0.0 : it->second;
}

const char *RiMissionTypeName ( int TYPE )
{
    // Numbers from world/generator/missiongenerator.h (MISSION_*), kept here so the rules stay engine free.
    switch ( TYPE ) {
        case 1:  return "stealfile";
        case 2:  return "destroyfile";
        case 3:  return "finddata";
        case 4:  return "changedata";
        case 5:  return "frameuser";
        case 6:  return "traceuser";
        case 7:  return "changeaccount";
        case 8:  return "removecomputer";
        case 9:  return "removecompany";
        case 10: return "removeuser";
        case 20: return "payfine";
        default: return NULL;
    }
}

// ---- ledger --------------------------------------------------------------------------------

long long RiDirtyLedger::PendingTotal () const
{
    long long sum = 0;
    for ( size_t i = 0; i < pending.size (); ++i ) sum += pending [i].amount;
    return sum;
}

void RiDirtyClampToBalance ( RiDirtyLedger &l, long long balance )
{
    if ( balance < 0 ) balance = 0;
    long long over = l.Exposure () - balance;
    if ( over <= 0 ) return;
    long long cut = over < l.dirty ? over : l.dirty;
    l.dirty -= cut;
    over -= cut;
    while ( over > 0 && !l.pending.empty () ) {
        RiDirtyBatch &b = l.pending.back ();
        if ( b.amount <= over ) { over -= b.amount; l.pending.pop_back (); }
        else { b.amount -= over; over = 0; }
    }
}

static const RiTumblerTier *Tier ( const RiC8Tuning &t, int version )
{
    if ( version < 1 ) return NULL;
    if ( version > RI_TUMBLER_VERSIONS ) version = RI_TUMBLER_VERSIONS;
    return &t.tumbler [version - 1];
}

long long RiTumblerAllowance ( const RiC8Tuning &t, const RiDirtyLedger &l, int version, long long want, long long today )
{
    const RiTumblerTier *tier = Tier ( t, version );
    if ( !tier || want <= 0 ) return 0;
    long long used = l.day == today ? l.launderedToday : 0;
    long long left = (long long) tier->dailyCap - used;
    if ( left <= 0 ) return 0;
    if ( want > left ) want = left;
    return want;
}

long long RiTumblerFee ( const RiC8Tuning &t, int version, long long amount )
{
    const RiTumblerTier *tier = Tier ( t, version );
    if ( !tier || amount <= 0 ) return 0;
    return (long long) ceil ( (double) amount * tier->fee - 1e-9 );
}

long long RiTumblerLaunder ( const RiC8Tuning &t, RiDirtyLedger &l, int version, long long amount, long long hourNow, long long today )
{
    const RiTumblerTier *tier = Tier ( t, version );
    if ( !tier || amount <= 0 ) return 0;
    if ( l.day != today ) { l.day = today; l.launderedToday = 0; }
    if ( amount > l.dirty ) amount = l.dirty;
    if ( amount <= 0 ) return 0;
    l.dirty -= amount;
    l.launderedToday += amount;
    RiDirtyBatch b;
    b.amount = amount;
    b.settleHour = hourNow + tier->settleHours;
    l.pending.push_back ( b );
    return amount;
}

int RiTumblerSettle ( RiDirtyLedger &l, long long hourNow, long long *settledAmount )
{
    int n = 0;
    long long sum = 0;
    for ( size_t i = 0; i < l.pending.size (); ) {
        if ( l.pending [i].settleHour <= hourNow ) {
            sum += l.pending [i].amount;
            l.launderedTotal += l.pending [i].amount;
            l.pending.erase ( l.pending.begin () + i );
            ++n;
        }
        else ++i;
    }
    if ( settledAmount ) *settledAmount = sum;
    return n;
}

// ---- credential stuffing -------------------------------------------------------------------

static double Clamp01 ( double v ) { return v < 0.0 ? 0.0 : v > 1.0 ? 1.0 : v; }

double RiStuffChance ( const RiC8Tuning &t, const RiStuffPool &pool, int version, int maxSecurityLevel, double knob )
{
    if ( version < 1 ) return 0.0;
    if ( version > RI_TUMBLER_VERSIONS ) version = RI_TUMBLER_VERSIONS;

    double miss = 1.0;
    if ( pool.sameCompanyDb ) miss *= 1.0 - Clamp01 ( t.stuffSameDb [version - 1] );
    double codes = pool.codesSameCompany > 0 ? pool.codesSameCompany * t.stuffPerCode : 0.0;
    if ( codes > t.stuffCodesMax ) codes = t.stuffCodesMax;
    miss *= 1.0 - Clamp01 ( codes );
    double other = pool.otherDbs > 0 ? pool.otherDbs * t.stuffPerOtherDb : 0.0;
    if ( other > t.stuffOtherMax ) other = t.stuffOtherMax;
    miss *= 1.0 - Clamp01 ( other );

    if ( maxSecurityLevel < 0 ) maxSecurityLevel = 0;
    double policy = t.stuffPolicyBase - t.stuffPolicyPerLevel * maxSecurityLevel;
    if ( policy < 0.0 ) policy = 0.0;
    double p = ( 1.0 - miss ) * policy * ( knob > 0.0 ? knob : 0.0 );
    return p > t.stuffCap ? t.stuffCap : p;
}

unsigned int RiC8Hash ( unsigned int salt, const char *a, const char *b, unsigned int extra )
{
    unsigned int h = 2166136261u ^ salt;
    for ( const char *p = a; p && *p; ++p ) { h ^= (unsigned char) *p; h *= 16777619u; }
    h ^= '|'; h *= 16777619u;
    for ( const char *p = b; p && *p; ++p ) { h ^= (unsigned char) *p; h *= 16777619u; }
    h ^= extra; h *= 16777619u;
    h ^= h >> 15; h *= 0x2c1b3c6du; h ^= h >> 12;
    return h;
}

double RiStuffRoll ( unsigned int salt, const char *ip, long long day, const RiStuffPool &pool )
{
    char sig [64];
    snprintf ( sig, sizeof ( sig ), "%lld/%d/%d/%d", day, pool.sameCompanyDb ? 1 : 0, pool.codesSameCompany, pool.otherDbs );
    return ( RiC8Hash ( salt, ip, sig, 0x57u ) % 10000u ) / 10000.0;
}

int RiStuffTicks ( const RiC8Tuning &t, int screenDifficulty, int version )
{
    if ( version < 1 ) version = 1;
    if ( screenDifficulty < 1 ) screenDifficulty = 1;
    int ticks = t.stuffTicksPerDifficulty * screenDifficulty / version;
    return ticks < 1 ? 1 : ticks;
}

std::string RiUserDbTitle ( const char *company, int maxlen )
{
    std::string suffix = RI_USERDB_SUFFIX;
    std::string name = company ? company : "";
    int room = maxlen - 1 - (int) suffix.size ();
    if ( room < 1 ) room = 1;
    if ( (int) name.size () > room ) name.resize ( room );
    return name + suffix;
}

bool RiUserDbCompany ( const char *title, std::string &company )
{
    if ( !title ) return false;
    size_t n = strlen ( title ), s = strlen ( RI_USERDB_SUFFIX );
    if ( n <= s || strcmp ( title + n - s, RI_USERDB_SUFFIX ) != 0 ) return false;
    company.assign ( title, n - s );
    return true;
}

bool RiUserDbMatches ( const char *title, const char *company )
{
    std::string c;
    if ( !company || !RiUserDbCompany ( title, c ) || c.empty () ) return false;
    return strncmp ( company, c.c_str (), c.size () ) == 0 && ( strlen ( company ) == c.size () || c.size () >= 55 );     // 55: a company cut short by the 64-char title
}

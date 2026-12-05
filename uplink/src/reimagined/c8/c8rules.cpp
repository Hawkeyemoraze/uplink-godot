// ReImagined (C8): pure rules, see c8rules.h.

#include <math.h>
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

void RiC8TuningMerge ( const RiJson &root, const std::string &source, RiC8Tuning &t, std::vector<std::string> &w )
{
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

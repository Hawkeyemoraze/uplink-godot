// ReImagined: unit tests for player trading and the regulator (reimagined/market/trading.*).
// "ri_trading_tests stats [hacks a month]" prints what blind option buying returns
// over simulated years, for tuning the prices (docs/reimagined/TRADING.md).

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

#include "reimagined/market/trading.h"

static int g_failures = 0;
#define CHECK(cond) do { if ( !(cond) ) { ++g_failures; printf ( "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond ); } } while (0)

static void Populate ( RiMarket &m, int n, uint64_t seed )
{
    m.Reset ();
    m.Seed ( seed );
    static const char *suffix [] = { "Systems", "Industries", "Biotech", "Media", "Energy", "Trading", "Dynamics", "Corporation" };
    for ( int i = 0; i < n; ++i ) {
        char name [64];
        snprintf ( name, sizeof ( name ), "Company%02d %s", i, suffix [i % 8] );
        m.AddCompany ( name, -1, 100 + 17 * ( i % 13 ), 10 + ( i % 7 ) * 4 - 12, 8 + ( i * 5 ) % 40, ( i * 37 ) % 120 - 60, false, false );
    }
    m.MarkSeeded ( 1000 );
}

static void TestPricing ()
{
    // Put-call parity and the textbook at-the-money value (about 0.4 x sigma x spot).
    double call = RiTrading::OptionValue ( RI_TRADE_CALL, 200, 190, 0.08 );
    double put  = RiTrading::OptionValue ( RI_TRADE_PUT,  200, 190, 0.08 );
    CHECK ( fabs ( ( call - put ) - ( 200 - 190 ) ) < 1e-6 );
    double atm = RiTrading::OptionValue ( RI_TRADE_CALL, 200, 200, 0.05 );
    CHECK ( atm > 3.9 && atm < 4.1 );
    CHECK ( RiTrading::OptionValue ( RI_TRADE_PUT, 200, 220, 0 ) == 20 );
    CHECK ( RiTrading::OptionValue ( RI_TRADE_CALL, 200, 220, 0 ) == 0 );
    CHECK ( RiTrading::OptionValue ( RI_TRADE_PUT, 0, 220, 0.1 ) == 220 );

    RiMarket m;
    Populate ( m, 12, 99 );
    RiTrading t;
    const RiMktCompany *c = m.GetCompany ( 3 );

    // Longer and closer to the money costs more; never below what it is worth today.
    for ( int kind = RI_TRADE_CALL; kind <= RI_TRADE_PUT; ++kind ) {
        double previous = 0;
        for ( int e = 0; e < RI_TRADE_NUM_EXPIRIES; ++e ) {
            double ask = t.Ask ( *c, kind, t.StrikeFor ( *c, 2 ), t.tuning.expiryDays [e] * 24.0 );
            CHECK ( ask > previous );
            CHECK ( t.Bid ( *c, kind, t.StrikeFor ( *c, 2 ), t.tuning.expiryDays [e] * 24.0 ) < ask );
            previous = ask;
        }
        for ( int s = 0; s < RI_TRADE_NUM_STRIKES; ++s )
            CHECK ( t.Ask ( *c, kind, t.StrikeFor ( *c, s ), 72 ) >= RiTrading::Intrinsic ( kind, c->price, t.StrikeFor ( *c, s ) ) );
    }
    CHECK ( t.Ask ( *c, RI_TRADE_PUT, t.StrikeFor ( *c, 0 ), 72 ) < t.Ask ( *c, RI_TRADE_PUT, t.StrikeFor ( *c, 4 ), 72 ) );
    CHECK ( t.Ask ( *c, RI_TRADE_CALL, t.StrikeFor ( *c, 0 ), 72 ) > t.Ask ( *c, RI_TRADE_CALL, t.StrikeFor ( *c, 4 ), 72 ) );

    // A company that was just hit is jumpy and under attack: its puts cost more.
    double calm = t.Ask ( *c, RI_TRADE_PUT, t.StrikeFor ( *c, 2 ), 72 ) / c->price;
    m.ApplyShock ( c->name.c_str (), RI_SHOCK_SYSTEM_SHUTDOWN, 0.5 );
    double shaken = t.Ask ( *c, RI_TRADE_PUT, t.StrikeFor ( *c, 2 ), 72 ) / c->price;
    CHECK ( shaken > calm * 1.3 );
}

static void TestOrders ()
{
    RiMarket m;
    Populate ( m, 12, 7 );
    RiTrading t;
    const RiMktCompany *c = m.GetCompany ( 2 );
    int64_t now = m.LastHour ();
    double strike = t.StrikeFor ( *c, 2 );
    int cost = 0, id = 0;

    CHECK ( t.BuyOption ( *c, RI_TRADE_PUT, strike, 7, 0, now, 100000, 0, &cost ) == RI_TRADE_BAD_ORDER );
    CHECK ( t.BuyOption ( *c, RI_TRADE_SHARE, strike, 7, 10, now, 100000, 0, &cost ) == RI_TRADE_BAD_ORDER );
    CHECK ( t.BuyOption ( *c, RI_TRADE_PUT, c->price * 10, 7, 10, now, 100000, 0, &cost ) == RI_TRADE_BAD_ORDER );
    CHECK ( t.BuyOption ( *c, RI_TRADE_PUT, strike, 7, 50, now, 1, 0, &cost ) == RI_TRADE_NO_CASH && cost > 1 );
    CHECK ( t.NumOptions () == 0 );

    // The limit is on shares x price, and grows with the Uplink rating.
    int most = (int) ( t.NotionalLimit ( 0 ) / c->price );
    CHECK ( t.BuyOption ( *c, RI_TRADE_PUT, strike, 7, most + 1, now, 10000000, 0, &cost ) == RI_TRADE_OVER_LIMIT );
    CHECK ( t.BuyOption ( *c, RI_TRADE_PUT, strike, 7, most + 1, now, 10000000, 4, &cost ) == RI_TRADE_OK );
    CHECK ( t.BuyOption ( *c, RI_TRADE_CALL, strike, 7, 2 * most, now, 10000000, 4, &cost ) == RI_TRADE_OVER_LIMIT );
    CHECK ( t.NumOptions () == 1 );
    CHECK ( t.NotionalUsed ( c->name.c_str () ) > t.NotionalLimit ( 0 ) );

    // Selling back at once loses the spread and nothing else.
    RiSettlement s;
    int premium = t.GetOption ( 0 )->premium;
    CHECK ( t.CloseOption ( t.GetOption ( 0 )->id, m, now, &s ) == RI_TRADE_OK );
    CHECK ( s.payout < premium && s.payout > premium * 0.9 && s.profit == s.payout - premium && !s.opensCase );
    CHECK ( t.NumOptions () == 0 && t.RealisedProfit () == s.profit );
    CHECK ( t.CloseOption ( 12345, m, now, &s ) == RI_TRADE_NOT_FOUND );

    // No more than maxOptions positions.
    for ( int i = 0; i < t.tuning.maxOptions; ++i )
        CHECK ( t.BuyOption ( *m.GetCompany ( i % 12 ), RI_TRADE_CALL, t.StrikeFor ( *m.GetCompany ( i % 12 ), 3 ), 3, 1, now, 100000, 0, &cost, &id ) == RI_TRADE_OK );
    CHECK ( t.BuyOption ( *c, RI_TRADE_CALL, strike, 3, 1, now, 100000, 0, &cost ) == RI_TRADE_TOO_MANY );

    // Expiry pays the intrinsic value at the price of the day.
    RiTrading e;
    CHECK ( e.BuyOption ( *c, RI_TRADE_PUT, strike, 3, 20, now, 100000, 0, &cost, &id ) == RI_TRADE_OK );
    CHECK ( e.BuyOption ( *c, RI_TRADE_CALL, strike, 3, 20, now, 100000, 0, &cost ) == RI_TRADE_OK );
    std::vector<RiSettlement> out;
    e.Expire ( m, now + 71, out );
    CHECK ( out.empty () && e.NumOptions () == 2 );
    m.Advance ( now + 72 );
    e.Expire ( m, now + 72, out );
    CHECK ( out.size () == 2 && e.NumOptions () == 0 );
    if ( out.size () == 2 ) {
        const RiMktCompany *after = m.Find ( c->name.c_str () );
        CHECK ( out [0].expired && out [0].payout == (int) floor ( RiTrading::Intrinsic ( RI_TRADE_PUT, after->price, strike ) * 20 ) );
        CHECK ( out [1].payout == (int) floor ( RiTrading::Intrinsic ( RI_TRADE_CALL, after->price, strike ) * 20 ) );
        CHECK ( out [0].payout == 0 || out [1].payout == 0 );
    }

    // A suspended company cannot be traded and its options wait; liquidation pays the puts in full.
    RiMarket x;
    Populate ( x, 12, 21 );
    RiTrading w;
    RiMktCompany *victim = x.GetCompany ( 5 );
    std::string name = victim->name;
    double k = w.StrikeFor ( *victim, 2 );
    now = x.LastHour ();
    CHECK ( w.BuyOption ( *victim, RI_TRADE_PUT, k, 3, 10, now, 100000, 0, &cost, &id ) == RI_TRADE_OK );
    victim->life = RI_LIFE_ADMINISTRATION;
    CHECK ( w.CheckOption ( *victim, RI_TRADE_PUT, k, 3, 10, now, 100000, 0 ) == RI_TRADE_NOT_TRADING );
    CHECK ( w.CloseOption ( id, x, now, NULL ) == RI_TRADE_NOT_TRADING );
    CHECK ( w.OptionWorth ( *w.GetOption ( 0 ), x, now ) == 0 );
    out.clear ();
    w.Expire ( x, now + 500, out );
    CHECK ( out.empty () && w.NumOptions () == 1 );
    x.Find ( name.c_str () )->life = RI_LIFE_DEFUNCT;
    w.Expire ( x, now + 501, out );
    CHECK ( out.size () == 1 && out [0].payout == (int) ( k * 10 ) );
}

// Opens a put, hits the company 'age' hours later, closes it in profit and
// returns the taint on the case (0 when there is none).
static double TaintAfter ( int age, int *profit = NULL )
{
    RiMarket m;
    Populate ( m, 12, 5 );
    RiTrading t;
    const RiMktCompany *c = m.GetCompany ( 4 );
    std::string name = c->name;
    int64_t now = m.LastHour ();
    int cost = 0, id = 0;
    t.BuyOption ( *c, RI_TRADE_PUT, t.StrikeFor ( *c, 2 ), 30, 100, now, 1000000, 0, &cost, &id );
    std::vector<std::string> gainers;
    t.OnPlayerShock ( name.c_str (), gainers, now + age );
    m.Find ( name.c_str () )->price *= 0.6;         // the crash
    RiSettlement s;
    t.CloseOption ( id, m, now + age + 1, &s );
    if ( profit ) *profit = s.profit;
    CHECK ( s.opensCase == ( t.NumCases () == 1 ) );
    return t.NumCases () ? t.GetCase ( 0 )->taint : 0.0;
}

static void TestRegulator ()
{
    // The closer the bet is to the hack, the more it stands out.
    int profit = 0;
    CHECK ( TaintAfter ( 2, &profit ) == 1.0 && profit > 3000 );
    CHECK ( TaintAfter ( 48 ) == 0.7 );
    CHECK ( TaintAfter ( 5 * 24 ) == 0.4 );
    CHECK ( TaintAfter ( 20 * 24 ) == 0.15 );

    RiMarket m;
    Populate ( m, 12, 5 );
    RiTrading t;
    int64_t now = m.LastHour ();
    const RiMktCompany *victim = m.GetCompany ( 4 ), *rival = m.GetCompany ( 6 ), *other = m.GetCompany ( 8 );
    std::string vName = victim->name, rName = rival->name, oName = other->name;
    std::vector<std::string> gainers ( 1, rName );
    int cost = 0, putId = 0, callId = 0, cleanId = 0, lateId = 0;

    // A hack with no position: nothing. An honest profit: no case.
    t.OnPlayerShock ( vName.c_str (), gainers, now );
    CHECK ( t.NumCases () == 0 );
    now += 100;
    t.BuyOption ( *other, RI_TRADE_PUT, t.StrikeFor ( *other, 2 ), 30, 50, now, 1000000, 0, &cost, &cleanId );
    t.BuyOption ( *victim, RI_TRADE_PUT, t.StrikeFor ( *victim, 2 ), 30, 50, now, 1000000, 0, &cost, &putId );
    t.BuyOption ( *victim, RI_TRADE_CALL, t.StrikeFor ( *victim, 2 ), 30, 5, now, 1000000, 0, &cost );
    t.BuyOption ( *rival, RI_TRADE_CALL, t.StrikeFor ( *rival, 2 ), 30, 50, now, 1000000, 0, &cost, &callId );
    t.OnShareTrade ( rName.c_str (), 100, rival->price, now, m );
    t.OnShareTrade ( oName.c_str (), 100, other->price, now, m );

    t.OnPlayerShock ( vName.c_str (), gainers, now + 10 );
    CHECK ( t.FindOption ( putId )->taint == 1.0 );
    CHECK ( t.FindOption ( callId )->taint == t.tuning.gainerWeight );
    CHECK ( t.FindOption ( cleanId )->taint == 0 );
    for ( int i = 0; i < t.NumOptions (); ++i )
        if ( t.GetOption ( i )->kind == RI_TRADE_CALL && t.GetOption ( i )->company == vName ) CHECK ( t.GetOption ( i )->taint == 0 );

    // Buying the put while the price is still falling is no cleaner; a day later it is public news.
    t.BuyOption ( *victim, RI_TRADE_PUT, t.StrikeFor ( *victim, 2 ), 3, 5, now + 14, 1000000, 0, &cost, &lateId );
    CHECK ( t.FindOption ( lateId )->taint == 1.0 );
    t.BuyOption ( *victim, RI_TRADE_PUT, t.StrikeFor ( *victim, 2 ), 3, 5, now + 40, 1000000, 0, &cost, &lateId );
    CHECK ( t.FindOption ( lateId )->taint == 0 );

    m.Find ( vName.c_str () )->price *= 0.6;
    m.Find ( oName.c_str () )->price *= 0.6;
    m.Find ( rName.c_str () )->price *= 1.3;

    RiSettlement s;
    CHECK ( t.CloseOption ( cleanId, m, now + 20, &s ) == RI_TRADE_OK && s.profit > 1000 && !s.opensCase );
    CHECK ( t.CloseOption ( putId, m, now + 20, &s ) == RI_TRADE_OK && s.profit > 1000 && s.opensCase );
    CHECK ( t.NumCases () == 1 && t.GetCase ( 0 )->profit == s.profit && t.GetCase ( 0 )->kind == RI_TRADE_PUT );
    CHECK ( t.GetCase ( 0 )->reviewHour >= now + 20 + t.tuning.reviewMinHours && t.GetCase ( 0 )->reviewHour <= now + 20 + t.tuning.reviewMaxHours );

    // Shares in the company that gained: only the lot held through the hack counts.
    CHECK ( t.OnShareTrade ( rName.c_str (), -100, m.Find ( rName.c_str () )->price, now + 20, m ) );
    CHECK ( t.NumCases () == 2 && t.GetCase ( 1 )->kind == RI_TRADE_SHARE && t.GetCase ( 1 )->taint == t.tuning.gainerWeight );
    CHECK ( !t.OnShareTrade ( oName.c_str (), -100, m.Find ( oName.c_str () )->price, now + 20, m ) );
    CHECK ( t.LotShares ( rName.c_str () ) == 0 && t.LotShares ( oName.c_str () ) == 0 );
    // Selling shares the book never saw bought is not an error.
    CHECK ( !t.OnShareTrade ( vName.c_str (), -500, 10, now + 20, m ) );

    // A small tainted gain is not worth a file.
    RiTrading small;
    int id = 0;
    small.BuyOption ( *other, RI_TRADE_PUT, small.StrikeFor ( *other, 2 ), 30, 1, now, 1000000, 0, &cost, &id );
    small.OnPlayerShock ( oName.c_str (), gainers, now + 1 );
    m.Find ( oName.c_str () )->price *= 0.7;
    CHECK ( small.CloseOption ( id, m, now + 2, &s ) == RI_TRADE_OK && s.profit > 0 && s.profit < small.tuning.smallProfit && !s.opensCase );

    // Nothing is decided before the review date.
    std::vector<RiRegVerdict> verdicts;
    t.Review ( m, now + 21, 1.0, verdicts );
    CHECK ( verdicts.empty () && t.NumCases () == 2 );
    t.Review ( m, now + 20 + t.tuning.reviewMaxHours, 1.0, verdicts );
    CHECK ( verdicts.size () == 2 && t.NumCases () == 0 );

    // Chances: zero without taint, growing with size, heat, priors and the knob, never certain.
    RiTrading f;
    CHECK ( f.FlagChance ( 0, 100000, 100, 2.0 ) == 0 );
    CHECK ( fabs ( f.FlagChance ( 1.0, 0, 0, 1.0 ) - f.tuning.baseChance ) < 1e-9 );
    CHECK ( f.FlagChance ( 1.0, 40000, 0, 1.0 ) > f.FlagChance ( 1.0, 5000, 0, 1.0 ) );
    CHECK ( f.FlagChance ( 0.4, 40000, 0, 1.0 ) < f.FlagChance ( 1.0, 40000, 0, 1.0 ) * 0.5 );
    CHECK ( f.FlagChance ( 1.0, 5000, 100, 1.0 ) > f.FlagChance ( 1.0, 5000, 0, 1.0 ) );
    CHECK ( f.FlagChance ( 1.0, 5000, 0, 0.5 ) < f.FlagChance ( 1.0, 5000, 0, 1.0 ) );
    CHECK ( f.FlagChance ( 1.0, 1000000, 100, 2.0 ) == 0.95 );
}

// Repeats the same insider play; returns how often it was flagged of n.
static int Campaign ( int n, double knob, int *banned, int64_t *fines, int64_t *profits )
{
    RiMarket m;
    Populate ( m, 12, 77 );
    RiTrading t;
    t.tuning.priorDecayDays = 0;            // judge every case with the priors it had
    t.tuning.banAtPriors = 1000000;
    int flagged = 0;
    for ( int i = 0; i < n; ++i ) {
        RiTrading one;
        one.tuning.banDays = 0;
        const RiMktCompany *c = m.GetCompany ( i % 12 );
        std::string name = c->name;
        int64_t now = m.LastHour ();
        int cost = 0, id = 0;
        one.BuyOption ( *c, RI_TRADE_PUT, one.StrikeFor ( *c, 2 ), 3, (int) ( 20000 / c->price ), now, 1000000, 0, &cost, &id );
        one.OnPlayerShock ( name.c_str (), std::vector<std::string> (), now + 6 );
        double before = c->price;
        m.Find ( name.c_str () )->price *= 0.65;
        RiSettlement s;
        one.CloseOption ( id, m, now + 12, &s );
        m.Find ( name.c_str () )->price = before;
        std::vector<RiRegVerdict> v;
        one.Review ( m, now + 12 + one.tuning.reviewMaxHours, knob, v );
        if ( v.size () == 1 ) {
            if ( profits ) *profits += v [0].file.profit;
            if ( v [0].flagged ) { ++flagged; if ( fines ) *fines += v [0].fine; if ( banned && v [0].banned ) ++*banned; }
        }
    }
    (void) t;
    return flagged;
}

static void TestOdds ()
{
    // A 20,000 exposure put right before a destroyed system: about 6,000 profit,
    // flagged roughly four times in ten on Agent, and the fine is 30% of the gain.
    int64_t fines = 0, profits = 0;
    int flagged = Campaign ( 2000, 1.0, NULL, &fines, &profits );
    CHECK ( flagged > 2000 * 0.33 && flagged < 2000 * 0.50 );
    CHECK ( profits / 2000 > 4500 && profits / 2000 < 8000 );
    CHECK ( fines > 0 && fabs ( (double) fines / flagged - 0.30 * profits / 2000 ) < 0.05 * profits / 2000 );
    CHECK ( Campaign ( 2000, 0.5, NULL, NULL, NULL ) < flagged * 0.6 );
    CHECK ( Campaign ( 2000, 1.5, NULL, NULL, NULL ) > flagged * 1.3 );

    // Repeat offenders: bigger fines, better odds for the regulator, then a ban; and it is forgotten in time.
    RiMarket m;
    Populate ( m, 12, 3 );
    RiTrading t;
    int64_t now = m.LastHour ();
    int lastFine = 0, findings = 0;
    bool banned = false;
    for ( int i = 0; i < 400 && !banned; ++i ) {
        const RiMktCompany *c = m.GetCompany ( i % 12 );
        std::string name = c->name;
        int cost = 0, id = 0;
        if ( t.BuyOption ( *c, RI_TRADE_PUT, t.StrikeFor ( *c, 2 ), 3, (int) ( 20000 / c->price ), now, 1000000, 0, &cost, &id ) != RI_TRADE_OK ) break;
        t.OnPlayerShock ( name.c_str (), std::vector<std::string> (), now + 1 );
        double before = c->price;
        m.Find ( name.c_str () )->price *= 0.65;
        t.CloseOption ( id, m, now + 2, NULL );
        m.Find ( name.c_str () )->price = before;
        now += 80;
        std::vector<RiRegVerdict> v;
        t.Review ( m, now, 1.0, v );
        CHECK ( v.size () == 1 );
        if ( v.size () == 1 && v [0].flagged ) {
            ++findings;
            CHECK ( v [0].fine > lastFine && v [0].priors == findings );
            lastFine = v [0].fine;
            banned = v [0].banned;
        }
    }
    CHECK ( banned && findings == t.tuning.banAtPriors && t.Banned ( now ) );
    CHECK ( t.CheckOption ( *m.GetCompany ( 0 ), RI_TRADE_PUT, t.StrikeFor ( *m.GetCompany ( 0 ), 2 ), 3, 1, now, 1000000, 0 ) == RI_TRADE_BANNED );
    CHECK ( !t.Banned ( now + t.tuning.banDays * 24 ) );
    std::vector<RiRegVerdict> none;
    for ( int d = 1; d <= 3 * t.tuning.priorDecayDays; ++d ) t.Review ( m, now + d * 24, 1.0, none );
    CHECK ( t.Priors () == 0 && none.empty () );
}

static void TestSave ()
{
    RiMarket m;
    Populate ( m, 12, 11 );
    RiTrading t;
    int64_t now = m.LastHour ();
    int cost = 0, id = 0;
    const RiMktCompany *a = m.GetCompany ( 1 ), *b = m.GetCompany ( 2 );
    std::string aName = a->name;
    t.BuyOption ( *a, RI_TRADE_PUT, t.StrikeFor ( *a, 2 ), 30, 60, now, 1000000, 0, &cost, &id );
    t.BuyOption ( *b, RI_TRADE_CALL, t.StrikeFor ( *b, 3 ), 7, 40, now, 1000000, 0, &cost );
    t.OnShareTrade ( b->name.c_str (), 250, b->price, now, m );
    t.OnPlayerShock ( aName.c_str (), std::vector<std::string> ( 1, b->name ), now + 3 );
    t.BuyOption ( *a, RI_TRADE_PUT, t.StrikeFor ( *a, 1 ), 30, 60, now + 4, 1000000, 0, &cost, &id );
    m.Find ( aName.c_str () )->price *= 0.6;
    t.CloseOption ( id, m, now + 5, NULL );
    CHECK ( t.NumOptions () == 2 && t.NumCases () == 1 );

    const char *path = "ri_trading_test.tmp";
    FILE *f = fopen ( path, "wb" );
    CHECK ( f != NULL );
    if ( !f ) return;
    t.Save ( f );
    fclose ( f );

    RiTrading u;
    f = fopen ( path, "rb" );
    CHECK ( f && u.Load ( f, 1 ) );
    if ( f ) { CHECK ( fgetc ( f ) == EOF ); fclose ( f ); }
    CHECK ( u.NumOptions () == 2 && u.NumCases () == 1 && u.RealisedProfit () == t.RealisedProfit () );
    CHECK ( u.GetOption ( 0 )->taint == 1.0 && u.GetOption ( 0 )->strike == t.GetOption ( 0 )->strike && u.GetOption ( 0 )->qty == 60 );
    CHECK ( u.GetOption ( 1 )->taint == t.tuning.gainerWeight && u.GetOption ( 1 )->expiryHour == now + 7 * 24 );
    CHECK ( u.LotShares ( b->name.c_str () ) == 250 );
    CHECK ( u.GetCase ( 0 )->profit == t.GetCase ( 0 )->profit && u.GetCase ( 0 )->reviewHour == t.GetCase ( 0 )->reviewHour );
    // The remembered hack still taints a put opened within hours of it, after a load.
    u.BuyOption ( *m.Find ( aName.c_str () ), RI_TRADE_PUT, u.StrikeFor ( *m.Find ( aName.c_str () ), 2 ), 3, 5, now + 6, 1000000, 0, &cost, &id );
    CHECK ( u.FindOption ( id ) && u.FindOption ( id )->taint == 1.0 && id > t.GetOption ( 1 )->id );

    // A cut-off block is refused and leaves an empty book.
    f = fopen ( path, "rb" );
    fseek ( f, 0, SEEK_END );
    long size = ftell ( f );
    fclose ( f );
    f = fopen ( path, "rb+" );
    std::vector<char> bytes ( (size_t) size );
    CHECK ( fread ( &bytes [0], 1, (size_t) size, f ) == (size_t) size );
    fclose ( f );
    f = fopen ( path, "wb" );
    fwrite ( &bytes [0], 1, (size_t) size / 2, f );
    fclose ( f );
    f = fopen ( path, "rb" );
    RiTrading broken;
    CHECK ( !broken.Load ( f, 1 ) );
    fclose ( f );
    remove ( path );
}

// What blind buying returns: every company, every strike, held to expiry.
static void Stats ( double hacksPerMonth )
{
    RiTrading t;
    printf ( "blind buying, %.0f destroyed system(s) a month among 30 companies, 20 simulated years\n", hacksPerMonth );
    printf ( "            strike:   -20%%   -10%%   at    +10%%   +20%%\n" );
    for ( int e = 0; e < RI_TRADE_NUM_EXPIRIES; ++e ) {
        int days = t.tuning.expiryDays [e];
        double cost [2][RI_TRADE_NUM_STRIKES] = { { 0 } }, pay [2][RI_TRADE_NUM_STRIKES] = { { 0 } };
        double moves = 0;
        long n = 0;
        for ( int seed = 1; seed <= 20; ++seed ) {
            RiMarket m;
            Populate ( m, 30, (uint64_t) seed * 7919 );
            m.Advance ( m.LastHour () + 24 * 10 );
            for ( int step = 0; step < 360 / days; ++step ) {
                struct Quote { double spot, strike [RI_TRADE_NUM_STRIKES], ask [2][RI_TRADE_NUM_STRIKES]; };
                std::vector<Quote> q ( (size_t) m.NumCompanies () );
                for ( int i = 0; i < m.NumCompanies (); ++i ) {
                    const RiMktCompany *c = m.GetCompany ( i );
                    q [i].spot = c->IsTrading () ? c->price : 0;
                    for ( int k = 0; k < RI_TRADE_NUM_STRIKES; ++k ) {
                        q [i].strike [k] = t.StrikeFor ( *c, k );
                        for ( int kind = 0; kind < 2; ++kind ) q [i].ask [kind][k] = t.Ask ( *c, kind + 1, q [i].strike [k], days * 24.0 );
                    }
                }
                for ( int d = 0; d < days; ++d ) {
                    m.Advance ( m.LastHour () + 24 );
                    if ( hacksPerMonth > 0 && m.RandUnit () < hacksPerMonth / 30.0 )
                        m.ApplyShock ( m.GetCompany ( (int) m.RandInt ( (uint32_t) m.NumCompanies () ) )->name.c_str (), RI_SHOCK_SYSTEM_DESTROYED, m.RandUnit () );
                }
                std::vector<RiMarketEvent> ev;
                m.PollEvents ( ev );
                for ( int i = 0; i < m.NumCompanies (); ++i ) {
                    const RiMktCompany *c = m.GetCompany ( i );
                    if ( q [i].spot <= 0 || c->life == RI_LIFE_ADMINISTRATION ) continue;
                    double spot = c->IsListed () ? c->price : 0.0;
                    if ( spot > 0 ) { double r = log ( spot / q [i].spot ); moves += r * r; ++n; }
                    for ( int k = 0; k < RI_TRADE_NUM_STRIKES; ++k )
                        for ( int kind = 0; kind < 2; ++kind ) {
                            cost [kind][k] += q [i].ask [kind][k];
                            pay [kind][k] += RiTrading::Intrinsic ( kind + 1, spot, q [i].strike [k] );
                        }
                }
            }
        }
        for ( int kind = 0; kind < 2; ++kind ) {
            printf ( "%2d days %s return:", days, kind == 0 ? "call" : "put " );
            for ( int k = 0; k < RI_TRADE_NUM_STRIKES; ++k ) printf ( " %+5.0f%%", ( pay [kind][k] / cost [kind][k] - 1.0 ) * 100.0 );
            if ( kind == 0 ) printf ( "   (typical move over the period %.1f%%)", sqrt ( moves / n ) * 100.0 );
            printf ( "\n" );
        }
    }
}

int main ( int argc, char **argv )
{
    if ( argc > 1 && strcmp ( argv [1], "stats" ) == 0 ) {
        Stats ( argc > 2 ? atof ( argv [2] ) : 0.0 );
        return 0;
    }

    TestPricing ();
    TestOrders ();
    TestRegulator ();
    TestOdds ();
    TestSave ();

    if ( g_failures ) { printf ( "%d trading check(s) failed\n", g_failures ); return 1; }
    printf ( "ri_trading_tests: all trading checks passed\n" );
    return 0;
}

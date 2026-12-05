// ReImagined: unit tests for the living stock market simulation (B5). Run with
// "ri_b5_tests stats" to print a year of market statistics for tuning.

#include <stdio.h>
#include <string.h>
#include <math.h>

#include "reimagined/market/market.h"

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
    m.AddCompany ( "First Test Bank", -1, 80, 10, 6, 0, true, false );
    m.AddCompany ( "ARC", -1, 300, 10, 40, -80, false, true );
    m.MarkSeeded ( 1000 );
}

static bool SameState ( const RiMarket &a, const RiMarket &b )
{
    if ( a.NumCompanies () != b.NumCompanies () ) return false;
    if ( a.Index () != b.Index () || a.LastHour () != b.LastHour () ) return false;
    for ( int i = 0; i < a.NumCompanies (); ++i ) {
        const RiMktCompany *x = a.GetCompany ( i ), *y = b.GetCompany ( i );
        if ( x->name != y->name || x->price != y->price || x->fair != y->fair || x->life != y->life ) return false;
        if ( x->runway != y->runway || x->daily.size () != y->daily.size () || x->standing != y->standing ) return false;
    }
    return true;
}

static void TestYear ( bool print )
{
    RiMarket m;
    Populate ( m, 30, 12345 );
    CHECK ( m.IsSeeded () && m.NumCompanies () == 32 && m.NumTrading () == 32 );

    std::vector<RiMarketEvent> ev;
    int counts [RI_MEV_COUNT] = { 0 };
    int lifeDays [RI_LIFE_COUNT] = { 0 };
    double sumAbsDay = 0;
    int nDay = 0;

    for ( int day = 0; day < 365; ++day ) {
        m.Advance ( m.LastHour () + 24 );
        m.PollEvents ( ev );
        for ( size_t i = 0; i < ev.size (); ++i ) {
            CHECK ( ev [i].type > RI_MEV_NONE && ev [i].type < RI_MEV_COUNT );
            ++counts [ev [i].type];
        }
        for ( int i = 0; i < m.NumCompanies (); ++i ) {
            const RiMktCompany *c = m.GetCompany ( i );
            ++lifeDays [c->life];
            if ( c->IsListed () ) {
                CHECK ( c->price >= 1.0 && c->price < 1e7 && c->price == c->price );
                CHECK ( c->fair >= 1.0 && c->fair == c->fair );
                CHECK ( c->daily.size () <= RI_MKT_DAILY_HISTORY && c->hourly.size () <= RI_MKT_HOURLY_HISTORY );
            }
            if ( c->IsTrading () && c->daily.size () >= 2 ) {
                double a = c->daily [c->daily.size () - 2], b = c->daily.back ();
                if ( a > 0 ) { sumAbsDay += fabs ( b / a - 1.0 ) * 100.0; ++nDay; }
            }
        }
    }

    double avgAbsDay = sumAbsDay / nDay;
    int defunct = 0;
    for ( int i = 0; i < m.NumCompanies (); ++i ) if ( !m.GetCompany ( i )->IsListed () ) ++defunct;

    if ( print ) {
        printf ( "index %.1f  mood %d  regime %d  avg |day move| %.2f%%  defunct %d\n", m.Index (), m.Mood (), m.Regime (), avgAbsDay, defunct );
        static const char *names [RI_MEV_COUNT] = { "none", "hack followup", "big move", "earnings", "rating", "lifestyle", "profit warning",
            "launch", "exec departure", "bid", "bid done", "bid failed", "administration", "rescued", "liquidated", "dividend",
            "sector news", "regime", "wrap", "panic", "probe" };
        for ( int i = 1; i < RI_MEV_COUNT; ++i ) printf ( "  %-16s %d\n", names [i], counts [i] );
        for ( int i = 0; i < RI_LIFE_COUNT; ++i ) printf ( "  days %-20s %d\n", RiMarket::LifestyleName ( i ), lifeDays [i] );
        for ( int i = 0; i < m.NumCompanies (); ++i ) {
            const RiMktCompany *c = m.GetCompany ( i );
            printf ( "  %-26s %-10s %8.1f fair %8.1f run %5.1f %-12s rivals %s | %s\n", c->name.c_str (), RiMarket::SectorName ( c->sector ),
                     c->price, c->fair, c->runway, RiMarket::LifestyleName ( c->life ), c->rivals [0].c_str (), c->rivals [1].c_str () );
        }
    }

    // A believable market: it moves every day, but it is not a casino, and it does
    // not wipe itself out without anybody attacking it.
    CHECK ( avgAbsDay > 0.8 && avgAbsDay < 5.0 );
    CHECK ( m.Index () > 250.0 && m.Index () < 6000.0 );
    CHECK ( defunct <= 3 );
    CHECK ( counts [RI_MEV_MARKET_WRAP] == 365 );
    CHECK ( counts [RI_MEV_EARNINGS] >= 10 * 28 && counts [RI_MEV_EARNINGS] <= 13 * 32 );
    CHECK ( counts [RI_MEV_LIFESTYLE_CHANGE] > 10 );
    CHECK ( counts [RI_MEV_RATING_CHANGE] > 10 );
    CHECK ( counts [RI_MEV_DIVIDEND] > 20 );
    CHECK ( lifeDays [RI_LIFE_STABLE] > lifeDays [RI_LIFE_DISTRESSED] );
    CHECK ( lifeDays [RI_LIFE_EXPANDING] > 0 );

    // The protected company never fails.
    CHECK ( m.Find ( "ARC" ) && m.Find ( "ARC" )->IsTrading () );
}

static void TestDeterminismAndSave ()
{
    RiMarket a, b;
    Populate ( a, 20, 777 );
    Populate ( b, 20, 777 );
    a.Advance ( a.LastHour () + 24 * 40 );
    b.Advance ( b.LastHour () + 24 * 40 );
    CHECK ( SameState ( a, b ) );

    a.ApplyShock ( "Company03 Media", RI_SHOCK_BREACH, 0.5, true, false );
    b.ApplyShock ( "Company03 Media", RI_SHOCK_BREACH, 0.5, true, false );
    a.Advance ( a.LastHour () + 7 );                      // mid-day, follow-up may be pending

    // Save a, load into c, then run a and c on: they must stay identical.
    const char *file = "ri_b5_test.bin";
    FILE *f = fopen ( file, "wb" );
    CHECK ( f != NULL );
    if ( !f ) return;
    a.Save ( f );
    fclose ( f );

    RiMarket c;
    f = fopen ( file, "rb" );
    CHECK ( f && c.Load ( f, 1 ) );
    if ( f ) { CHECK ( fgetc ( f ) == EOF ); fclose ( f ); }
    CHECK ( SameState ( a, c ) );
    CHECK ( c.Notoriety () == a.Notoriety () && c.Notoriety () > 0 );

    a.Advance ( a.LastHour () + 24 * 60 );
    c.Advance ( c.LastHour () + 24 * 60 );
    CHECK ( SameState ( a, c ) );

    // Saving the loaded copy gives the same bytes (what the game's B == C smoke test needs).
    RiMarket d;
    f = fopen ( file, "rb" ); d.Load ( f, 1 ); fclose ( f );
    const char *file2 = "ri_b5_test2.bin";
    f = fopen ( file2, "wb" ); d.Save ( f ); fclose ( f );
    FILE *f1 = fopen ( file, "rb" ), *f2 = fopen ( file2, "rb" );
    bool same = f1 && f2;
    while ( same ) {
        int x = fgetc ( f1 ), y = fgetc ( f2 );
        if ( x != y ) same = false;
        if ( x == EOF || y == EOF ) break;
    }
    if ( f1 ) fclose ( f1 );
    if ( f2 ) fclose ( f2 );
    CHECK ( same );

    // A truncated block is refused, not half-loaded into a broken state.
    f = fopen ( file, "rb" );
    fseek ( f, 0, SEEK_END );
    long size = ftell ( f );
    fclose ( f );
    f = fopen ( file, "rb" );
    FILE *t = fopen ( file2, "wb" );
    for ( long i = 0; i < size / 2; ++i ) fputc ( fgetc ( f ), t );
    fclose ( f ); fclose ( t );
    RiMarket e;
    t = fopen ( file2, "rb" );
    CHECK ( !e.Load ( t, 1 ) );
    fclose ( t );

    remove ( file );
    remove ( file2 );
}

static void TestShocks ()
{
    RiMarket m;
    Populate ( m, 24, 99 );
    m.Advance ( m.LastHour () + 24 * 35 );
    std::vector<RiMarketEvent> ev;
    m.PollEvents ( ev );

    RiMktCompany *victim = m.Find ( "Company05 Trading" );
    CHECK ( victim != NULL );
    if ( !victim ) return;
    victim->runway = 14;
    victim->life = RI_LIFE_STABLE;
    victim->breachTimer = victim->scandalTimer = victim->takeoverTimer = 0;
    victim->daily.assign ( 40, (float) victim->price );                  // a quiet month behind it
    std::string rival = victim->rivals [0];
    CHECK ( !rival.empty () );
    double rivalBefore = m.Find ( rival.c_str () )->price;

    // A noticed break-in: a few percent, and the company turns defensive.
    double before = victim->price;
    m.ApplyShock ( victim->name.c_str (), RI_SHOCK_BREACH, 0.5, true, false );
    CHECK ( victim->price < before && victim->price > before * 0.90 );
    CHECK ( victim->life == RI_LIFE_DEFENSIVE );
    CHECK ( victim->heat > 0 && victim->standing == 0 );            // suspected, not identified
    CHECK ( m.Notoriety () > 0 );
    CHECK ( m.Find ( rival.c_str () )->price > rivalBefore );

    // The follow-up story arrives within a few hours and reports a fall.
    bool gotFollow = false;
    for ( int h = 0; h < 10 && !gotFollow; ++h ) {
        m.Advance ( m.LastHour () + 1 );
        m.PollEvents ( ev );
        for ( size_t i = 0; i < ev.size (); ++i )
            if ( ev [i].type == RI_MEV_HACK_FOLLOWUP && ev [i].company == victim->name ) {
                gotFollow = true;
                CHECK ( ev [i].kind == RI_SHOCK_BREACH && ev [i].value < 0 );
            }
    }
    CHECK ( gotFollow );

    // Being identified costs standing, and with it most of that company's work.
    double hire = m.HiringWeight ( victim );
    m.ApplyShock ( victim->name.c_str (), RI_SHOCK_DATA_STOLEN, 0.5, true, true, rival.c_str () );
    CHECK ( victim->standing <= -30 );
    CHECK ( m.HiringWeight ( victim ) < hire * 0.7 );

    // Destroying its systems again and again ends in administration.
    bool suspended = false;
    for ( int i = 0; i < 6 && !suspended; ++i ) {
        double p = victim->price;
        m.ApplyShock ( victim->name.c_str (), RI_SHOCK_SYSTEM_DESTROYED, 0.6, true, false );
        if ( victim->IsTrading () ) CHECK ( victim->price < p * 0.85 );
        suspended = !victim->IsTrading ();
    }
    CHECK ( suspended && victim->life == RI_LIFE_ADMINISTRATION );
    CHECK ( m.HiringWeight ( victim ) == 0 );

    // Within about a week it is either rescued or liquidated, and stays that way.
    bool resolved = false, liquidated = false;
    for ( int d = 0; d < 9; ++d ) {
        m.Advance ( m.LastHour () + 24 );
        m.PollEvents ( ev );
        for ( size_t i = 0; i < ev.size (); ++i ) {
            if ( ev [i].company != victim->name ) continue;
            if ( ev [i].type == RI_MEV_RESCUED )    resolved = true;
            if ( ev [i].type == RI_MEV_LIQUIDATED ) resolved = liquidated = true;
        }
    }
    CHECK ( resolved );
    if ( liquidated ) {
        CHECK ( victim->life == RI_LIFE_DEFUNCT && victim->price == 0 );
        m.Advance ( m.LastHour () + 24 * 30 );
        CHECK ( victim->life == RI_LIFE_DEFUNCT && victim->price == 0 );
        for ( int i = 0; i < m.NumCompanies (); ++i )
            for ( int r = 0; r < RI_MKT_MAX_RIVALS; ++r )
                CHECK ( m.GetCompany ( i )->rivals [r] != victim->name || !m.GetCompany ( i )->IsListed () );
    }
    else {
        CHECK ( victim->IsTrading () && victim->price >= 1 );
    }

    // Protected and bank companies can be hurt but never liquidated.
    RiMktCompany *arc = m.Find ( "ARC" );
    RiMktCompany *bank = m.Find ( "First Test Bank" );
    for ( int i = 0; i < 12; ++i ) {
        m.ApplyShock ( "ARC", RI_SHOCK_SYSTEM_DESTROYED, 1.0 );
        m.ApplyShock ( "First Test Bank", RI_SHOCK_SYSTEM_DESTROYED, 1.0 );
        m.Advance ( m.LastHour () + 24 * 3 );
    }
    m.Advance ( m.LastHour () + 24 * 10 );
    CHECK ( arc->IsTrading () && arc->price >= 1 );
    CHECK ( bank->IsListed () );

    // An arrested executive means an investigation.
    RiMktCompany *other = m.Find ( "Company08 Systems" );
    if ( other && other->IsTrading () ) {
        m.ApplyShock ( other->name.c_str (), RI_SHOCK_EXEC_ARRESTED, 0.5 );
        CHECK ( other->life == RI_LIFE_INVESTIGATED || !other->IsTrading () );
    }

    // Unknown names and kinds are ignored.
    m.ApplyShock ( "No Such Company", RI_SHOCK_BREACH, 0.5 );
    m.ApplyShock ( "ARC", 999, 0.5 );
    m.ApplyShock ( NULL, RI_SHOCK_BREACH, 0.5 );
}

static void TestContracts ()
{
    RiMarket m;
    Populate ( m, 24, 4242 );
    m.Advance ( m.LastHour () + 24 * 5 );

    RiMktCompany *boom = m.GetCompany ( 0 );
    RiMktCompany *bust = m.GetCompany ( 1 );
    RiMktCompany *dead = m.GetCompany ( 2 );
    boom->life = RI_LIFE_EXPANDING;   boom->runway = 20; boom->size = 20;
    bust->life = RI_LIFE_DISTRESSED;  bust->runway = 2;  bust->size = 20;
    dead->life = RI_LIFE_DEFUNCT;     dead->price = 0;

    CHECK ( m.HiringWeight ( boom ) > 3.0 * m.HiringWeight ( bust ) );
    CHECK ( m.HiringWeight ( dead ) == 0 );

    int nBoom = 0, nBust = 0;
    for ( int i = 0; i < 4000; ++i ) {
        RiMktCompany *c = m.PickEmployer ();
        CHECK ( c != NULL && c != dead );
        if ( c == boom ) ++nBoom;
        if ( c == bust ) ++nBust;
    }
    CHECK ( nBoom > 2 * nBust && nBust > 0 );

    // Needs: only kinds the caller allows, and biased by lifestyle.
    int allowed [11] = { 0, 30, 30, 15, 25, 0, 0, 0, 0, 0, 0 };        // a low-rated agent
    int steal = 0, destroy = 0;
    for ( int i = 0; i < 3000; ++i ) {
        int k = m.ShapeMissionKind ( boom, 1, allowed, 11 );
        CHECK ( k >= 1 && k <= 4 );
        if ( k == 1 ) ++steal;
        if ( k == 2 ) ++destroy;
    }
    CHECK ( steal > 2 * destroy );

    RiMktCompany probe = *bust;
    probe.life = RI_LIFE_INVESTIGATED;
    int change = 0, find = 0;
    for ( int i = 0; i < 3000; ++i ) {
        int k = m.ShapeMissionKind ( &probe, 1, allowed, 11 );
        if ( k == 4 ) ++change;
        if ( k == 3 ) ++find;
    }
    CHECK ( change > 3 * find );

    int none [11] = { 0 };
    CHECK ( m.ShapeMissionKind ( boom, 7, none, 11 ) == 7 );
    CHECK ( m.ShapeMissionKind ( NULL, 7, allowed, 11 ) == 7 );

    // Pay: always inside the band, booming above distressed (unless desperate).
    bool sawDesperate = false, sawCheap = false;
    for ( int i = 0; i < 400; ++i ) {
        RiPayOffer a = m.PriceOffer ( boom, 1 );
        RiPayOffer b = m.PriceOffer ( bust, 2 );
        CHECK ( a.multiplier >= 0.6 && a.multiplier <= 1.8 && b.multiplier >= 0.6 && b.multiplier <= 1.8 );
        CHECK ( a.reason == RI_PAY_EXPANDING );
        if ( b.reason == RI_PAY_DISTRESSED_DESPERATE ) { sawDesperate = true; CHECK ( b.multiplier > 1.1 ); }
        if ( b.reason == RI_PAY_DISTRESSED_CHEAP )     { sawCheap = true;     CHECK ( b.multiplier < a.multiplier ); }
    }
    CHECK ( sawDesperate && sawCheap );

    // Good work is remembered.
    double before = m.PriceOffer ( boom, 1 ).multiplier;
    for ( int i = 0; i < 8; ++i ) m.ContractCompleted ( boom->name.c_str (), true );
    CHECK ( boom->standing > 40 && boom->jobsDone == 8 );
    CHECK ( m.PriceOffer ( boom, 1 ).multiplier > before );

    // Grudges: most aggrieved first.
    m.ApplyShock ( m.GetCompany ( 5 )->name.c_str (), RI_SHOCK_SYSTEM_SHUTDOWN, 0.5, true, true );
    m.ApplyShock ( m.GetCompany ( 6 )->name.c_str (), RI_SHOCK_BREACH, 0.5, true, false );
    std::vector<std::string> grudges;
    m.Grudges ( grudges, 5 );
    CHECK ( grudges.size () >= 1 && grudges [0] == m.GetCompany ( 5 )->name );

    // Panic drags everything down.
    RiMarket p;
    Populate ( p, 20, 31337 );
    p.Advance ( p.LastHour () + 24 * 3 );
    double index = p.Index ();
    for ( int d = 0; d < 5; ++d ) { p.SetPanic ( 0.9 ); p.Advance ( p.LastHour () + 24 ); }
    CHECK ( p.Index () < index * 0.9 );
    CHECK ( p.Mood () < 0 );

    // Sector guesses.
    CHECK ( RiMarket::GuessSector ( "Anything", true ) == RI_SECTOR_FINANCE );
    CHECK ( RiMarket::GuessSector ( "Zeta Biotech", false ) == RI_SECTOR_BIOTECH );
    CHECK ( RiMarket::GuessSector ( "Omni Software", false ) == RI_SECTOR_TECH );
    CHECK ( RiMarket::GuessSector ( "Qwx Zzz", false ) != RI_SECTOR_FINANCE );
}

int main ( int argc, char **argv )
{
    bool stats = argc > 1 && strcmp ( argv [1], "stats" ) == 0;
    TestYear ( stats );
    TestDeterminismAndSave ();
    TestShocks ();
    TestContracts ();

    if ( g_failures ) { printf ( "%d market check(s) failed\n", g_failures ); return 1; }
    printf ( "ri_b5_tests: all market checks passed\n" );
    return 0;
}

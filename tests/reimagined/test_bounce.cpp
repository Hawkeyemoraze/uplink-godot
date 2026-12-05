// ReImagined: unit tests for bounce routing rules (reimagined/bounce/bouncerules.*).

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "reimagined/data/rijson.h"
#include "reimagined/bounce/bouncerules.h"

static int g_failures = 0;
#define CHECK(cond) do { if ( !(cond) ) { ++g_failures; printf ( "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond ); } } while (0)

static bool LoadBase ( RiBounceConfig &c )
{
    std::string text, error;
    if ( !RiReadWholeFile ( RI_CONTENT_DIR "/data/bounce/base.json", text ) ) { printf ( "cannot read data/bounce/base.json\n" ); return false; }
    RiJson root;
    if ( !RiJsonParse ( text, root, error ) ) { printf ( "base.json: %s\n", error.c_str () ); return false; }
    std::vector<std::string> warnings;
    c.Reset ();
    c.Apply ( root, "base.json", warnings );
    for ( size_t i = 0; i < warnings.size (); ++i ) printf ( "warning: %s\n", warnings [i].c_str () );
    return warnings.empty ();
}

static RiBounceFacts Server ( const char *ip, int type, int x, int y, double trace )
{
    RiBounceFacts f;
    f.ip = ip; f.type = type; f.x = x; f.y = y; f.traceSeconds = trace;
    return f;
}

static void TestDataMatchesDefaults ()
{
    RiBounceConfig def, c;
    CHECK ( LoadBase ( c ) );
    CHECK ( c.tierByType == def.tierByType && c.tierDefault == def.tierDefault && c.heavyGuard == def.heavyGuard );
    CHECK ( fabs ( c.botnetTrace - def.botnetTrace ) < 1e-9 && fabs ( c.backdoorTrace - def.backdoorTrace ) < 1e-9 );
    CHECK ( fabs ( c.outageHour [1] - def.outageHour [1] ) < 1e-9 && fabs ( c.patchDaily - def.patchDaily ) < 1e-9 );
    CHECK ( c.rerouteSeconds == def.rerouteSeconds && c.planHopsDefault == def.planHopsDefault );
    CHECK ( c.anonymizers.size () == 3 );
    const RiAnonymizer *vpn = c.FindAnonymizer ( "vpn" );
    CHECK ( vpn && vpn->dailyCost == 400 && vpn->hops == 1 && vpn->rating == 3 );
}

static void TestMerge ()
{
    RiBounceConfig c;
    CHECK ( LoadBase ( c ) );
    RiJson root; std::string err;
    CHECK ( RiJsonParse ( "{ \"tiers\": { \"by_type\": { \"bank\": \"admin\", \"toaster\": \"open\" }, \"overrides\": { \"1.2.3.4\": \"open\" }, \"heavy_guard\": -1 },"
                          "  \"anonymizers\": [ { \"id\": \"vpn\", \"daily_cost\": 999 }, { \"id\": \"new\", \"name\": \"New\", \"hops\": 2 } ] }", root, err ) );
    std::vector<std::string> w;
    c.Apply ( root, "mod.json", w );
    CHECK ( c.tierByType [RI_BOUNCE_CT_BANK] == RI_BOUNCE_TIER_ADMIN );
    CHECK ( c.overrides ["1.2.3.4"] == RI_BOUNCE_TIER_OPEN );
    CHECK ( c.heavyGuard == 10 );
    CHECK ( w.size () == 2 );
    CHECK ( c.anonymizers.size () == 4 );
    CHECK ( c.FindAnonymizer ( "vpn" )->dailyCost == 999 && c.FindAnonymizer ( "vpn" )->name == "Shade VPN" );
    CHECK ( c.FindAnonymizer ( "new" )->hops == 2 );
}

static void TestTiers ()
{
    RiBounceConfig c;
    RiBounceFacts f = Server ( "1.1.1.1", RI_BOUNCE_CT_PUBLICACCESS, 0, 0, 0 );
    CHECK ( RiBounceTier ( c, f ) == RI_BOUNCE_TIER_OPEN );
    f.type = RI_BOUNCE_CT_INTERNAL;
    CHECK ( RiBounceTier ( c, f ) == RI_BOUNCE_TIER_LOGIN );
    f.type = RI_BOUNCE_CT_MAINFRAME;
    CHECK ( RiBounceTier ( c, f ) == RI_BOUNCE_TIER_ADMIN );
    // unknown type: login, or open when the front screen has no login (InterNIC)
    f.type = 0;
    CHECK ( RiBounceTier ( c, f ) == RI_BOUNCE_TIER_LOGIN );
    f.frontLogin = false;
    CHECK ( RiBounceTier ( c, f ) == RI_BOUNCE_TIER_OPEN );
    // a public front end stays open however guarded, even a government one (InterNIC)
    f.guard = 10; f.government = true;
    CHECK ( RiBounceTier ( c, f ) == RI_BOUNCE_TIER_OPEN );
    f.type = RI_BOUNCE_CT_BANK;
    CHECK ( RiBounceTier ( c, f ) == RI_BOUNCE_TIER_OPEN );
    // behind a login, heavy security or a government owner makes it admin
    f.type = 0; f.frontLogin = true; f.government = false;
    CHECK ( RiBounceTier ( c, f ) == RI_BOUNCE_TIER_ADMIN );
    f.guard = 0; f.government = true;
    CHECK ( RiBounceTier ( c, f ) == RI_BOUNCE_TIER_ADMIN );
    f.type = RI_BOUNCE_CT_INTERNAL; f.government = false; f.guard = 9;
    CHECK ( RiBounceTier ( c, f ) == RI_BOUNCE_TIER_LOGIN );
    f.type = 0;
    c.overrides ["1.1.1.1"] = RI_BOUNCE_TIER_OPEN;
    CHECK ( RiBounceTier ( c, f ) == RI_BOUNCE_TIER_OPEN );
}

static void TestCheck ()
{
    RiBounceConfig c;
    RiBounceFacts f = Server ( "2.2.2.2", RI_BOUNCE_CT_INTERNAL, 0, 0, 0 );
    CHECK ( RiBounceCheck ( c, f, true ) == RI_BOUNCE_NEEDLOGIN );
    CHECK ( RiBounceCheck ( c, f, false ) == RI_BOUNCE_OK );
    f.remembered = true;
    CHECK ( RiBounceCheck ( c, f, true ) == RI_BOUNCE_OK );
    f.patched = true;                                       // logins stop counting
    CHECK ( RiBounceCheck ( c, f, true ) == RI_BOUNCE_NEEDLOGIN );
    f.patched = false; f.remembered = false; f.access = 3;  // a user account
    CHECK ( RiBounceCheck ( c, f, true ) == RI_BOUNCE_OK );

    f.type = RI_BOUNCE_CT_MAINFRAME;
    CHECK ( RiBounceCheck ( c, f, true ) == RI_BOUNCE_NEEDADMIN );
    f.access = 1;
    CHECK ( RiBounceCheck ( c, f, true ) == RI_BOUNCE_OK );
    f.access = -1; f.owned = RI_BOUNCE_OWN_BOTNET;
    CHECK ( RiBounceCheck ( c, f, true ) == RI_BOUNCE_OK );
    f.patched = true;                                       // owned nodes don't depend on logins
    CHECK ( RiBounceCheck ( c, f, true ) == RI_BOUNCE_OK );

    f.offline = true;
    CHECK ( RiBounceCheck ( c, f, false ) == RI_BOUNCE_OFFLINE );
    f.offline = false; f.known = false;
    CHECK ( RiBounceCheck ( c, f, false ) == RI_BOUNCE_UNKNOWN );
}

static void TestQuality ()
{
    RiBounceConfig c;
    RiBounceFacts f = Server ( "3.3.3.3", RI_BOUNCE_CT_INTERNAL, 0, 0, 0 );
    CHECK ( RiBounceLogs ( f ) == RI_BOUNCE_LOGS_KEPT );
    f.access = 1;
    CHECK ( RiBounceLogs ( f ) == RI_BOUNCE_LOGS_WIPEABLE );
    f.owned = RI_BOUNCE_OWN_BACKDOOR;
    CHECK ( RiBounceLogs ( f ) == RI_BOUNCE_LOGS_NONE );
    CHECK ( fabs ( RiBounceOwnedTraceMult ( c, RI_BOUNCE_OWN_BACKDOOR ) - 1.5 ) < 1e-9 );
    CHECK ( fabs ( RiBounceOwnedTraceMult ( c, RI_BOUNCE_OWN_NONE ) - 1.0 ) < 1e-9 );
    CHECK ( RiBounceGuardBand ( c, 0 ) == 0 && RiBounceGuardBand ( c, 4 ) == 1 && RiBounceGuardBand ( c, 5 ) == 2 && RiBounceGuardBand ( c, 30 ) == 3 );
}

static void TestLatency ()
{
    RiBounceConfig c;
    CHECK ( fabs ( RiBounceHopLatency ( c, 0, 0, 30, 40 ) - ( 6 + 50 * 0.25 ) ) < 1e-9 );
    std::vector< std::pair<int,int> > pts;
    pts.push_back ( std::make_pair ( 0, 0 ) ); pts.push_back ( std::make_pair ( 0, 100 ) ); pts.push_back ( std::make_pair ( 0, 200 ) );
    CHECK ( fabs ( RiBounceRouteLatency ( c, pts, 30 ) - ( 30 + 2 * ( 6 + 25 ) ) ) < 1e-9 );
    CHECK ( fabs ( RiBounceBandwidthFactor ( c, 0 ) - 1.0 ) < 1e-9 );
    CHECK ( fabs ( RiBounceBandwidthFactor ( c, 600 ) - 0.5 ) < 1e-9 );
    CHECK ( fabs ( RiBounceBandwidthFactor ( c, 5000 ) - 0.35 ) < 1e-9 );
}

static std::vector<RiBounceFacts> World ()
{
    std::vector<RiBounceFacts> w;
    w.push_back ( Server ( "10.0.0.1", RI_BOUNCE_CT_PUBLICACCESS, 100, 0, 10 ) );   // 0 open, logs kept
    w.push_back ( Server ( "10.0.0.2", RI_BOUNCE_CT_INTERNAL, 200, 0, 50 ) );       // 1 needs login: skipped
    RiBounceFacts admin = Server ( "10.0.0.3", RI_BOUNCE_CT_INTERNAL, 300, 0, 40 ); admin.access = 1;
    w.push_back ( admin );                                                         // 2 wipeable
    RiBounceFacts bot = Server ( "10.0.0.4", RI_BOUNCE_CT_INTERNAL, 50, 0, 30 ); bot.owned = RI_BOUNCE_OWN_BOTNET;
    w.push_back ( bot );                                                           // 3 no logs
    w.push_back ( Server ( "10.0.0.5", RI_BOUNCE_CT_BANK, 400, 0, 20 ) );           // 4 open
    RiBounceFacts down = Server ( "10.0.0.6", RI_BOUNCE_CT_BANK, 10, 0, 99 ); down.offline = true;
    w.push_back ( down );                                                          // 5 offline: skipped
    return w;
}

static void TestPlanner ()
{
    RiBounceConfig c;
    std::vector<RiBounceFacts> w = World ();

    RiBouncePlanResult r = RiBouncePlan ( c, w, 0, 0, 500, 0, RI_BOUNCE_PLAN_TRACE, 3, true );
    CHECK ( r.hops.size () == 3 );
    // best three by trace: 2 (40), 3 (30), 4 (20); ordered from the gateway at x=0 towards x=500
    CHECK ( r.hops.size () == 3 && r.hops [0] == 3 && r.hops [1] == 2 && r.hops [2] == 4 );
    CHECK ( fabs ( r.traceSeconds - 90 ) < 1e-9 );
    CHECK ( r.logsBack == 0 );                      // the botnet node breaks the trail
    CHECK ( fabs ( r.latencyMs - ( 4 * 6 + 500 * 0.25 ) ) < 1e-9 );

    // knowledge off: the login server is allowed, the offline one never is
    r = RiBouncePlan ( c, w, 0, 0, 500, 0, RI_BOUNCE_PLAN_TRACE, 10, false );
    CHECK ( r.hops.size () == 5 );
    for ( size_t i = 0; i < r.hops.size (); ++i ) CHECK ( r.hops [i] != 5 );

    // fewest logs: no-log and wipeable first, then kept ones only up to min_hops (3)
    r = RiBouncePlan ( c, w, 0, 0, 500, 0, RI_BOUNCE_PLAN_LOGS, 10, true );
    CHECK ( r.hops.size () == 3 );
    bool has3 = false, has2 = false;
    for ( size_t i = 0; i < r.hops.size (); ++i ) { has3 |= r.hops [i] == 3; has2 |= r.hops [i] == 2; }
    CHECK ( has3 && has2 );

    // no hops allowed / nothing usable
    CHECK ( RiBouncePlan ( c, w, 0, 0, 500, 0, RI_BOUNCE_PLAN_TRACE, 0, true ).hops.empty () );
    std::vector<RiBounceFacts> none;
    CHECK ( RiBouncePlan ( c, none, 0, 0, 500, 0, RI_BOUNCE_PLAN_CHEAP, 6, true ).hops.empty () );

    std::vector<int> logs;
    logs.push_back ( RI_BOUNCE_LOGS_KEPT ); logs.push_back ( RI_BOUNCE_LOGS_WIPEABLE );
    CHECK ( RiBounceLogsBack ( logs ) == 2 );
    logs.push_back ( RI_BOUNCE_LOGS_NONE );
    CHECK ( RiBounceLogsBack ( logs ) == 0 );
}

static void TestOutages ()
{
    RiBounceConfig c;
    CHECK ( fabs ( RiBounceOutageChance ( c, RI_BOUNCE_TIER_LOGIN, RI_BOUNCE_OWN_NONE, false, 1.0 ) - 0.0015 ) < 1e-12 );
    CHECK ( fabs ( RiBounceOutageChance ( c, RI_BOUNCE_TIER_ADMIN, RI_BOUNCE_OWN_NONE, true, 1.0 ) - 0.008 ) < 1e-12 );
    CHECK ( fabs ( RiBounceOutageChance ( c, RI_BOUNCE_TIER_ADMIN, RI_BOUNCE_OWN_BOTNET, false, 2.0 ) - 0.001 ) < 1e-12 );
    CHECK ( RiBounceOutageChance ( c, RI_BOUNCE_TIER_OPEN, RI_BOUNCE_OWN_NONE, false, 0.0 ) == 0.0 );
    for ( int roll = 0; roll < 50; ++roll ) {
        int h = RiBounceOutageHours ( c, roll );
        CHECK ( h >= 1 && h <= 8 );
    }

    // pacing: a 2-hour hack through 6 login-tier hops sees a drop roughly 1 time in 10
    double p = RiBounceOutageChance ( c, RI_BOUNCE_TIER_LOGIN, RI_BOUNCE_OWN_NONE, true, 1.0 );
    double drop = 1.0 - pow ( 1.0 - p, 6 * 2 );
    CHECK ( drop > 0.04 && drop < 0.15 );
}

static void TestState ()
{
    RiBounceState s;
    s.offlineUntil ["1.1.1.1"] = 100;
    s.offlineUntil ["2.2.2.2"] = 50;
    s.SetPatched ( "3.3.3.3", true );
    s.SetPatched ( "3.3.3.3", true );
    s.anonymizer = "vpn"; s.anonPaidDay = 12; s.liveAnon = "vpn"; s.droppedIp = "1.1.1.1"; s.rerouteDeadline = 123456789012ll;
    CHECK ( s.IsOffline ( "1.1.1.1", 60 ) && !s.IsOffline ( "2.2.2.2", 60 ) && !s.IsOffline ( "9.9.9.9", 0 ) );
    CHECK ( s.patched.size () == 1 && s.IsPatched ( "3.3.3.3" ) );

    FILE *f = tmpfile ();
    CHECK ( f != NULL );
    if ( !f ) return;
    s.Save ( f );
    rewind ( f );
    RiBounceState t;
    CHECK ( t.Load ( f, 1 ) );
    fclose ( f );
    CHECK ( t.offlineUntil.size () == 2 && t.offlineUntil ["1.1.1.1"] == 100 );
    CHECK ( t.IsPatched ( "3.3.3.3" ) && t.anonymizer == "vpn" && t.anonPaidDay == 12 );
    CHECK ( t.liveAnon == "vpn" && t.droppedIp == "1.1.1.1" && t.rerouteDeadline == 123456789012ll );

    t.Expire ( 60 );
    CHECK ( t.offlineUntil.size () == 1 );
    t.SetPatched ( "3.3.3.3", false );
    CHECK ( !t.IsPatched ( "3.3.3.3" ) );

    // a truncated block fails cleanly
    f = tmpfile ();
    if ( !f ) return;
    int32_t n = 5; fwrite ( &n, 4, 1, f );
    rewind ( f );
    CHECK ( !t.Load ( f, 1 ) );
    fclose ( f );
}

int main ()
{
    TestDataMatchesDefaults ();
    TestMerge ();
    TestTiers ();
    TestCheck ();
    TestQuality ();
    TestLatency ();
    TestPlanner ();
    TestOutages ();
    TestState ();
    if ( g_failures ) { printf ( "%d failure(s)\n", g_failures ); return 1; }
    printf ( "ri_bounce_tests: all passed\n" );
    return 0;
}

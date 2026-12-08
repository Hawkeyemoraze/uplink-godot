// ReImagined (C8): smoke mode "underground" (tools/ci/smoke-linux.sh ... underground).
//
// Dirty money: receipt heat, the daily drip, a criminal contract counted as dirty, a manual
// tumbler batch that settles, the balance clamp, and the "C8.dirty" block across the real
// save / log out / load round trip. Later PRs add stuffing and the exchange here.

#include <stdio.h>
#include <string.h>
#include <string>

#include "game/game.h"

#include "world/world.h"
#include "world/player.h"
#include "world/computer/databank.h"
#include "world/computer/computer.h"
#include "world/computer/logbank.h"

#include "interface/interface.h"
#include "interface/taskmanager/taskmanager.h"

#include "reimagined/c8/c8_game.h"
#include "reimagined/c8/dirtymoney.h"
#include "reimagined/c8/stuffing.h"
#include "reimagined/c8/exchange.h"
#include "game/data/data.h"
#include "interface/remoteinterface/remoteinterface.h"
#include "world/connection.h"
#include "world/vlocation.h"
#include "world/computer/security.h"
#include "world/computer/securitysystem.h"
#include "reimagined/heat/heat.h"
#include "reimagined/missions/hubs.h"
#include "world/company/companyuplink.h"
#include "world/company/mission.h"
#include "reimagined/smoketest/smoketest.h"

#include "mmgr.h"

std::string RiTumblerSmokeLaunder ( int version, long long amount );     // tumbler.cpp
int RiZeroDayActiveBypasses ();                                         // zeroday.cpp

#define FAILIF(cond, msg) do { if ( cond ) { error = msg; return -1; } } while (0)

static long long s_wantDirty = 0;
static long long s_wantReceived = 0;

static std::string s_lockedIp;

static int Suspicious ( Computer *c )
{
    int n = 0;
    for ( int i = 0; i < c->logbank.logs.Size (); ++i )
        if ( c->logbank.logs.ValidIndex ( i ) && c->logbank.logs.GetData ( i )->SUSPICIOUS == LOG_SUSPICIOUS ) ++n;
    return n;
}

// Credential stuffing: placement, the pool, a success and a failure with its log and lockout.
static int StageStuffing ( std::string &shot, std::string &error )
{
    Player *player = game->GetWorld ()->GetPlayer ();
    DArray <Computer *> *comps = game->GetWorld ()->computers.ConvertToDArray ();
    int placed = 0, wins = 0, fails = 0;
    for ( int i = 0; i < comps->Size () && ( wins == 0 || fails == 0 ); ++i ) {
        if ( !comps->ValidIndex ( i ) ) continue;
        Computer *c = comps->GetData ( i );
        if ( !c || c->TYPE != COMPUTER_TYPE_INTERNALSERVICESMACHINE ) continue;
        if ( RiC8PlaceOn ( c, true ) <= 0 ) continue;
        ++placed;

        // Steal it (unencrypted copy), as File_Copier + Decrypter would.
        Data *d = new Data ();
        d->SetTitle ( (char *) RiUserDbTitle ( c->companyname, SIZE_DATA_TITLE ).c_str () );
        d->SetDetails ( DATATYPE_DATA, 1, 0, 0 );
        if ( !player->gateway.databank.PutData ( d ) ) { delete d; break; }
        RiStuffPool pool = RiC8StuffPool ( c );
        if ( !pool.sameCompanyDb ) { error = "the stolen user DB is not in the pool"; delete comps; return -1; }

        int before = Suspicious ( c );
        bool in = RiC8StuffAttempt ( c, 1 );
        if ( in ) {
            ++wins;
            if ( Suspicious ( c ) != before || RiC8StuffLockedOut ( c->ip ) ) { error = "a successful stuffing left a trace"; delete comps; return -1; }
        }
        else {
            ++fails;
            if ( Suspicious ( c ) != before + 1 || !RiC8StuffLockedOut ( c->ip ) ) { error = "a failed stuffing left no log or lockout"; delete comps; return -1; }
            s_lockedIp = c->ip;
        }
        // Keep memory free for the next one.
        for ( int k = 0; k < player->gateway.databank.GetDataSize (); ++k ) {
            Data *m = player->gateway.databank.GetDataFile ( k );
            if ( m && strcmp ( m->title, d->title ) == 0 ) { player->gateway.databank.RemoveDataFile ( k ); break; }
        }
    }
    delete comps;
    RiSmokeLog ( "underground: user DBs placed %d, stuffing wins %d, fails %d", placed, wins, fails );
    if ( wins == 0 || fails == 0 ) { error = "stuffing never both won and failed"; return -1; }

    Data *d = new Data ();
    d->SetTitle ( (char *) "Cred_Stuffer" );
    d->SetDetails ( DATATYPE_PROGRAM, 2, 0, 0, 1.0f );
    if ( !player->gateway.databank.PutData ( d ) ) { delete d; error = "no room for Cred_Stuffer"; return -1; }
    game->GetInterface ()->GetTaskManager ()->RunSoftware ( (char *) "Cred_Stuffer", 1.0f );
    shot = "credstuffer.bmp";
    return 500;
}

// ---- the Exchange and zero-days ------------------------------------------------------------

static bool s_providerSold = false;
static void SmokeGoods ( std::vector<RiExchangeGood> &out )
{
    if ( s_providerSold ) return;
    RiExchangeGood g;
    g.id = "smoke-1"; g.label = "Smoke test finding"; g.price = 1000;
    out.push_back ( g );
}
static bool SmokeSell ( const std::string &id, int ) { if ( id != "smoke-1" ) return false; s_providerSold = true; return true; }

static void Reconnect ( const char *ip )
{
    Connection *c = game->GetWorld ()->GetPlayer ()->GetConnection ();
    c->Disconnect ();
    c->Reset ();
    if ( ip ) { c->AddVLocation ( (char *) ip ); c->Connect (); }
    game->GetInterface ()->GetRemoteInterface ()->RunNewLocation ();
}

static Computer *s_fwComp = NULL;
static int s_fwIndex = -1;

static int StageExchangeOpen ( std::string &shot, std::string &error )
{
    Computer *host = RiExchangeComputer ();
    FAILIF ( !host, "no computer for the Exchange" );
    RiSmokeLog ( "underground: the Exchange lives on %s", host->name.c_str () );
    Reconnect ( host->ip );                         // the connect hook installs the Exchange
    int index = RiExchangeInstall ();
    FAILIF ( index < 0, "Exchange not installed" );
    FAILIF ( RiExchangeInstall () != index, "Exchange installed twice" );
    game->GetInterface ()->GetRemoteInterface ()->RunScreen ( index, host );
    shot = "exchange.bmp";
    return 500;
}

static int StageExchangeTrade ( std::string &, std::string &error )
{
    Player *player = game->GetWorld ()->GetPlayer ();
    player->ChangeBalance ( 200000, (char *) "Smoke test" );
    std::vector<RiExchangeOffer> offers;
    RiExchangeOffers ( offers );
    int exploit = -1, db = -1;
    for ( size_t i = 0; i < offers.size (); ++i ) {
        if ( offers [i].kind >= 0 && exploit < 0 ) exploit = (int) i;
        if ( offers [i].kind < 0 && db < 0 ) db = (int) i;
    }
    RiSmokeLog ( "underground: %d offers today", (int) offers.size () );
    FAILIF ( exploit < 0 || db < 0, "the Exchange has no exploit or no user DB for sale" );

    long long b0 = player->GetBalance ();
    bool ok = false;
    RiExchangeBuy ( exploit, &ok );
    FAILIF ( !ok || player->GetBalance () != b0 - offers [exploit].ask, "buying an exploit failed" );
    RiExchangeBuy ( exploit, &ok );
    FAILIF ( ok, "the same offer was sold twice" );
    RiExchangeBuy ( db, &ok );
    FAILIF ( !ok, "buying a user DB failed" );

    if ( !RiExchangeAddGoodsProvider ( "SMOKE.goods", SmokeGoods, SmokeSell ) ) RiSmokeLog ( "underground: smoke provider already registered" );
    std::vector<RiExchangeHolding> goods;
    RiExchangeHoldings ( goods );
    int dbGood = -1, provGood = -1;
    for ( size_t i = 0; i < goods.size (); ++i ) {
        if ( goods [i].provider < 0 && goods [i].id == offers [db].title ) dbGood = (int) i;
        if ( goods [i].provider >= 0 && goods [i].id == "smoke-1" ) provGood = (int) i;
        if ( goods [i].provider < 0 && goods [i].id == offers [exploit].title )
            FAILIF ( goods [i].bid >= offers [exploit].ask, "the Exchange pays more than it asks" );
    }
    FAILIF ( dbGood < 0 || provGood < 0, "bought user DB or provider goods missing from 'Your goods'" );

    RiDirtyGetLedger ().autoTumble = false;         // so the sale stays dirty and no fee is taken
    int dirty0 = RiDirtyBalance ();
    long long b1 = player->GetBalance ();
    RiExchangeSell ( goods [dbGood], &ok );
    FAILIF ( !ok || player->GetBalance () != b1 + goods [dbGood].bid, "selling the user DB failed" );
    FAILIF ( RiDirtyBalance () <= dirty0, "the sale was not booked as dirty money" );
    std::string company;
    RiUserDbCompany ( offers [db].title.c_str (), company );
    FAILIF ( RiHeatGet ( RiHeatKey ( RI_HEAT_KIND_CORP, company.c_str () ).c_str () ) <= 0, "the leak gave no corp heat" );
    RiExchangeSell ( goods [provGood], &ok );
    FAILIF ( !ok || !s_providerSold, "provider goods not sold" );
    RiDirtyGetLedger ().autoTumble = true;
    RiSmokeLog ( "underground: bought %s for %d, sold a user DB for %d", offers [exploit].label.c_str (), offers [exploit].ask, goods [dbGood].bid );

    // A firewall zero-day on a real firewall.
    DArray <Computer *> *comps = game->GetWorld ()->computers.ConvertToDArray ();
    for ( int i = 0; i < comps->Size () && !s_fwComp; ++i ) {
        Computer *c = comps->ValidIndex ( i ) ? comps->GetData ( i ) : NULL;
        if ( !c || c->TYPE != COMPUTER_TYPE_INTERNALSERVICESMACHINE ) continue;
        for ( int k = 0; k < c->security.NumSystems (); ++k ) {
            SecuritySystem *ss = c->security.GetSystem ( k );
            if ( ss && ss->TYPE == SECURITY_TYPE_FIREWALL && ss->enabled && !ss->bypassed && ss->level <= 5 ) { s_fwComp = c; s_fwIndex = k; break; }
        }
    }
    delete comps;
    FAILIF ( !s_fwComp, "no firewall to test the zero-day on" );
    Data *d = new Data ();
    d->SetTitle ( (char *) "0day_Firewall" );
    d->SetDetails ( DATATYPE_PROGRAM, 1, 0, 0, 5.0f, SOFTWARETYPE_CRACKERS );
    FAILIF ( !player->gateway.databank.PutData ( d ), "no room for the zero-day" );
    Reconnect ( s_fwComp->ip );
    game->GetInterface ()->GetTaskManager ()->RunSoftware ( (char *) "0day_Firewall", 5.0f );
    return 800;
}

static bool HasProgram ( const char *title, float version )
{
    DataBank &db = game->GetWorld ()->GetPlayer ()->gateway.databank;
    for ( int i = 0; i < db.GetDataSize (); ++i ) {
        Data *d = db.GetDataFile ( i );
        if ( d && strcmp ( d->title, title ) == 0 && d->version == version ) return true;
    }
    return false;
}

static int StageZeroDayCheck ( std::string &, std::string &error )
{
    SecuritySystem *ss = s_fwComp->security.GetSystem ( s_fwIndex );
    bool any = false;
    for ( int k = 0; k < s_fwComp->security.NumSystems (); ++k ) {
        SecuritySystem *s2 = s_fwComp->security.GetSystem ( k );
        if ( s2 && s2->TYPE == SECURITY_TYPE_FIREWALL && s2->bypassed ) any = true;
    }
    FAILIF ( !any || RiZeroDayActiveBypasses () != 1, "the firewall zero-day did not bypass the firewall" );
    FAILIF ( HasProgram ( "0day_Firewall", 5.0f ), "the zero-day was not used up" );
    (void) ss;
    Reconnect ( NULL );
    return 300;
}

static int StageZeroDayEnded ( std::string &, std::string &error )
{
    for ( int k = 0; k < s_fwComp->security.NumSystems (); ++k ) {
        SecuritySystem *s2 = s_fwComp->security.GetSystem ( k );
        FAILIF ( s2 && s2->TYPE == SECURITY_TYPE_FIREWALL && s2->bypassed, "the bypass outlived the connection" );
    }
    FAILIF ( RiZeroDayActiveBypasses () != 0, "bypass list not cleared" );
    RiSmokeLog ( "underground: firewall zero-day used, bypass ended on disconnect" );

    // A black market contract whose description runs past 4 KB (translated or qps-padded text) keeps its hub
    // through a save: HUBS.state used to refuse fingerprints over 4096 bytes and fall back to defaults.
    CompanyUplink *cu = (CompanyUplink *) game->GetWorld ()->GetCompany ( (char *) "Uplink" );
    FAILIF ( !cu, "no Uplink company" );
    std::string longtext ( "Smoke hub contract: " );          // the marker AfterLoad looks for
    while ( longtext.size () < 5000 ) longtext += "a long translated contract description ~~~ ";
    FAILIF ( cu->missions.Size () == 0 || !cu->missions.GetData ( 0 ), "no contract on the Uplink board" );
    Mission *m = cu->missions.GetData ( 0 );
    m->SetDescription ( longtext.c_str () );
    RiMissionSetHub ( m, RI_HUB_BLACK );
    FAILIF ( RiMissionHub ( m ) != RI_HUB_BLACK, "the long contract did not take the black market hub" );
    return 0;
}

static int Stage ( int stage, std::string &shot, std::string &error )
{
    if ( stage == 1 ) return StageStuffing ( shot, error );
    if ( stage == 2 ) return StageExchangeOpen ( shot, error );
    if ( stage == 3 ) return StageExchangeTrade ( shot, error );
    if ( stage == 4 ) return StageZeroDayCheck ( shot, error );
    if ( stage == 5 ) return StageZeroDayEnded ( shot, error );
    if ( stage != 0 ) return 0;
    FAILIF ( !RiC8GameUp (), "no game" );
    Player *player = game->GetWorld ()->GetPlayer ();

    RiHeatSet ( "feds", 0 );
    RiDirtyLedger &l = RiDirtyGetLedger ();
    l = RiDirtyLedger ();

    // Receipt heat: 20,000 -> +5 on Agent.
    player->ChangeBalance ( 100000, (char *) "Smoke test" );
    RiDirtyIncome ( 20000, "smoke" );
    RiSmokeLog ( "underground: dirty %d, feds heat %d", RiDirtyBalance (), RiHeatGet ( "feds" ) );
    FAILIF ( RiDirtyBalance () != 20000, "dirty income not booked" );
    FAILIF ( RiHeatGet ( "feds" ) != 5, "receipt heat is not 5" );

    // Daily drip: 60,000 on the books -> +2.
    RiDirtyIncome ( 40000, "smoke" );
    int before = RiHeatGet ( "feds" );
    RiDirtyDaily ();
    FAILIF ( RiHeatGet ( "feds" ) != before + 2, "daily heat is not +2 for 60,000" );

    // A manual batch through the rules (the tumbler program arrives in the next PR) settles.
    const RiC8Tuning &t = RiC8GetTuning ();
    long long moved = RiTumblerLaunder ( t, l, 2, 10000, RiC8HourNow () - 10, RiC8DayNow () );
    FAILIF ( moved != 10000 || RiDirtyBalance () != 50000, "batch not moved" );
    RiDirtyHourly ();
    FAILIF ( !l.pending.empty () || l.launderedTotal != 10000, "batch did not settle" );

    // Spending: the ledger never exceeds the balance.
    long long balance = player->GetBalance ();
    player->ChangeBalance ( (int) -( balance - 30000 ), (char *) "Smoke test" );
    RiDirtyDaily ();
    FAILIF ( RiDirtyBalance () != 30000, "ledger not clamped to the balance" );

    RiSmokeLog ( "underground: ledger ok (dirty %lld, received %lld, laundered %lld)", (long long) RiDirtyBalance (), l.receivedTotal, l.launderedTotal );

    // The real program: install V2, open its window, launder 10,000 for an 800 fee.
    Data *d = new Data ();
    d->SetTitle ( (char *) "Crypto_Tumbler" );
    d->SetDetails ( DATATYPE_PROGRAM, 1, 0, 0, 2.0f );
    FAILIF ( !player->gateway.databank.PutData ( d ), "no room for the tumbler" );
    TaskManager *tm = game->GetInterface ()->GetTaskManager ();
    tm->RunSoftware ( (char *) "Crypto_Tumbler", 2.0f );
    player->ChangeBalance ( 50000, (char *) "Smoke test" );      // clean money, so the fee does not eat into the dirty part
    long long balance0 = player->GetBalance ();
    std::string line = RiTumblerSmokeLaunder ( 2, 10000 );
    RiSmokeLog ( "underground: tumbler says '%s'", line.c_str () );
    FAILIF ( player->GetBalance () != balance0 - 800, "tumbler fee is not 800" );
    FAILIF ( RiDirtyBalance () != 20000 || l.PendingTotal () != 10000, "tumbler did not move 10,000 into the mix" );

    // Auto mode: the next payment is laundered on arrival, with no receipt heat.
    l.autoTumble = true;
    player->ChangeBalance ( 20000, (char *) "Smoke test" );
    before = RiHeatGet ( "feds" );
    RiDirtyIncome ( 20000, "smoke" );
    FAILIF ( RiHeatGet ( "feds" ) != before, "auto-tumbled payment still raised heat" );
    FAILIF ( RiDirtyBalance () != 20000 || l.PendingTotal () != 30000, "auto mode did not launder" );

    s_wantDirty = RiDirtyBalance ();
    s_wantReceived = l.receivedTotal;
    shot = "tumbler.bmp";
    return 500;
}

static bool AfterLoad ( std::string &error )
{
    const RiDirtyLedger &l = RiDirtyGetLedger ();
    if ( l.dirty < s_wantDirty || l.receivedTotal < s_wantReceived || l.launderedTotal != 10000 || !l.autoTumble || l.PendingTotal () != 30000 ) {
        error = "C8.dirty block not restored";
        return false;
    }
    if ( s_lockedIp.empty () || !RiC8StuffLockedOut ( s_lockedIp.c_str () ) ) { error = "C8.stuff lockout not restored"; return false; }
    CompanyUplink *cu = (CompanyUplink *) game->GetWorld ()->GetCompany ( (char *) "Uplink" );
    bool longblack = false;
    for ( int i = 0; cu && i < cu->missions.Size (); ++i ) {
        Mission *m = cu->missions.GetData ( i );
        if ( m && strncmp ( m->description.c_str (), "Smoke hub contract: ", 20 ) == 0 && RiMissionHub ( m ) == RI_HUB_BLACK ) longblack = true;
    }
    if ( !longblack ) { error = "HUBS.state lost a black market contract with a description over 4 KB"; return false; }
    RiSmokeLog ( "underground: C8.dirty and C8.stuff restored" );
    return true;
}

static const RiSmokeMode kMode = { "underground", Stage, AfterLoad, NULL };
RI_REGISTER_SMOKE_MODE ( kMode );

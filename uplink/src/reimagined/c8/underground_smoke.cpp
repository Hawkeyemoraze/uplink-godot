// ReImagined (C8): smoke mode "underground" (tools/ci/smoke-linux.sh ... underground).
//
// Dirty money: receipt heat, the daily drip, a criminal contract counted as dirty, a manual
// tumbler batch that settles, the balance clamp, and the "C8.dirty" block across the real
// save / log out / load round trip. Later PRs add stuffing and the exchange here.

#include <stdio.h>
#include <string.h>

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
#include "reimagined/heat/heat.h"
#include "reimagined/smoketest/smoketest.h"

#include "mmgr.h"

std::string RiTumblerSmokeLaunder ( int version, long long amount );     // tumbler.cpp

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

static int Stage ( int stage, std::string &shot, std::string &error )
{
    if ( stage == 1 ) return StageStuffing ( shot, error );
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
    if ( l.dirty != s_wantDirty || l.receivedTotal != s_wantReceived || l.launderedTotal != 10000 || !l.autoTumble || l.PendingTotal () != 30000 ) {
        error = "C8.dirty block not restored";
        return false;
    }
    if ( s_lockedIp.empty () || !RiC8StuffLockedOut ( s_lockedIp.c_str () ) ) { error = "C8.stuff lockout not restored"; return false; }
    RiSmokeLog ( "underground: C8.dirty and C8.stuff restored" );
    return true;
}

static const RiSmokeMode kMode = { "underground", Stage, AfterLoad, NULL };
RI_REGISTER_SMOKE_MODE ( kMode );

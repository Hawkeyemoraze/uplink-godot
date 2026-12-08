// ReImagined: smoke mode "cmdloans" for the bank screen commands (cmd_bankscreens.cpp, COMMANDS.md).
// Connects to the bank holding the new agent's account, logs in with that account's number and password
// on the bank's own login screen (remote.menu / remote.login), reads the View account screen
// (bank.account), then on the Loans screen borrows 300c and pays it back (bank.loan) and checks what
// the account and the agent's credit rating record. Forced, not lucky: the bank's security and trace
// are off, a security v2 puzzle after the login is routed around, and the credit rating allows the loan.

#include <stdio.h>
#include <string.h>
#include <string>

#include "game/game.h"
#include "interface/interface.h"
#include "interface/remoteinterface/remoteinterface.h"
#include "world/world.h"
#include "world/player.h"
#include "world/vlocation.h"
#include "world/computer/computer.h"
#include "world/computer/bankaccount.h"
#include "world/computer/securitysystem.h"
#include "world/computer/computerscreen/computerscreen.h"
#include "world/computer/computerscreen/genericscreen.h"
#include "world/computer/computerscreen/menuscreen.h"
#include "world/computer/computerscreen/useridscreen.h"

#include "reimagined/cmd/cmd.h"
#include "reimagined/cmd/events.h"
#include "reimagined/security/puzzlescreen.h"
#include "reimagined/security/securityv2.h"
#include "reimagined/smoketest/smoketest.h"

#include "mmgr.h"

namespace {

#define FAILIF(cond, ...) do { if ( cond ) { char b_ [900]; snprintf ( b_, sizeof ( b_ ), __VA_ARGS__ ); error = b_; return -1; } } while (0)

RiJson Run ( const char *name, const RiJson &args = RiJson::Object () ) { return RiCmdRun ( name, args ); }
std::string Code ( const RiJson &r ) { const RiJson *e = r.Get ( "error" ); return e ? e->GetString ( "code", "" ) : ""; }
std::string W ( const RiJson &r ) { return RiJsonWrite ( r ); }
const RiJson &Res ( const RiJson &r ) { static RiJson none = RiJson::Object (); const RiJson *x = r.Get ( "result" ); return x ? *x : none; }
RiJson Amount ( int n ) { return RiJson::Object ().Set ( "amount", RiJson::Num ( n ) ); }
RiJson Option ( int n ) { return RiJson::Object ().Set ( "option", RiJson::Num ( n ) ); }

// Found on the bank, not assumed: the main menu option that leads to the login, the account menu
// after it and its View account / Loans options.
struct Target { std::string ip, acc; int loginOption, menu, viewOption, loansOption; };
Target s_t;
long long s_cursor = 0;
int s_loan0 = 0, s_balance0 = 0, s_rating0 = 0;

Computer *Bank () { VLocation *vl = game->GetWorld ()->GetVLocation ( s_t.ip.c_str () ); return vl ? vl->GetComputer () : NULL; }
BankAccount *Account () { return BankAccount::GetAccount ( s_t.ip.c_str (), s_t.acc.c_str () ); }

void Open ( Computer *c )
{
    for ( int i = 0; i < c->security.NumSystems (); ++i ) if ( c->security.GetSystem ( i ) ) c->security.GetSystem ( i )->Disable ();
    c->SetTraceSpeed ( -1 );
}

bool FindScreens ( Computer *c )
{
    s_t.loginOption = s_t.menu = s_t.viewOption = s_t.loansOption = -1;
    MenuScreen *main = dynamic_cast<MenuScreen *> ( c->GetComputerScreen ( 0 ) );
    for ( int o = 0; main && o < main->NumOptions () && s_t.loginOption < 0; ++o ) {
        UserIDScreen *uid = dynamic_cast<UserIDScreen *> ( c->GetComputerScreen ( main->GetNextPage ( o ) ) );
        if ( !uid ) continue;
        int next = uid->nextpage;
        // security v2 may have put a puzzle after the login: go straight to what it leads to
        if ( SecurityPuzzleScreen *gate = dynamic_cast<SecurityPuzzleScreen *> ( c->GetComputerScreen ( next ) ) ) { next = gate->nextpage; uid->nextpage = next; }
        MenuScreen *menu = dynamic_cast<MenuScreen *> ( c->GetComputerScreen ( next ) );
        if ( !menu ) continue;
        for ( int k = 0; k < menu->NumOptions (); ++k ) {
            GenericScreen *g = dynamic_cast<GenericScreen *> ( c->GetComputerScreen ( menu->GetNextPage ( k ) ) );
            if ( g && g->SCREEN_TYPE == SCREEN_ACCOUNTSCREEN && s_t.viewOption < 0 ) s_t.viewOption = k;
            if ( g && g->SCREEN_TYPE == SCREEN_LOANSSCREEN && s_t.loansOption < 0 ) s_t.loansOption = k;
        }
        s_t.loginOption = o; s_t.menu = next;
    }
    return s_t.loginOption >= 0 && s_t.viewOption >= 0 && s_t.loansOption >= 0;
}

bool LoanEvent ( int change, RiJson &out )
{
    RiJson ev = RiEventsSince ( s_cursor, 512 );
    const RiJson *list = ev.Get ( "events" );
    for ( size_t i = 0; list && i < list->items.size (); ++i ) {
        const RiJson *d = list->items [i].Get ( "data" );
        if ( list->items [i].GetString ( "type", "" ) == "bank.loan" && d && d->GetInt ( "change", 0 ) == change ) { out = *d; return true; }
    }
    return false;
}

int Smoke_Stage ( int stage, std::string &, std::string &error )
{
    Player *p = RiCmdInSession () ? game->GetWorld ()->GetPlayer () : NULL;
    FAILIF ( !p, "no agent" );
    RemoteInterface *ri = game->GetInterface ()->GetRemoteInterface ();

    if ( stage == 0 ) {
        if ( p->IsConnected () ) Run ( "connection.disconnect" );
        FAILIF ( Code ( Run ( "bank.account" ) ) != "not_connected", "bank.account while idle: %s", W ( Run ( "bank.account" ) ).c_str () );
        FAILIF ( Code ( Run ( "bank.loan", Amount ( 100 ) ) ) != "not_connected", "bank.loan while idle not refused" );
        RiJson acc = Run ( "bank.accounts" );
        const RiJson *items = Res ( acc ).Get ( "items" );
        FAILIF ( !items || items->items.empty (), "the agent has no account: %s", W ( acc ).c_str () );
        s_t.ip = items->items [0].GetString ( "ip", "" );
        s_t.acc = items->items [0].GetString ( "account", "" );
        Computer *c = Bank ();
        FAILIF ( !c || !Account (), "no bank / account at %s %s", s_t.ip.c_str (), s_t.acc.c_str () );
        Open ( c );
        RiSecurityV2Install ( c, false );                       // place its systems now, so FindScreens sees any puzzle
        FAILIF ( !FindScreens ( c ), "the bank %s has no login -> menu with View account and Loans", c->name.c_str () );
        if ( p->rating.creditrating < 10 ) p->rating.SetCreditRating ( 10 );    // room for a 300c loan
        BankAccount *ba = Account ();
        if ( ba->loan < 300 ) ba->loan = 300;                    // something to pay back; the start loan normally is
        if ( ba->balance < 300 ) ba->balance = 300;
        RiJson r = Run ( "connection.connect", RiJson::Object ().Set ( "ip", RiJson::Str ( s_t.ip ) ).Set ( "hops", RiJson::Num ( 0 ) ) );
        FAILIF ( !r.GetBool ( "ok", false ), "connect: %s", W ( r ).c_str () );
        FAILIF ( Code ( Run ( "bank.account" ) ) != "wrong_screen", "bank.account on the main menu not refused" );
        RiJson m = Run ( "remote.menu", Option ( s_t.loginOption ) );
        FAILIF ( !m.GetBool ( "ok", false ), "open the login: %s", W ( m ).c_str () );
        return 500;                                             // the user ID screen builds its boxes
    }
    if ( stage == 1 ) {
        BankAccount *ba = Account ();
        // a bank's login name is the account number (BankComputer::CreateBankAccount's access record)
        RiJson ok = Run ( "remote.login", RiJson::Object ().Set ( "user", RiJson::Str ( s_t.acc ) ).Set ( "password", RiJson::Str ( ba->password.str () ) ) );
        FAILIF ( !ok.GetBool ( "ok", false ) || Res ( ok ).GetInt ( "screen", -1 ) != s_t.menu, "login as %s: %s", s_t.acc.c_str (), W ( ok ).c_str () );
        RiJson v = Run ( "remote.menu", Option ( s_t.viewOption ) );
        FAILIF ( !v.GetBool ( "ok", false ), "View account: %s", W ( v ).c_str () );
        return 300;
    }
    if ( stage == 2 ) {
        BankAccount *ba = Account ();
        RiJson v = Run ( "bank.account" );
        const RiJson &a = Res ( v );
        char accno [16];
        snprintf ( accno, sizeof ( accno ), "%d", ba->accountnumber );
        FAILIF ( !v.GetBool ( "ok", false ) || a.GetString ( "kind", "" ) != "account", "bank.account: %s", W ( v ).c_str () );
        FAILIF ( a.GetString ( "name", "" ) != ba->name.str () || a.GetString ( "account", "" ) != accno || a.GetInt ( "balance", -1 ) != ba->balance
                 || a.GetInt ( "loan", -1 ) != ba->loan || a.GetString ( "rate", "" ).empty (), "the account screen does not show the account (%s, %s, %d, %d): %s",
                 ba->name.c_str (), accno, ba->balance, ba->loan, W ( v ).c_str () );
        const RiJson *st = a.Get ( "statement" );
        int logs = 0;
        for ( int i = 0; i < ba->log.logs.Size (); ++i ) if ( ba->log.logs.ValidIndex ( i ) && ba->log.logs.GetData ( i ) ) ++logs;
        FAILIF ( !st || (int) st->items.size () != logs, "statement has %d rows, the account log %d", st ? (int) st->items.size () : -1, logs );
        FAILIF ( Code ( Run ( "bank.loan", Amount ( 100 ) ) ) != "wrong_screen", "bank.loan on the account screen not refused" );
        RiJson back = Run ( "remote.back" );
        FAILIF ( !back.GetBool ( "ok", false ) || ri->currentscreenindex != s_t.menu, "OK on the account screen: %s", W ( back ).c_str () );
        RiJson l = Run ( "remote.menu", Option ( s_t.loansOption ) );
        FAILIF ( !l.GetBool ( "ok", false ), "Loans: %s", W ( l ).c_str () );
        return 300;
    }
    if ( stage == 3 ) {
        BankAccount *ba = Account ();
        RiJson v = Run ( "bank.account" );
        const RiJson &a = Res ( v );
        int maxLoan = ba->loan + p->rating.creditrating * 100;
        FAILIF ( !v.GetBool ( "ok", false ) || a.GetString ( "kind", "" ) != "loans" || a.GetInt ( "pending", -1 ) != 0 || a.GetInt ( "max_loan", -1 ) != maxLoan
                 || a.GetInt ( "loan", -1 ) != ba->loan, "bank.account on loans (max %d): %s", maxLoan, W ( v ).c_str () );
        FAILIF ( Code ( Run ( "bank.loan", Amount ( 150 ) ) ) != "bad_amount", "a loan of 150 (not a step of 100) not refused" );
        FAILIF ( Code ( Run ( "bank.loan", Amount ( maxLoan - ba->loan + 100 ) ) ) != "over_limit", "a loan over the credit limit not refused" );
        FAILIF ( Code ( Run ( "bank.loan", Amount ( -( ba->loan + 100 ) ) ) ) != "bad_amount", "paying back more than the loan not refused" );
        FAILIF ( Res ( Run ( "bank.account" ) ).GetInt ( "pending", -1 ) != 0, "a refusal left a change pressed" );
        s_loan0 = ba->loan; s_balance0 = ba->balance; s_rating0 = p->rating.creditrating;
        s_cursor = RiEventLastSeq ();
        RiJson b = Run ( "bank.loan", Amount ( 300 ) );
        FAILIF ( !b.GetBool ( "ok", false ) || Res ( b ).GetInt ( "change", 0 ) != 300 || Res ( b ).GetInt ( "screen", -1 ) != s_t.menu, "borrow 300: %s", W ( b ).c_str () );
        FAILIF ( ba->loan != s_loan0 + 300 || ba->balance != s_balance0 + 300, "after borrowing 300 the account holds loan %d balance %d (was %d / %d)",
                 ba->loan, ba->balance, s_loan0, s_balance0 );
        FAILIF ( p->rating.creditrating != s_rating0 - 3, "credit rating %d after the loan, was %d", p->rating.creditrating, s_rating0 );
        RiJson ev;
        FAILIF ( !LoanEvent ( 300, ev ) || ev.GetInt ( "loan", -1 ) != ba->loan, "no bank.loan event for the loan" );
        RiJson l = Run ( "remote.menu", Option ( s_t.loansOption ) );
        FAILIF ( !l.GetBool ( "ok", false ), "Loans again: %s", W ( l ).c_str () );
        return 300;
    }
    if ( stage == 4 ) {
        BankAccount *ba = Account ();
        RiJson v = Run ( "bank.account" );
        FAILIF ( Res ( v ).GetInt ( "loan", -1 ) != s_loan0 + 300, "the loans screen shows loan %d, not %d", Res ( v ).GetInt ( "loan", -1 ), s_loan0 + 300 );
        RiJson r = Run ( "bank.loan", Amount ( -300 ) );
        FAILIF ( !r.GetBool ( "ok", false ) || Res ( r ).GetInt ( "change", 0 ) != -300, "repay 300: %s", W ( r ).c_str () );
        FAILIF ( ba->loan != s_loan0 || ba->balance != s_balance0 || p->rating.creditrating != s_rating0,
                 "after paying back: loan %d balance %d rating %d (was %d / %d / %d)", ba->loan, ba->balance, p->rating.creditrating, s_loan0, s_balance0, s_rating0 );
        RiJson ev;
        FAILIF ( !LoanEvent ( -300, ev ), "no bank.loan event for the repayment" );
        // the account screen shows the booked loan
        Run ( "remote.menu", Option ( s_t.viewOption ) );
        FAILIF ( Res ( Run ( "bank.account" ) ).GetInt ( "loan", -1 ) != ba->loan, "the account screen does not show the loan after paying back" );
        RiSmokeLog ( "cmdloans: %s account %s: borrowed 300 and paid it back (loan %d, balance %d, credit %d)", s_t.ip.c_str (), s_t.acc.c_str (),
                     ba->loan, ba->balance, p->rating.creditrating );
        Run ( "connection.disconnect" );
        return 0;
    }
    return 0;
}

const RiSmokeMode kMode = { "cmdloans", Smoke_Stage, NULL, NULL, 0, NULL };
RI_REGISTER_SMOKE_MODE ( kMode );

}   // namespace

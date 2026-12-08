// ReImagined: a bank's own account screens as commands (docs/reimagined/COMMANDS.md), for the Godot
// Browser's bank panel. The Finance app's bank.accounts / bank.open / bank.transfer (cmd_bank.cpp) work
// on any of the player's accounts; these work on the screen a bank shows after you log in:
//   bank.account   the View account or Loans screen shown: name, account number, balance, loan, rate
//                  as the screen shows them; the loans screen adds max loan and the pending change;
//                  both add the account's statement (what the bank's View Statement screen lists)
//   bank.loan      on the Loans screen: press Increase loan / Decrease loan (100c a press, as clicking
//                  does) until the change is the amount asked for, then OK, which books it (loan,
//                  balance, credit rating) and goes back to the account menu
// Event bank.loan. Smoke mode "cmdloans" (cmd_bankscreens_smoke.cpp).

#include <stdio.h>
#include <stdlib.h>
#include <string>

#include "eclipse.h"

#include "game/game.h"
#include "game/data/data.h"
#include "interface/interface.h"
#include "interface/remoteinterface/remoteinterface.h"
#include "interface/remoteinterface/remoteinterfacescreen.h"
#include "interface/remoteinterface/accountscreen_interface.h"
#include "interface/remoteinterface/loansscreen_interface.h"
#include "world/world.h"
#include "world/player.h"
#include "world/computer/computer.h"
#include "world/computer/bankaccount.h"
#include "world/computer/computerscreen/computerscreen.h"

#include "reimagined/cmd/cmd.h"
#include "reimagined/cmd/events.h"

#include "mmgr.h"

namespace {

std::string Str ( const char *s ) { return s ? s : ""; }

RemoteInterface *Remote ()
{
    return game && game->GetInterface () ? game->GetInterface ()->GetRemoteInterface () : NULL;
}

struct ScreenPeek : RemoteInterface
{
    static RemoteInterfaceScreen *Of ( RemoteInterface *ri ) { return ri ? ri->*( &ScreenPeek::screen ) : NULL; }
};

// The screens keep the account they show (looked up from the login name) protected; read it, never write it.
struct AccountPeek : AccountScreenInterface
{
    static BankAccount *Of ( AccountScreenInterface *s ) { return s->*( &AccountPeek::account ); }
};
struct LoansPeek : LoansScreenInterface
{
    static BankAccount *Of     ( LoansScreenInterface *s ) { return s->*( &LoansPeek::account ); }
    static int          Change ( LoansScreenInterface *s ) { return s->*( &LoansPeek::loanchange ); }
};

struct Shown
{
    int type;
    RemoteInterfaceScreen *ui;
    Computer *comp;
    BankAccount *account;
};

// The account or loans screen shown, with its account.
bool Locate ( Shown &s, RiCmdReply &reply )
{
    s.type = -1; s.ui = NULL; s.comp = NULL; s.account = NULL;
    Player *p = RiCmdInSession () ? game->GetWorld ()->GetPlayer () : NULL;
    if ( !p || !p->IsConnected () ) return reply.Fail ( "not_connected", "not connected to a computer" );
    s.ui = ScreenPeek::Of ( Remote () );
    if ( !s.ui ) return reply.Fail ( "not_ready", "no remote screen is shown" );
    s.type = s.ui->ScreenID ();
    if ( s.type != SCREEN_ACCOUNTSCREEN && s.type != SCREEN_LOANSSCREEN )
        return reply.Fail ( "wrong_screen", "open a bank's View account or Loans screen first (log in to an account)" );
    ComputerScreen *cs = s.ui->GetComputerScreen ();
    s.comp = cs ? cs->GetComputer () : NULL;
    if ( !s.comp ) return reply.Fail ( "not_ready", "the screen has no computer" );
    s.account = s.type == SCREEN_ACCOUNTSCREEN ? AccountPeek::Of ( (AccountScreenInterface *) s.ui ) : LoansPeek::Of ( (LoansScreenInterface *) s.ui );
    // No account behind the login name (admin, a staff login): the account screen draws nothing,
    // the loans screen says "Unknown" and its buttons do nothing.
    if ( !s.account ) return reply.Fail ( "no_account", "the name you logged in with has no account at this bank" );
    if ( !s.ui->IsVisible () ) return reply.Fail ( "not_ready", "the screen is not built yet" );
    return true;
}

std::string Caption ( const char *name )
{
    Button *b = EclGetButton ( (char *) name );
    return b && b->caption ? b->caption : "";
}

bool Click ( const char *name )
{
    Button *b = EclGetButton ( (char *) name );
    if ( !b ) return false;
    b->MouseUp ();
    return true;
}

// The most the loans screen lets the loan grow to (its own rule: loan + credit rating x 100).
int MaxLoan ( BankAccount *a )
{
    Person *owner = a->GetPerson ();
    return owner ? a->loan + owner->rating.creditrating * 100 : a->loan;
}

void View ( const Shown &s, RiJson &out )
{
    const char *pre = s.type == SCREEN_ACCOUNTSCREEN ? "accountscreen_" : "loansscreen_";
    std::string name = Caption ( ( std::string ( pre ) + "accountname" ).c_str () );
    std::string accno = Caption ( ( std::string ( pre ) + "accountnumber" ).c_str () );
    std::string balance = Caption ( ( std::string ( pre ) + "balance" ).c_str () );
    std::string loan = Caption ( ( std::string ( pre ) + "loan" ).c_str () );
    std::string rate = Caption ( ( std::string ( pre ) + "loanrate" ).c_str () );
    RiJson acts = RiJson::Array ();
    out.Set ( "kind", RiJson::Str ( s.type == SCREEN_ACCOUNTSCREEN ? "account" : "loans" ) )
       .Set ( "computer", RiJson::Str ( s.comp->name.str () ) ).Set ( "ip", RiJson::Str ( s.comp->ip.str () ) )
       .Set ( "name", RiJson::Str ( name ) ).Set ( "account", RiJson::Str ( accno ) )
       .Set ( "balance", RiJson::Num ( atoi ( balance.c_str () ) ) ).Set ( "loan", RiJson::Num ( atoi ( loan.c_str () ) ) )
       .Set ( "rate", RiJson::Str ( rate ) );
    if ( s.type == SCREEN_LOANSSCREEN ) {
        // The screen's balance and loan already show the change pressed so far; OK books it.
        out.Set ( "pending", RiJson::Num ( LoansPeek::Change ( (LoansScreenInterface *) s.ui ) ) )
           .Set ( "max_loan", RiJson::Num ( MaxLoan ( s.account ) ) ).Set ( "step", RiJson::Num ( 100 ) )
           .Set ( "max_caption", RiJson::Str ( Caption ( "loansscreen_maxloan" ) ) );
        acts.Push ( RiJson::Str ( "borrow" ) ).Push ( RiJson::Str ( "repay" ) );
    }
    acts.Push ( RiJson::Str ( "ok" ) );
    out.Set ( "actions", acts );
    // The account's statement, newest last, as the bank's View Statement screen lists it.
    RiJson st = RiJson::Array ();
    LogBank &lb = s.account->log;
    for ( int i = 0; i < lb.logs.Size (); ++i ) {
        AccessLog *log = lb.logs.ValidIndex ( i ) ? lb.logs.GetData ( i ) : NULL;
        if ( !log ) continue;
        char *text = log->GetDescription ();
        st.Push ( RiJson::Object ().Set ( "index", RiJson::Num ( i ) ).Set ( "date", RiJson::Str ( Str ( log->date.GetShortString () ) ) )
                  .Set ( "from_ip", RiJson::Str ( log->fromip.str () ) ).Set ( "from_name", RiJson::Str ( log->fromname.str () ) )
                  .Set ( "text", RiJson::Str ( Str ( text ) ) ) );
        delete [] text;
    }
    out.Set ( "statement", st );
}

// ---- bank.account ----

bool Cmd_Account ( const RiJson &, RiCmdReply &reply )
{
    Shown s;
    if ( !Locate ( s, reply ) ) return false;
    View ( s, reply.result );
    return true;
}
RI_REGISTER_COMMAND ( "bank.account", Cmd_Account, "", RI_CMD_NEEDS_GAME,
                      "The bank's View account or Loans screen shown: kind, name, account, balance, loan, rate, statement (loans: pending, max_loan)" );

// ---- bank.loan ----

bool Cmd_Loan ( const RiJson &args, RiCmdReply &reply )
{
    Shown s;
    if ( !Locate ( s, reply ) ) return false;
    if ( s.type != SCREEN_LOANSSCREEN ) return reply.Fail ( "wrong_screen", "open the bank's Loans screen first" );
    LoansScreenInterface *ls = (LoansScreenInterface *) s.ui;
    BankAccount *acc = s.account;
    int amount = args.GetInt ( "amount", 0 );
    if ( amount % 100 != 0 ) return reply.Fail ( "bad_amount", "the loans screen changes a loan in steps of 100c" );
    if ( amount > 0 && acc->loan + amount > MaxLoan ( acc ) ) {
        char b [96];
        snprintf ( b, sizeof ( b ), "your credit allows a loan of at most %dc", MaxLoan ( acc ) );
        return reply.Fail ( "over_limit", b );
    }
    if ( amount < 0 && -amount > acc->loan ) return reply.Fail ( "bad_amount", "that is more than the loan" );
    if ( amount < 0 && -amount > acc->balance ) return reply.Fail ( "no_money", "not enough money in the account to pay that off" );
    if ( !acc->GetPerson () ) return reply.Fail ( "no_account", "the account has no owner" );
    // Press the screen's own buttons until its change is the amount (each press moves it 100c).
    for ( int guard = 0; guard < 100000 && LoansPeek::Change ( ls ) != amount; ++guard ) {
        int before = LoansPeek::Change ( ls );
        Click ( before < amount ? "loansscreen_increaseloan" : "loansscreen_decreaseloan" );
        if ( LoansPeek::Change ( ls ) == before ) break;
    }
    if ( LoansPeek::Change ( ls ) != amount ) return reply.Fail ( "refused", "the loans screen would not move to that amount" );
    int loanBefore = acc->loan, ratingBefore = acc->GetPerson ()->rating.creditrating;
    std::string ip = s.comp->ip.str ();
    char accno [16];
    snprintf ( accno, sizeof ( accno ), "%d", acc->accountnumber );
    Click ( "loansscreen_close" );                              // OK: books the change, back to the account menu
    // The screen is gone now; the account stays.
    Person *owner = acc->GetPerson ();
    reply.result.Set ( "ip", RiJson::Str ( ip ) ).Set ( "account", RiJson::Str ( accno ) ).Set ( "change", RiJson::Num ( acc->loan - loanBefore ) )
                .Set ( "loan", RiJson::Num ( acc->loan ) ).Set ( "balance", RiJson::Num ( acc->balance ) )
                .Set ( "credit_rating", RiJson::Num ( owner ? owner->rating.creditrating : 0 ) )
                .Set ( "credit_change", RiJson::Num ( owner ? owner->rating.creditrating - ratingBefore : 0 ) )
                .Set ( "max_loan", RiJson::Num ( MaxLoan ( acc ) ) );
    RemoteInterface *ri = Remote ();
    RemoteInterfaceScreen *now = ScreenPeek::Of ( ri );
    reply.result.Set ( "screen", RiJson::Num ( ri ? ri->currentscreenindex : -1 ) ).Set ( "type", RiJson::Num ( now ? now->ScreenID () : -1 ) );
    if ( acc->loan != loanBefore )
        RiEventEmit ( "bank.loan", RiJson::Object ().Set ( "ip", RiJson::Str ( ip ) ).Set ( "account", RiJson::Str ( accno ) )
                      .Set ( "change", RiJson::Num ( acc->loan - loanBefore ) ).Set ( "loan", RiJson::Num ( acc->loan ) ).Set ( "balance", RiJson::Num ( acc->balance ) ) );
    return true;
}
RI_REGISTER_COMMAND ( "bank.loan", Cmd_Loan, "amount:int", RI_CMD_NEEDS_GAME | RI_CMD_ACTION,
                      "On a bank's Loans screen: press Increase / Decrease loan to change the loan by amount (+ borrow, - repay, steps of 100; 0 = just OK), then OK" );

}   // namespace

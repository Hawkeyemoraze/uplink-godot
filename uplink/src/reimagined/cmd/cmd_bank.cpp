// ReImagined: bank commands for the sim/UI command layer (docs/reimagined/COMMANDS.md), for the
// Godot Finance app. The same rules as the bank's own screens (ScriptLibrary 10 and 11):
//   bank.accounts                         the player's accounts: ip, bank, account, name, balance, loan
//   bank.open {name, password}            open an account at the bank the player is connected to
//   bank.transfer {from_ip, from_account, to_ip, to_account, amount}
//                                         move money out of one of the player's own accounts; the
//                                         player must be connected to the source bank, as on its
//                                         transfer screen. Goes through BankAccount::TransferMoney, so
//                                         the logs, the robbery check and the C6 "Moving money" contract
//                                         all see it.
// Events: bank.opened {ip, account}, bank.transfer {from_ip, from_account, to_ip, to_account, amount}.
// Smoke mode "bankcmds".

#include <stdio.h>
#include <string.h>
#include <string>

#include "app/serialise.h"
#include "game/game.h"
#include "world/world.h"
#include "world/person.h"
#include "world/player.h"
#include "world/connection.h"
#include "world/vlocation.h"
#include "world/computer/computer.h"
#include "world/computer/bankcomputer.h"
#include "world/computer/bankaccount.h"

#include "reimagined/cmd/cmd.h"
#include "reimagined/cmd/events.h"
#include "reimagined/smoketest/smoketest.h"

#include "mmgr.h"

namespace {

Player *ThePlayer ()
{
    if ( !RiCmdInSession () || !game || !game->GetWorld () ) return NULL;
    BTree <Person *> *node = game->GetWorld ()->people.LookupTree ( "PLAYER" );
    return node && node->data ? (Player *) node->data : NULL;
}

Computer *ComputerAt ( const char *ip )
{
    VLocation *vl = ip && *ip ? game->GetWorld ()->GetVLocation ( ip ) : NULL;
    return vl ? vl->GetComputer () : NULL;
}

// The bank the player is connected to, or NULL.
BankComputer *ConnectedBank ( Player *p )
{
    if ( !p->IsConnected () ) return NULL;
    Computer *comp = ComputerAt ( p->remotehost.c_str () );
    return comp && comp->GetOBJECTID () == OID_BANKCOMPUTER ? (BankComputer *) comp : NULL;
}

bool SplitAccount ( const char *entry, std::string &ip, std::string &acc )
{
    char a [64], b [32];
    if ( !entry || sscanf ( entry, "%63s %31s", a, b ) != 2 ) return false;
    ip = a; acc = b;
    return true;
}

bool Cmd_Accounts ( const RiJson &, RiCmdReply &reply )
{
    Player *p = ThePlayer ();
    if ( !p ) return reply.Fail ( "no_game", "No agent is logged in." );
    RiJson items = RiJson::Array ();
    int total = 0;
    for ( int i = 0; i < p->accounts.Size (); ++i ) {
        std::string ip, acc;
        if ( !SplitAccount ( p->accounts.GetData ( i ), ip, acc ) ) continue;
        BankAccount *ba = BankAccount::GetAccount ( ip.c_str (), acc.c_str () );
        if ( !ba ) continue;
        Computer *bank = ComputerAt ( ip.c_str () );
        total += ba->balance;
        items.Push ( RiJson::Object ().Set ( "ip", RiJson::Str ( ip ) ).Set ( "account", RiJson::Str ( acc ) )
                     .Set ( "bank", RiJson::Str ( bank ? bank->name.str () : ip ) ).Set ( "name", RiJson::Str ( ba->name.str () ) )
                     .Set ( "balance", RiJson::Num ( ba->balance ) ).Set ( "loan", RiJson::Num ( ba->loan ) ) );
    }
    BankComputer *here = ConnectedBank ( p );
    reply.result.Set ( "items", items ).Set ( "total", RiJson::Num ( total ) )
         .Set ( "connected_bank", RiJson::Str ( here ? here->ip : "" ) );
    return true;
}

bool Cmd_Open ( const RiJson &args, RiCmdReply &reply )
{
    Player *p = ThePlayer ();
    if ( !p ) return reply.Fail ( "no_game", "No agent is logged in." );
    BankComputer *bank = ConnectedBank ( p );
    if ( !bank ) return reply.Fail ( "not_connected", "Connect to a bank first." );
    std::string name = args.GetString ( "name", "" ), password = args.GetString ( "password", "" );
    if ( name.empty () ) return reply.Fail ( "bad_args", "You must enter a username." );
    if ( password.empty () ) return reply.Fail ( "bad_args", "You must enter a password." );
    if ( name.size () > 32 ) name.resize ( 32 );
    if ( password.size () > 32 ) password.resize ( 32 );
    DArray <BankAccount *> *all = bank->accounts.ConvertToDArray ();
    bool taken = false;
    for ( int i = 0; i < all->Size () && !taken; ++i )
        if ( all->ValidIndex ( i ) && all->GetData ( i ) && all->GetData ( i )->name == name ) taken = true;
    delete all;
    if ( taken ) return reply.Fail ( "name_taken", "You must enter a unique username." );
    std::string nameBuf = name, passBuf = password;
    int accno = p->CreateNewAccount ( bank->ip, &nameBuf [0], &passBuf [0], 0, 0 );
    p->GiveLink ( bank->ip );
    char acc [16];
    snprintf ( acc, sizeof ( acc ), "%d", accno );
    reply.result.Set ( "ip", RiJson::Str ( bank->ip ) ).Set ( "account", RiJson::Str ( acc ) ).Set ( "bank", RiJson::Str ( bank->name.str () ) );
    RiEventEmit ( "bank.opened", RiJson::Object ().Set ( "ip", RiJson::Str ( bank->ip ) ).Set ( "account", RiJson::Str ( acc ) ) );
    return true;
}

bool Cmd_Transfer ( const RiJson &args, RiCmdReply &reply )
{
    Player *p = ThePlayer ();
    if ( !p ) return reply.Fail ( "no_game", "No agent is logged in." );
    std::string fromIp = args.GetString ( "from_ip", "" ), fromAcc = args.GetString ( "from_account", "" );
    std::string toIp = args.GetString ( "to_ip", "" ), toAcc = args.GetString ( "to_account", "" );
    int amount = args.GetInt ( "amount", 0 );
    if ( amount <= 0 ) return reply.Fail ( "bad_amount", "Enter an amount above zero." );
    if ( fromAcc.size () > 15 || toAcc.size () > 15 ) return reply.Fail ( "no_account", "No such account." );
    std::string fromBuf = fromAcc, toBuf = toAcc;
    if ( !p->IsPlayerAccount ( fromIp.c_str (), &fromBuf [0] ) ) return reply.Fail ( "not_yours", "That account is not yours." );
    BankComputer *bank = ConnectedBank ( p );
    if ( !bank || fromIp != bank->ip ) return reply.Fail ( "not_connected", "Connect to the bank that holds the account first." );
    BankAccount *src = BankAccount::GetAccount ( fromIp.c_str (), fromAcc.c_str () );
    BankAccount *dst = BankAccount::GetAccount ( toIp.c_str (), toAcc.c_str () );
    if ( !src || !dst ) return reply.Fail ( "no_account", "No such account." );
    if ( src == dst ) return reply.Fail ( "same_account", "Pick a different target account." );
    if ( src->balance < amount ) return reply.Fail ( "no_money", "Not enough money in that account." );
    if ( !BankAccount::TransferMoney ( fromIp.c_str (), &fromBuf [0], toIp.c_str (), &toBuf [0], amount, p ) )
        return reply.Fail ( "failed", "The bank refused the transfer." );
    reply.result.Set ( "balance", RiJson::Num ( src->balance ) ).Set ( "amount", RiJson::Num ( amount ) );
    RiEventEmit ( "bank.transfer", RiJson::Object ().Set ( "from_ip", RiJson::Str ( fromIp ) ).Set ( "from_account", RiJson::Str ( fromAcc ) )
                  .Set ( "to_ip", RiJson::Str ( toIp ) ).Set ( "to_account", RiJson::Str ( toAcc ) ).Set ( "amount", RiJson::Num ( amount ) ) );
    return true;
}

RI_REGISTER_COMMAND ( "bank.accounts", Cmd_Accounts, "", RI_CMD_NEEDS_GAME, "The player's bank accounts (ip, bank, account, name, balance, loan) and the bank connected to" );
RI_REGISTER_COMMAND ( "bank.open", Cmd_Open, "name:string,password:string", RI_CMD_NEEDS_GAME | RI_CMD_ACTION,
                      "Open an account at the bank the player is connected to" );
RI_REGISTER_COMMAND ( "bank.transfer", Cmd_Transfer, "from_ip:string,from_account:string,to_ip:string,to_account:string,amount:int", RI_CMD_NEEDS_GAME | RI_CMD_ACTION,
                      "Move money from one of the player's accounts (connected to its bank) to any account" );

// ---- smoke mode "bankcmds" ----

#define FAILIF(cond, ...) do { if ( cond ) { char b_ [900]; snprintf ( b_, sizeof ( b_ ), __VA_ARGS__ ); error = b_; return -1; } } while (0)

std::string Code ( const RiJson &r ) { const RiJson *e = r.Get ( "error" ); return e ? e->GetString ( "code", "" ) : std::string (); }

int Smoke_Stage ( int stage, std::string &, std::string &error )
{
    Player *p = ThePlayer ();
    FAILIF ( !p, "no agent" );
    if ( stage != 0 ) return 0;

    RiJson acc = RiCmdRun ( "bank.accounts", RiJson::Object () );
    FAILIF ( !acc.GetBool ( "ok", false ), "bank.accounts: %s", RiJsonWrite ( acc ).c_str () );
    const RiJson *items = acc.Get ( "result" )->Get ( "items" );
    FAILIF ( !items || items->items.empty (), "the new agent has no account: %s", RiJsonWrite ( acc ).c_str () );
    std::string ip = items->items [0].GetString ( "ip", "" ), from = items->items [0].GetString ( "account", "" );
    int before = items->items [0].GetInt ( "balance", -1 );
    FAILIF ( before != p->GetBalance () || acc.Get ( "result" )->GetInt ( "total", -1 ) != p->GetBalance (),
             "balances do not match the agent's (%d): %s", p->GetBalance (), RiJsonWrite ( acc ).c_str () );
    FAILIF ( items->items [0].GetString ( "bank", "" ).empty (), "the bank has no name" );

    // not connected: both actions refuse
    if ( p->IsConnected () ) RiCmdRun ( "connection.disconnect", RiJson::Object () );
    RiJson args = RiJson::Object ().Set ( "name", RiJson::Str ( "Smoke savings" ) ).Set ( "password", RiJson::Str ( "smoke" ) );
    RiJson early = RiCmdRun ( "bank.open", args );
    FAILIF ( Code ( early ) != "not_connected", "bank.open worked without a connection: %s", RiJsonWrite ( early ).c_str () );

    RiJson conn = RiCmdRun ( "connection.connect", RiJson::Object ().Set ( "ip", RiJson::Str ( ip ) ).Set ( "hops", RiJson::Num ( 0 ) ) );
    FAILIF ( !conn.GetBool ( "ok", false ), "connection.connect to the bank: %s", RiJsonWrite ( conn ).c_str () );
    RiJson opened = RiCmdRun ( "bank.open", args );
    FAILIF ( !opened.GetBool ( "ok", false ), "bank.open: %s", RiJsonWrite ( opened ).c_str () );
    std::string to = opened.Get ( "result" )->GetString ( "account", "" );
    FAILIF ( Code ( RiCmdRun ( "bank.open", args ) ) != "name_taken", "a second account with the same name was opened" );

    RiJson t = RiJson::Object ().Set ( "from_ip", RiJson::Str ( ip ) ).Set ( "from_account", RiJson::Str ( from ) )
                                .Set ( "to_ip", RiJson::Str ( ip ) ).Set ( "to_account", RiJson::Str ( to ) ).Set ( "amount", RiJson::Num ( 100 ) );
    RiJson sent = RiCmdRun ( "bank.transfer", t );
    FAILIF ( !sent.GetBool ( "ok", false ), "bank.transfer: %s", RiJsonWrite ( sent ).c_str () );
    BankAccount *src = BankAccount::GetAccount ( ip.c_str (), from.c_str () ), *dst = BankAccount::GetAccount ( ip.c_str (), to.c_str () );
    FAILIF ( !src || !dst || src->balance != before - 100 || dst->balance != 100, "balances after the transfer: %d / %d",
             src ? src->balance : -1, dst ? dst->balance : -1 );
    FAILIF ( src->log.logs.Size () < 1 || dst->log.logs.Size () < 1, "the transfer was not logged on both accounts" );

    // refusals
    t.Set ( "amount", RiJson::Num ( before * 10 + 1000 ) );
    FAILIF ( Code ( RiCmdRun ( "bank.transfer", t ) ) != "no_money", "an overdraft was allowed" );
    t.Set ( "amount", RiJson::Num ( 0 ) );
    FAILIF ( Code ( RiCmdRun ( "bank.transfer", t ) ) != "bad_amount", "a zero transfer was allowed" );
    RiJson other = t; other.Set ( "amount", RiJson::Num ( 10 ) ).Set ( "from_account", RiJson::Str ( "999999" ) );
    FAILIF ( Code ( RiCmdRun ( "bank.transfer", other ) ) != "not_yours", "a transfer from someone else's account was allowed" );
    RiJson nowhere = t; nowhere.Set ( "amount", RiJson::Num ( 10 ) ).Set ( "to_account", RiJson::Str ( "999999" ) );
    FAILIF ( Code ( RiCmdRun ( "bank.transfer", nowhere ) ) != "no_account", "a transfer to a missing account was allowed" );
    RiCmdRun ( "connection.disconnect", RiJson::Object () );
    t.Set ( "amount", RiJson::Num ( 10 ) );
    FAILIF ( Code ( RiCmdRun ( "bank.transfer", t ) ) != "not_connected", "a transfer worked without a connection to the bank" );

    RiJson again = RiCmdRun ( "bank.accounts", RiJson::Object () );
    FAILIF ( again.Get ( "result" )->Get ( "items" )->items.size () != items->items.size () + 1, "the new account is not listed" );
    RiSmokeLog ( "bankcmds: %d accounts, transfer of 100 from %s to %s at %s", (int) again.Get ( "result" )->Get ( "items" )->items.size (),
                 from.c_str (), to.c_str (), ip.c_str () );
    return 0;
}

const RiSmokeMode kMode = { "bankcmds", Smoke_Stage, NULL, NULL, 0, NULL };
RI_REGISTER_SMOKE_MODE ( kMode );

}   // namespace

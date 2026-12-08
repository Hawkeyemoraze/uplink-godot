// ReImagined: smoke mode "cmdrecords" for the record commands (cmd_records.cpp, docs/reimagined/COMMANDS.md).
// For each of the academic, social security and criminal databases: connect, go to its search dialog with
// admin rights and security off (forced: the test is the commands, not getting in), search for the first
// person on it, wait for record.found, then change the record through the screen and check the record bank.
// On the criminal database also the generic records screen: records.list, record.goto, record.set.

#include <stdio.h>
#include <string.h>
#include <string>

#include "game/game.h"
#include "interface/interface.h"
#include "interface/remoteinterface/remoteinterface.h"
#include "world/world.h"
#include "world/player.h"
#include "world/computer/computer.h"
#include "world/computer/recordbank.h"
#include "world/computer/securitysystem.h"
#include "world/computer/computerscreen/computerscreen.h"
#include "world/computer/computerscreen/dialogscreen.h"
#include "world/computer/computerscreen/genericscreen.h"

#include "reimagined/cmd/cmd.h"
#include "reimagined/cmd/events.h"
#include "reimagined/smoketest/smoketest.h"

#include "mmgr.h"

namespace {

#define FAILIF(cond, ...) do { if ( cond ) { char b_ [900]; snprintf ( b_, sizeof ( b_ ), __VA_ARGS__ ); error = std::string ( kDb [s_db].name ) + ": " + b_; return -1; } } while (0)

struct Db { const char *name; int script; const char *kind; };
const Db kDb [] = {
    { "International Academic Database",        16, "academic" },
    { "International Social Security Database", 17, "socsec" },
    { "Global Criminal Database",               15, "criminal" },
};
const int kDbs = (int) ( sizeof ( kDb ) / sizeof ( kDb [0] ) );

int s_db = 0, s_phase = 0, s_wait = 0, s_index = -1;
long long s_cursor = 0;
std::string s_name;

RiJson Run ( const char *name, const RiJson &args = RiJson::Object () ) { return RiCmdRun ( name, args ); }
std::string Code ( const RiJson &r ) { const RiJson *e = r.Get ( "error" ); return e ? e->GetString ( "code", "" ) : ""; }
std::string W ( const RiJson &r ) { return RiJsonWrite ( r ); }
const RiJson &Res ( const RiJson &r ) { static RiJson none = RiJson::Object (); const RiJson *x = r.Get ( "result" ); return x ? *x : none; }

Computer *Comp () { return game->GetWorld ()->GetComputer ( kDb [s_db].name ); }

void Open ( Computer *c )
{
    for ( int i = 0; i < c->security.NumSystems (); ++i ) if ( c->security.GetSystem ( i ) ) c->security.GetSystem ( i )->Disable ();
    c->SetTraceSpeed ( -1 );
}

// The screen index of the database's dialog running 'script', or of its generic records screen (script -1).
int ScreenWith ( Computer *c, int script )
{
    for ( int i = 0; i < c->screens.Size (); ++i ) {
        ComputerScreen *cs = c->GetComputerScreen ( i );
        if ( !cs ) continue;
        if ( script < 0 ) {
            GenericScreen *g = dynamic_cast<GenericScreen *> ( cs );
            if ( g && g->SCREEN_TYPE == SCREEN_RECORDSCREEN ) return i;
            continue;
        }
        DialogScreen *d = dynamic_cast<DialogScreen *> ( cs );
        for ( int w = 0; d && w < d->widgets.Size (); ++w )
            if ( d->widgets.ValidIndex ( w ) && d->widgets.GetData ( w )->WIDGETTYPE == WIDGET_SCRIPTBUTTON && d->widgets.GetData ( w )->data1 == script ) return i;
    }
    return -1;
}

void GoTo ( Computer *c, int screen )
{
    RemoteInterface *ri = game->GetInterface ()->GetRemoteInterface ();
    ri->security_level = 1;                                     // admin: the screens show their edit buttons
    ri->RunScreen ( screen, c );
}

bool FoundEvent ( RiJson &out )
{
    RiJson ev = RiEventsSince ( s_cursor, 512 );
    const RiJson *list = ev.Get ( "events" );
    for ( size_t i = 0; list && i < list->items.size (); ++i )
        if ( list->items [i].GetString ( "type", "" ) == "record.found" && list->items [i].Get ( "data" ) ) { out = *list->items [i].Get ( "data" ); return true; }
    return false;
}

std::string Field ( Computer *c, int index, const char *field )
{
    Record *r = c->recordbank.GetRecord ( index );
    const char *v = r ? r->GetField ( field ) : NULL;
    return v ? v : "";
}

int Smoke_Stage ( int, std::string &, std::string &error )
{
    Player *p = RiCmdInSession () ? game->GetWorld ()->GetPlayer () : NULL;
    FAILIF ( !p, "no agent" );
    Computer *c = Comp ();
    FAILIF ( !c, "no such computer" );

    switch ( s_phase ) {
    case 0: {                                                   // connect, open the search dialog, search
        if ( p->IsConnected () ) Run ( "connection.disconnect" );
        if ( s_db == 0 ) FAILIF ( Code ( Run ( "record.view" ) ) != "not_connected", "record.view while idle: %s", Code ( Run ( "record.view" ) ).c_str () );
        Open ( c );
        p->GiveLink ( c->ip );
        RiJson r = Run ( "connection.connect", RiJson::Object ().Set ( "ip", RiJson::Str ( c->ip.str () ) ).Set ( "hops", RiJson::Num ( 0 ) ) );
        FAILIF ( !r.GetBool ( "ok", false ), "connect: %s", W ( r ).c_str () );
        int dialog = ScreenWith ( c, kDb [s_db].script );
        FAILIF ( dialog < 0, "no search dialog (script %d)", kDb [s_db].script );
        GoTo ( c, dialog );
        FAILIF ( Code ( Run ( "record.view" ) ) != "wrong_screen", "record.view on the dialog not refused" );
        FAILIF ( Code ( Run ( "record.search" ) ) != "bad_args", "record.search without a name not refused" );
        // a few records in, so the screen's search has records to pass first (it shows one each 100 ms)
        s_index = c->recordbank.FindNextRecordIndexNameNotSystemAccount ();
        FAILIF ( s_index < 0, "no person on the database" );
        for ( int k = 0; k < 3; ++k ) { int next = c->recordbank.FindNextRecordIndexNameNotSystemAccount ( s_index ); if ( next >= 0 ) s_index = next; }
        s_name = Field ( c, s_index, RECORDBANK_NAME );
        s_cursor = RiEventLastSeq ();
        RiJson sr = Run ( "record.search", RiJson::Object ().Set ( "name", RiJson::Str ( s_name ) ) );
        FAILIF ( !sr.GetBool ( "ok", false ) || Res ( sr ).GetString ( "kind", "" ) != kDb [s_db].kind, "record.search %s: %s", s_name.c_str (), W ( sr ).c_str () );
        s_wait = 0;
        s_phase = 1;
        return 300;
    }
    case 1: {                                                   // the search ends on the person
        RiJson found;
        if ( !FoundEvent ( found ) ) { FAILIF ( ++s_wait > 100, "no record.found in 30 s" ); return 300; }
        FAILIF ( !found.GetBool ( "found", false ) || found.GetString ( "name", "" ) != s_name || found.GetInt ( "index", -1 ) != s_index,
                 "record.found for %s: %s", s_name.c_str (), W ( found ).c_str () );
        RiJson v = Run ( "record.view" );
        FAILIF ( !v.GetBool ( "ok", false ) || Res ( v ).GetBool ( "searching", true ) || Res ( v ).GetString ( "name", "" ) != s_name, "record.view: %s", W ( v ).c_str () );
        if ( s_db == 2 ) {                                      // criminal: add, check, clear
            FAILIF ( Code ( Run ( "record.set", RiJson::Object ().Set ( "fields", RiJson::Object ().Set ( "Convictions", RiJson::Str ( "x" ) ) ) ) ) != "wrong_screen", "record.set on a criminal record not refused" );
            FAILIF ( Code ( Run ( "record.criminal", RiJson::Object ().Set ( "action", RiJson::Str ( "add" ) ) ) ) != "bad_args", "add without a conviction not refused" );
            // a running proxy server refuses changes with an Error box: blocked, record unchanged
            std::string before = Field ( c, s_index, "Convictions" );
            bool proxy = false;
            for ( int i = 0; i < c->security.NumSystems (); ++i ) {
                SecuritySystem *ss = c->security.GetSystem ( i );
                if ( ss && ss->TYPE == SECURITY_TYPE_PROXY ) { ss->Enable (); ss->bypassed = false; proxy = true; }
            }
            if ( proxy ) {
                RiJson b = Run ( "record.criminal", RiJson::Object ().Set ( "action", RiJson::Str ( "add" ) ).Set ( "conviction", RiJson::Str ( "RI smoke blocked" ) ) );
                FAILIF ( Code ( b ) != "blocked", "add with the proxy running: %s", W ( b ).c_str () );
                FAILIF ( Field ( c, s_index, "Convictions" ) != before, "the proxy did not keep the record unchanged" );
            }
            Open ( c );                                         // security re-arms on the computer's update: off again right before each change
            RiJson a = Run ( "record.criminal", RiJson::Object ().Set ( "action", RiJson::Str ( "add" ) ).Set ( "conviction", RiJson::Str ( "RI smoke conviction" ) ) );
            FAILIF ( !a.GetBool ( "ok", false ), "add: %s", W ( a ).c_str () );
            FAILIF ( Field ( c, s_index, "Convictions" ).find ( "RI smoke conviction" ) == std::string::npos, "the record does not hold the conviction: %s (add said %s)", Field ( c, s_index, "Convictions" ).c_str (), W ( a ).c_str () );
            Open ( c );
            RiJson cl = Run ( "record.criminal", RiJson::Object ().Set ( "action", RiJson::Str ( "clear" ) ) );
            FAILIF ( !cl.GetBool ( "ok", false ) || Field ( c, s_index, "Convictions" ) != "None", "clear: %s, record %s", W ( cl ).c_str (), Field ( c, s_index, "Convictions" ).c_str () );
            // the generic records screen of the same database
            int rs = ScreenWith ( c, -1 );
            FAILIF ( rs < 0, "no records screen" );
            GoTo ( c, rs );
            RiJson list = Run ( "records.list", RiJson::Object ().Set ( "name", RiJson::Str ( s_name ) ) );
            const RiJson *items = Res ( list ).Get ( "items" );
            FAILIF ( !items || items->items.empty () || items->items [0].GetInt ( "index", -1 ) != s_index, "records.list %s: %s", s_name.c_str (), W ( list ).c_str () );
            RiJson g = Run ( "record.goto", RiJson::Object ().Set ( "index", RiJson::Num ( s_index ) ) );
            FAILIF ( !g.GetBool ( "ok", false ) || Res ( g ).GetString ( "name", "" ) != s_name, "record.goto: %s", W ( g ).c_str () );
            FAILIF ( Code ( Run ( "record.goto", RiJson::Object ().Set ( "index", RiJson::Num ( 1000000 ) ) ) ) != "no_record", "a bad index not refused" );
            Open ( c );
            RiJson set = Run ( "record.set", RiJson::Object ().Set ( "fields", RiJson::Object ().Set ( "Convictions", RiJson::Str ( "RI smoke via records" ) ) ) );
            FAILIF ( !set.GetBool ( "ok", false ) || Field ( c, s_index, "Convictions" ) != "RI smoke via records", "records screen set: %s, record %s", W ( set ).c_str (), Field ( c, s_index, "Convictions" ).c_str () );
        }
        else {
            const char *field = s_db == 0 ? "College" : "Marital Status";
            FAILIF ( Code ( Run ( "record.set", RiJson::Object ().Set ( "fields", RiJson::Object ().Set ( "No such field", RiJson::Str ( "x" ) ) ) ) ) != "unknown_field", "an unknown field not refused" );
            FAILIF ( Code ( Run ( "record.criminal", RiJson::Object ().Set ( "action", RiJson::Str ( "clear" ) ) ) ) != "wrong_screen", "record.criminal off a criminal record not refused" );
            Open ( c );
            RiJson set = Run ( "record.set", RiJson::Object ().Set ( "fields", RiJson::Object ().Set ( field, RiJson::Str ( "RI smoke value" ) ) ) );
            FAILIF ( !set.GetBool ( "ok", false ) || !Res ( set ).GetBool ( "committed", false ), "record.set: %s", W ( set ).c_str () );
            FAILIF ( Field ( c, s_index, field ) != "RI smoke value", "the record's %s is '%s'", field, Field ( c, s_index, field ).c_str () );
        }
        RiSmokeLog ( "cmdrecords: %s: found %s (record %d) and changed it", kDb [s_db].name, s_name.c_str (), s_index );
        Run ( "connection.disconnect" );
        if ( ++s_db < kDbs ) { s_phase = 0; return 500; }
        return 0;
    }
    }
    return 0;
}

const RiSmokeMode kMode = { "cmdrecords", Smoke_Stage, NULL, NULL, 0, NULL };
RI_REGISTER_SMOKE_MODE ( kMode );

}   // namespace

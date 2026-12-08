// ReImagined: smoke mode "cmdmemory" for tool.run {memory} (cmd_tools.cpp, docs/reimagined/COMMANDS.md).
// Puts a data file in gateway memory, hides the task manager (as the Godot front end has none), runs
// File_Deleter on the file's memory slot through the HUD's memory banks, and checks the file is gone from
// the gateway's data bank and tool.ended arrived. Also the refusals.

#include <stdio.h>
#include <string.h>
#include <string>

#include "vanbakel.h"

#include "game/game.h"
#include "interface/interface.h"
#include "interface/localinterface/localinterface.h"
#include "world/world.h"
#include "world/player.h"
#include "world/computer/databank.h"

#include "reimagined/cmd/cmd.h"
#include "reimagined/cmd/events.h"
#include "reimagined/smoketest/smoketest.h"

#include "mmgr.h"

namespace {

#define FAILIF(cond, ...) do { if ( cond ) { char b_ [900]; snprintf ( b_, sizeof ( b_ ), __VA_ARGS__ ); error = b_; return -1; } } while (0)

const char *JUNK = "ri-smoke-junk";
int s_phase = 0, s_wait = 0, s_pid = -1, s_slot = -1;
long long s_cursor = 0;

RiJson Run ( const char *name, const RiJson &args = RiJson::Object () ) { return RiCmdRun ( name, args ); }
std::string Code ( const RiJson &r ) { const RiJson *e = r.Get ( "error" ); return e ? e->GetString ( "code", "" ) : ""; }
std::string W ( const RiJson &r ) { return RiJsonWrite ( r ); }
RiJson Del ( int slot ) { return RiJson::Object ().Set ( "title", RiJson::Str ( "File_Deleter" ) ).Set ( "memory", RiJson::Num ( slot ) ); }

int Smoke_Stage ( int, std::string &, std::string &error )
{
    Player *p = RiCmdInSession () ? game->GetWorld ()->GetPlayer () : NULL;
    FAILIF ( !p, "no agent" );
    DataBank &db = p->gateway.databank;
    switch ( s_phase ) {
    case 0: {
        if ( p->IsConnected () ) Run ( "connection.disconnect" );
        char why [] = "Smoke test: memory";
        p->ChangeBalance ( 100000, why );
        if ( !db.GetData ( "File_Deleter" ) ) {
            RiJson b = Run ( "shop.buy", RiJson::Object ().Set ( "title", RiJson::Str ( "File_Deleter" ) ) );
            FAILIF ( !b.GetBool ( "ok", false ), "shop.buy File_Deleter: %s", W ( b ).c_str () );
        }
        Data *d = new Data ();
        d->SetTitle ( (char *) JUNK );
        d->SetDetails ( DATATYPE_DATA, 2 );
        s_slot = db.FindValidPlacement ( d );
        if ( s_slot < 0 ) { db.SetSize ( db.GetSize () + 4 ); s_slot = db.FindValidPlacement ( d ); }
        FAILIF ( s_slot < 0, "no room for the test file" );
        db.PutData ( d, s_slot );
        // the slot as software.list reports it
        RiJson sw = Run ( "software.list" );
        int listed = -1;
        const RiJson *items = sw.Get ( "result" ) ? sw.Get ( "result" )->Get ( "items" ) : NULL;
        for ( size_t i = 0; items && i < items->items.size (); ++i ) if ( items->items [i].GetString ( "title", "" ) == JUNK ) listed = items->items [i].GetInt ( "slot", -1 );
        FAILIF ( listed != s_slot, "software.list puts %s at slot %d, not %d", JUNK, listed, s_slot );
        int empty = -1;
        for ( int i = 0; i < db.GetSize () && empty < 0; ++i ) if ( !db.GetData ( i ) ) empty = i;
        if ( empty >= 0 ) FAILIF ( Code ( Run ( "tool.run", Del ( empty ) ) ) != "no_file", "an empty slot not refused" );
        FAILIF ( Code ( Run ( "tool.run", RiJson::Object ().Set ( "title", RiJson::Str ( "File_Deleter" ) ).Set ( "memory", RiJson::Num ( s_slot ) ).Set ( "file", RiJson::Num ( 0 ) ) ) ) != "bad_args",
                 "memory and file together not refused" );
        SvbRemoveInterface ();                                  // as under the Godot front end
        s_cursor = RiEventLastSeq ();
        RiJson r = Run ( "tool.run", Del ( s_slot ) );
        FAILIF ( !r.GetBool ( "ok", false ), "tool.run File_Deleter on slot %d: %s", s_slot, W ( r ).c_str () );
        s_pid = r.Get ( "result" )->GetInt ( "pid", -1 );
        FAILIF ( game->GetInterface ()->GetLocalInterface ()->InScreen () == SCREEN_MEMORY,
                 "tool.run left the memory banks panel open (a save then breaks the HUD on load)" );
        s_wait = 0;
        s_phase = 1;
        return 500;
    }
    case 1: {
        if ( db.GetData ( JUNK ) ) { FAILIF ( ++s_wait > 120, "%s still in gateway memory after 60 s", JUNK ); return 500; }
        if ( SvbGetTaskWrapper ( s_pid ) ) Run ( "tool.close", RiJson::Object ().Set ( "pid", RiJson::Num ( s_pid ) ) );
        RiJson ev = RiEventsSince ( s_cursor, 512 );
        int ended = 0;
        for ( size_t i = 0; ev.Get ( "events" ) && i < ev.Get ( "events" )->items.size (); ++i )
            if ( ev.Get ( "events" )->items [i].GetString ( "type", "" ) == "tool.ended" ) ++ended;
        FAILIF ( ended < 1, "no tool.ended for File_Deleter" );
        SvbCreateInterface ( 335, 15 );                         // the HUD's task manager back
        RiSmokeLog ( "cmdmemory: File_Deleter cleared %s from gateway slot %d", JUNK, s_slot );
        return 0;
    }
    }
    return 0;
}

const RiSmokeMode kMode = { "cmdmemory", Smoke_Stage, NULL, NULL, 0, NULL };
RI_REGISTER_SMOKE_MODE ( kMode );

}   // namespace

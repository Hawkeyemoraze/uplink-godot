// ReImagined (saves v2): the first JSON save block, "CORE.meta", plus the bot command
// "savejson" and the smoke mode "savejson" (docs/reimagined/SAVES.md, section "JSON blocks").
//
// CORE.meta records who and when a save is: the agent's handle, the game date, the build that
// wrote it and when the profile was first saved. A front end (the Godot load screen) can read
// it without understanding the rest of the save.
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <string>

#include "app/globals_defines.h"
#include "game/game.h"
#include "world/world.h"
#include "world/player.h"

#include "reimagined/bot/bot.h"
#include "reimagined/core/saveext.h"
#include "reimagined/core/savejson.h"
#include "reimagined/smoketest/smoketest.h"

#include "mmgr.h"

namespace {

struct Meta {
    std::string handle, gamedate, build;
    long long created;   // UTC seconds of the first save, 0 = not saved yet
};
Meta s_meta;

void Meta_Reset () { s_meta = Meta (); s_meta.created = 0; }

RiJson Meta_Save ()
{
    if ( game && game->IsRunning () ) {
        Player *p = game->GetWorld ()->GetPlayer ();
        if ( p ) s_meta.handle = p->handle;
        s_meta.gamedate = game->GetWorld ()->date.GetLongString ();
    }
    s_meta.build = VERSION_NUMBER;
    if ( s_meta.created == 0 ) s_meta.created = (long long) time ( NULL );
    return RiJson::Object ()
        .Set ( "handle", RiJson::Str ( s_meta.handle ) )
        .Set ( "gamedate", RiJson::Str ( s_meta.gamedate ) )
        .Set ( "build", RiJson::Str ( s_meta.build ) )
        .Set ( "created_utc", RiJson::Num ( (double) s_meta.created ) );
}

bool Meta_Load ( const RiJson &data, int )
{
    if ( !data.IsObject () ) return false;
    s_meta.handle   = data.GetString ( "handle", "" );
    s_meta.gamedate = data.GetString ( "gamedate", "" );
    s_meta.build    = data.GetString ( "build", "" );
    const RiJson *c = data.Get ( "created_utc" );
    s_meta.created  = c && c->IsNumber () ? (long long) c->number : 0;
    return true;
}

RI_REGISTER_JSON_BLOCK ( "CORE.meta", 1, Meta_Save, Meta_Load, Meta_Reset );


// ---- bot: savejson list | dump [tag] | roundtrip | stats ----

std::string BotSaveJson ( const std::string &args )
{
    std::string cmd = args.substr ( 0, args.find ( ' ' ) );
    std::string rest = args.find ( ' ' ) == std::string::npos ? "" : args.substr ( args.find ( ' ' ) + 1 );
    char buf [256];
    if ( cmd.empty () || cmd == "list" ) {
        std::string out;
        for ( int i = 0; i < RiJsonBlockCount (); ++i ) {
            snprintf ( buf, sizeof ( buf ), "json|%s|v%d\n", RiGetJsonBlock ( i )->tag, RiGetJsonBlock ( i )->version );
            out += buf;
        }
        for ( int i = 0; i < RiSaveExtensionCount (); ++i ) {
            snprintf ( buf, sizeof ( buf ), "ext|%s|v%d\n", RiGetSaveExtension ( i )->tag, RiGetSaveExtension ( i )->version );
            out += buf;
        }
        return out;
    }
    if ( cmd == "dump" ) {
        RiJson snap = RiJsonBlocksSnapshot ();
        if ( rest.empty () ) return RiJsonWrite ( snap, true ) + "\n";
        const RiJson *b = snap.Get ( "blocks" )->Get ( rest.c_str () );
        return b ? RiJsonWrite ( *b, true ) + "\n" : "error: no JSON block '" + rest + "'\n";
    }
    if ( cmd == "roundtrip" ) {
        std::string a = RiJsonWrite ( RiJsonBlocksSnapshot () );
        RiJsonBlocksLoad ( a );
        std::string b = RiJsonWrite ( RiJsonBlocksSnapshot () );
        const RiJsonBlockStats &s = RiJsonBlocksLastStats ();
        snprintf ( buf, sizeof ( buf ), "roundtrip=%s bytes=%d loaded=%d failed=%d\n", a == b ? "same" : "DIFFERENT",
                   (int) a.size (), s.loaded, s.failed );
        return buf;
    }
    if ( cmd == "stats" ) {
        const RiJsonBlockStats &s = RiJsonBlocksLastStats ();
        snprintf ( buf, sizeof ( buf ), "loaded=%d migrated=%d unknown=%d toonew=%d failed=%d\n", s.loaded, s.migrated, s.unknown, s.tooNew, s.failed );
        return buf;
    }
    return "error: savejson list|dump [tag]|roundtrip|stats\n";
}

struct BotReg { BotReg () { RiBotRegisterCommand ( "savejson", BotSaveJson ); } } s_botReg;


// ---- smoke mode "savejson" ----

#define FAILIF(cond, ...) do { if ( cond ) { char b_ [600]; snprintf ( b_, sizeof ( b_ ), __VA_ARGS__ ); error = b_; return -1; } } while (0)

long long s_createdBefore = 0;

int Smoke_Stage ( int, std::string &, std::string &error )
{
    std::string list = RiBotExecute ( "savejson list" );
    FAILIF ( list.find ( "json|CORE.meta|v1" ) == std::string::npos, "list: %s", list.c_str () );
    FAILIF ( list.find ( "ext|CORE.json|v1" ) == std::string::npos, "CORE.json is not an extension block: %s", list.c_str () );
    std::string meta = RiBotExecute ( "savejson dump CORE.meta" );
    std::string handle = game->GetWorld ()->GetPlayer ()->handle.str ();
    FAILIF ( meta.find ( "\"handle\": \"" + handle + "\"" ) == std::string::npos, "meta does not name %s: %s", handle.c_str (), meta.c_str () );
    std::string rt = RiBotExecute ( "savejson roundtrip" );
    FAILIF ( rt.find ( "roundtrip=same" ) == std::string::npos || rt.find ( "failed=0" ) == std::string::npos, "%s", rt.c_str () );
    s_createdBefore = s_meta.created;
    FAILIF ( s_createdBefore <= 0, "created_utc not set" );
    RiSmokeLog ( "savejson: %s", rt.c_str () );
    return 0;   // the harness now saves, logs out and loads through the real paths
}

bool Smoke_AfterLoad ( std::string &error )
{
    const RiJsonBlockStats &s = RiJsonBlocksLastStats ();
    char b [300];
    if ( s.loaded < 1 || s.failed != 0 ) { snprintf ( b, sizeof ( b ), "after load: %s", RiBotExecute ( "savejson stats" ).c_str () ); error = b; return false; }
    if ( s_meta.created != s_createdBefore ) { snprintf ( b, sizeof ( b ), "created_utc changed over save/load: %lld -> %lld", s_createdBefore, s_meta.created ); error = b; return false; }
    if ( s_meta.handle != game->GetWorld ()->GetPlayer ()->handle.str () ) { error = "handle changed over save/load: " + s_meta.handle; return false; }
    RiSmokeLog ( "savejson: after load %s", RiBotExecute ( "savejson stats" ).c_str () );
    return true;
}

const RiSmokeMode kMode = { "savejson", Smoke_Stage, Smoke_AfterLoad, NULL, 0, NULL };
RI_REGISTER_SMOKE_MODE ( kMode );

}   // namespace

// ReImagined: game commands for the connection and the remote host (docs/reimagined/COMMANDS.md).
//   links.list, connection.state, connection.connect, connection.disconnect,
//   remote.screen, remote.files, remote.logs
//   - smoke mode "cmdconnection"
//
// Every command looks the player, connection and remote computer up again; nothing is kept
// between calls (BUG_PATTERNS.md).

#include <stdio.h>
#include <string.h>
#include <string>
#include <vector>

#include "app/globals_defines.h"
#include "game/game.h"
#include "game/data/data.h"
#include "interface/interface.h"
#include "interface/remoteinterface/remoteinterface.h"
#include "interface/remoteinterface/remoteinterfacescreen.h"
#include "interface/remoteinterface/fileserverscreen_interface.h"
#include "interface/localinterface/worldmap/worldmap_interface.h"
#include "world/world.h"
#include "world/player.h"
#include "world/connection.h"
#include "world/vlocation.h"
#include "world/computer/computer.h"
#include "world/computer/databank.h"
#include "world/computer/logbank.h"
#include "world/computer/computerscreen/computerscreen.h"
#include "world/computer/computerscreen/messagescreen.h"
#include "world/computer/computerscreen/dialogscreen.h"

#include "reimagined/bot/bot.h"
#include "reimagined/bot/filerows.h"
#include "reimagined/bounce/bounce_game.h"
#include "reimagined/cmd/cmd.h"
#include "reimagined/cmd/events.h"
#include "reimagined/smoketest/smoketest.h"

#include "mmgr.h"

namespace {

Player *ThePlayer ()
{
    if ( !RiCmdInSession () ) return NULL;                 // running or paused in the game
    return game->GetWorld ()->GetPlayer ();
}

std::string Str ( const char *s ) { return s ? s : ""; }

Computer *ComputerAt ( const std::string &ip )
{
    if ( ip.empty () || !game || !game->GetWorld () ) return NULL;
    VLocation *vl = game->GetWorld ()->GetVLocation ( (char *) ip.c_str () );
    return vl ? vl->GetComputer () : NULL;
}

// The computer the player is connected to, or NULL when idle.
Computer *Connected ( Player *p )
{
    if ( !p || !p->IsConnected () ) return NULL;
    VLocation *vl = p->GetRemoteHost ();
    return vl ? vl->GetComputer () : NULL;
}

RemoteInterface *Remote ()
{
    return game && game->GetInterface () ? game->GetInterface ()->GetRemoteInterface () : NULL;
}

// RemoteInterface keeps its screen protected and GetInterfaceScreen asserts when there is none.
struct ScreenPeek : RemoteInterface
{
    static RemoteInterfaceScreen *Of ( RemoteInterface *ri ) { return ri ? ri->*( &ScreenPeek::screen ) : NULL; }
};

const char *ScreenKind ( int id )
{
    static const char *kNames [] = {
        "unknown", "message", "password", "menu", "bbs", "dialog", "fileserver", "links", "log", "swsales",
        "hwsales", "record", "userid", "account", "contact", "news", "criminal", "security", "academic", "ranking",
        "console", "socsec", "loans", "shareslist", "sharesview", "faith", "cypher", "voiceanalysis", "companyinfo", "voicephone",
        "highsecurity", "nearestgateway", "changegateway", "codecard", "disconnected", "protovision", "nuclearwar", "radiotransmitter" };
    if ( id < 0 ) return "none";
    if ( id < (int) ( sizeof ( kNames ) / sizeof ( kNames [0] ) ) ) return kNames [id];
    return "reimagined";
}

// Known links (the player's address book), in link order.
RiJson LinkJson ( int index, const char *ip, VLocation *vl )
{
    return RiJson::Object ().Set ( "index", RiJson::Num ( index ) ).Set ( "ip", RiJson::Str ( Str ( ip ) ) )
                            .Set ( "computer", RiJson::Str ( Str ( vl->computer ) ) );
}

// ---- links.list ----

bool Cmd_LinksList ( const RiJson &args, RiCmdReply &reply )
{
    Player *p = ThePlayer ();
    std::string filter = args.GetString ( "filter", "" );
    RiJson links = RiJson::Array ();
    for ( int i = 0; i < p->links.Size (); ++i ) {
        if ( !p->links.ValidIndex ( i ) ) continue;
        char *ip = p->links.GetData ( i );
        VLocation *vl = ip ? game->GetWorld ()->GetVLocation ( ip ) : NULL;
        if ( !vl ) continue;
        if ( !filter.empty () && std::string ( ip ).find ( filter ) == std::string::npos &&
             std::string ( vl->computer ).find ( filter ) == std::string::npos ) continue;
        links.Push ( LinkJson ( i, ip, vl ) );
    }
    reply.result.Set ( "count", RiJson::Num ( (double) links.items.size () ) ).Set ( "links", links );
    return true;
}
RI_REGISTER_COMMAND ( "links.list", Cmd_LinksList, "filter:string?", RI_CMD_NEEDS_GAME,
                      "Known addresses: index, ip, computer; filter matches part of the ip or the name" );

// ---- connection.state ----

void StateInto ( Player *p, RiJson &r )
{
    Connection *c = p->GetConnection ();
    Computer *comp = Connected ( p );
    RiJson route = RiJson::Array ();
    for ( int i = 0; c && i < c->vlocations.Size (); ++i )
        if ( c->vlocations.ValidIndex ( i ) ) route.Push ( RiJson::Str ( Str ( c->vlocations.GetData ( i ) ) ) );
    int size = c ? c->GetSize () : 0;
    RiJson trace = RiJson::Object ();
    bool active = comp && c->TraceInProgress ();
    int percent = 0;
    if ( active && size > 1 ) percent = (int) ( 100.0f * (float) c->traceprogress / (float) ( size - 1 ) );
    if ( percent > 100 ) percent = 100;
    trace.Set ( "active", RiJson::Bool ( active ) ).Set ( "progress", RiJson::Num ( active ? c->traceprogress : 0 ) )
         .Set ( "percent", RiJson::Num ( percent ) ).Set ( "traced", RiJson::Bool ( comp && c->Traced () ) );
    r.Set ( "connected", RiJson::Bool ( comp != NULL ) )
     .Set ( "ip", RiJson::Str ( comp ? Str ( p->remotehost ) : std::string () ) )
     .Set ( "computer", RiJson::Str ( comp ? Str ( comp->name ) : std::string () ) )
     .Set ( "gateway", RiJson::Str ( Str ( p->localhost ) ) )
     .Set ( "route", route )
     .Set ( "hops", RiJson::Num ( size > 2 ? size - 2 : 0 ) )
     .Set ( "trace", trace );
}

bool Cmd_ConnectionState ( const RiJson &, RiCmdReply &reply )
{
    StateInto ( ThePlayer (), reply.result );
    return true;
}
RI_REGISTER_COMMAND ( "connection.state", Cmd_ConnectionState, "", RI_CMD_NEEDS_GAME,
                      "Whether connected; target ip and computer, route (gateway first, target last), bounce count, trace" );

// ---- connection.connect ----

// Up to 'hops' known computers usable as bounces, in link order: not the target or the gateway,
// running, and passing the same bounce check the world map's Connect button applies.
std::vector<std::string> Relays ( Player *p, const std::string &target, int hops )
{
    std::vector<std::string> r;
    for ( int i = 0; i < p->links.Size () && (int) r.size () < hops; ++i ) {
        if ( !p->links.ValidIndex ( i ) ) continue;
        char *ip = p->links.GetData ( i );
        if ( !ip || target == ip || strcmp ( ip, p->localhost ) == 0 ) continue;
        Computer *comp = ComputerAt ( ip );
        if ( !comp || !comp->isrunning ) continue;
        bool dup = false;
        for ( size_t k = 0; k < r.size (); ++k ) if ( r [k] == ip ) dup = true;
        if ( dup ) continue;
        std::vector<std::string> one;
        one.push_back ( p->localhost.str () ); one.push_back ( ip ); one.push_back ( target );
        std::string err;
        if ( !RiBounceCheckRoute ( one, err ) ) continue;
        r.push_back ( ip );
    }
    return r;
}

bool Cmd_Connect ( const RiJson &args, RiCmdReply &reply )
{
    Player *p = ThePlayer ();
    std::string ip = args.GetString ( "ip", "" );
    int hops = args.GetInt ( "hops", 2 );
    if ( hops < 0 || hops > 16 ) return reply.Fail ( "bad_args", "hops must be 0..16" );
    if ( p->IsConnected () ) return reply.Fail ( "already_connected", std::string ( "already connected to " ) + p->remotehost + "; disconnect first" );
    if ( ip.empty () ) return reply.Fail ( "unknown_ip", "ip is empty" );
    if ( ip == p->localhost ) return reply.Fail ( "is_gateway", ip + " is your own gateway" );
    Computer *comp = ComputerAt ( ip );
    if ( !comp ) return reply.Fail ( "unknown_ip", "no computer at " + ip );
    if ( !p->HasLink ( (char *) ip.c_str () ) ) return reply.Fail ( "not_known", ip + " is not in your links" );
    if ( !comp->isrunning ) return reply.Fail ( "offline", std::string ( comp->name ) + " is not running" );

    std::vector<std::string> relays;
    const RiJson *route = args.Get ( "route" );
    if ( route && route->IsArray () ) {
        // the player's own bounce list, as picked on the world map: every hop known, running, not repeated
        if ( args.Has ( "hops" ) ) return reply.Fail ( "bad_args", "give route or hops, not both" );
        if ( route->items.size () > 16 ) return reply.Fail ( "bad_args", "at most 16 bounces" );
        for ( size_t i = 0; i < route->items.size (); ++i ) {
            const RiJson &hop = route->items [i];
            if ( !hop.IsString () ) return reply.Fail ( "bad_args", "route holds ip strings" );
            if ( hop.string == ip || hop.string == p->localhost ) return reply.Fail ( "route_refused", hop.string + " cannot be a bounce" );
            Computer *hc = ComputerAt ( hop.string );
            if ( !hc ) return reply.Fail ( "unknown_ip", "no computer at " + hop.string );
            if ( !p->HasLink ( (char *) hop.string.c_str () ) ) return reply.Fail ( "not_known", hop.string + " is not in your links" );
            if ( !hc->isrunning ) return reply.Fail ( "offline", std::string ( hc->name ) + " is not running" );
            for ( size_t k = 0; k < relays.size (); ++k )
                if ( relays [k] == hop.string ) return reply.Fail ( "route_refused", hop.string + " is in the route twice" );
            relays.push_back ( hop.string );
        }
    }
    else relays = Relays ( p, ip, hops );
    Connection *c = p->GetConnection ();
    c->Reset ();
    for ( size_t i = 0; i < relays.size (); ++i ) c->AddVLocation ( (char *) relays [i].c_str () );
    c->AddVLocation ( (char *) ip.c_str () );
    std::string err;
    if ( !RiBounceCheckPlayerRoute ( err ) ) { c->Reset (); return reply.Fail ( "route_refused", err ); }

    // what the world map does once the dialler is done (WorldMapInterface::AfterPhoneDialler)
    if ( WorldMapInterface::IsVisibleWorldMapInterface () == WORLDMAP_LARGE )
        WorldMapInterface::CreateWorldMapInterface ( WORLDMAP_SMALL );
    c->Connect ();
    if ( Remote () ) Remote ()->RunNewLocation ();
    if ( !p->IsConnected () ) {
        // the reasons RemoteInterface::RunNewLocation turns a connection away, so the player knows what to change
        VLocation *vl = game->GetWorld ()->GetVLocation ( (char *) ip.c_str () );
        Computer *target = vl ? vl->GetComputer () : NULL;
        if ( target && !target->isrunning )
            return reply.Fail ( "not_running", target->name.str () + " is not running" );
        if ( target && !target->isexternallyopen ) {
            std::string from = relays.empty () ? std::string ( p->localhost ) : relays.back ();
            VLocation *vf = game->GetWorld ()->GetVLocation ( (char *) from.c_str () );
            Computer *cf = vf ? vf->GetComputer () : NULL;
            if ( !cf || strcmp ( cf->companyname.c_str (), target->companyname.c_str () ) != 0 )
                return reply.Fail ( "internal_only", target->name.str () + " only accepts connections from " + target->companyname.str () +
                                    "'s own computers: make one of them (its Internal Services Machine) the last bounce" );
        }
        return reply.Fail ( "connect_failed", "could not connect to " + ip );
    }
    StateInto ( p, reply.result );
    return true;
}
RI_REGISTER_COMMAND ( "connection.connect", Cmd_Connect, "ip:string,hops:int?,route:array?", RI_CMD_NEEDS_GAME | RI_CMD_ACTION,
                      "Connect to ip through 'route' (bounce ips, in order) or up to 'hops' (default 2) known computers; result as connection.state" );

// ---- connection.disconnect ----

bool Cmd_Disconnect ( const RiJson &, RiCmdReply &reply )
{
    Player *p = ThePlayer ();
    if ( !p->IsConnected () ) return reply.Fail ( "not_connected", "no connection to close" );
    std::string ip = p->remotehost.str ();
    Computer *comp = Connected ( p );
    std::string name = comp ? Str ( comp->name ) : std::string ();
    // what the world map's Disconnect button does (WorldMapInterface::ConnectClick)
    if ( WorldMapInterface::IsVisibleWorldMapInterface () == WORLDMAP_LARGE )
        WorldMapInterface::CreateWorldMapInterface ( WORLDMAP_SMALL );
    p->GetConnection ()->Disconnect ();
    p->GetConnection ()->Reset ();
    if ( Remote () ) { Remote ()->RunNewLocation (); Remote ()->RunScreen ( 1 ); }
    reply.result.Set ( "ip", RiJson::Str ( ip ) ).Set ( "computer", RiJson::Str ( name ) )
                .Set ( "connected", RiJson::Bool ( p->IsConnected () ) );
    return true;
}
RI_REGISTER_COMMAND ( "connection.disconnect", Cmd_Disconnect, "", RI_CMD_NEEDS_GAME | RI_CMD_ACTION,
                      "Close the connection the way the world map's Disconnect button does" );

// ---- remote.screen ----

bool Cmd_RemoteScreen ( const RiJson &, RiCmdReply &reply )
{
    Player *p = ThePlayer ();
    VLocation *vl = p->GetRemoteHost ();
    Computer *comp = vl ? vl->GetComputer () : NULL;
    RemoteInterface *ri = Remote ();
    int index = ri ? ri->currentscreenindex : -1;
    RemoteInterfaceScreen *screen = ScreenPeek::Of ( ri );
    int type = screen ? screen->ScreenID () : -1;
    ComputerScreen *cs = comp && index >= 0 ? comp->GetComputerScreen ( index ) : NULL;
    reply.result.Set ( "connected", RiJson::Bool ( p->IsConnected () ) )
                .Set ( "ip", RiJson::Str ( Str ( p->remotehost ) ) )
                .Set ( "computer", RiJson::Str ( comp ? Str ( comp->name ) : std::string () ) )
                .Set ( "screen", RiJson::Num ( index ) )
                .Set ( "type", RiJson::Num ( type ) )
                .Set ( "kind", RiJson::Str ( ScreenKind ( type ) ) )
                .Set ( "visible", RiJson::Bool ( screen && screen->IsVisible () ) )
                .Set ( "title", RiJson::Str ( cs ? Str ( cs->maintitle ) : std::string () ) )
                .Set ( "subtitle", RiJson::Str ( cs ? Str ( cs->subtitle ) : std::string () ) );
    if ( MessageScreen *m = dynamic_cast<MessageScreen *> ( cs ) )      // the text and the button a message screen shows
        reply.result.Set ( "text", RiJson::Str ( m->textmessage ? Str ( m->textmessage ) : std::string () ) )
                    .Set ( "button", RiJson::Str ( m->buttonmessage ? Str ( m->buttonmessage ) : std::string () ) );
    if ( DialogScreen *d = dynamic_cast<DialogScreen *> ( cs ) ) {     // a record database's search dialog (scripts 15-17): record.search
        bool search = false;
        for ( int w = 0; w < d->widgets.Size (); ++w ) {
            DialogScreenWidget *dw = d->widgets.ValidIndex ( w ) ? d->widgets.GetData ( w ) : NULL;
            if ( dw && dw->WIDGETTYPE == WIDGET_SCRIPTBUTTON && dw->data1 >= 15 && dw->data1 <= 17 ) search = true;
        }
        reply.result.Set ( "search", RiJson::Bool ( search ) );
    }
    return true;
}
RI_REGISTER_COMMAND ( "remote.screen", Cmd_RemoteScreen, "", RI_CMD_NEEDS_GAME,
                      "The remote screen shown: index, type (SCREEN_* id) and kind, title, subtitle, computer; a message screen adds text and button" );

// ---- remote.files ----

bool Cmd_RemoteFiles ( const RiJson &, RiCmdReply &reply )
{
    Player *p = ThePlayer ();
    Computer *comp = Connected ( p );
    if ( !comp ) return reply.Fail ( "not_connected", "not connected to a computer" );
    std::vector<RiFileRow> rows;
    RiFileRows ( &comp->databank, rows );
    RiJson list = RiJson::Array ();
    int files = 0;
    for ( size_t i = 0; i < rows.size (); ++i ) {
        const RiFileRow &r = rows [i];
        RiJson j = RiJson::Object ();
        j.Set ( "row", RiJson::Num ( r.row ) ).Set ( "free", RiJson::Bool ( r.free ) )
         .Set ( "memory", RiJson::Num ( r.memory ) ).Set ( "size", RiJson::Num ( r.size ) );
        if ( !r.free ) {
            ++files;
            j.Set ( "index", RiJson::Num ( r.dataIndex ) ).Set ( "title", RiJson::Str ( r.title ) )
             .Set ( "type", RiJson::Str ( r.program ? "program" : "data" ) ).Set ( "version", RiJson::Num ( r.version ) )
             .Set ( "encrypted", RiJson::Num ( r.encrypted ) );
        }
        list.Push ( j );
    }
    reply.result.Set ( "ip", RiJson::Str ( Str ( p->remotehost ) ) ).Set ( "computer", RiJson::Str ( Str ( comp->name ) ) )
                .Set ( "memory", RiJson::Num ( comp->databank.GetSize () ) ).Set ( "files", RiJson::Num ( files ) )
                .Set ( "offset", RiJson::Num ( FileServerScreenInterface::ScrollOffset () ) ).Set ( "rows", list );
    return true;
}
RI_REGISTER_COMMAND ( "remote.files", Cmd_RemoteFiles, "", RI_CMD_NEEDS_GAME,
                      "Files of the connected computer, rows numbered like the file server screen (and the bot 'files')" );

// ---- remote.logs ----

bool Cmd_RemoteLogs ( const RiJson &, RiCmdReply &reply )
{
    Player *p = ThePlayer ();
    Computer *comp = Connected ( p );
    if ( !comp ) return reply.Fail ( "not_connected", "not connected to a computer" );
    RiJson list = RiJson::Array ();
    for ( int i = 0; i < comp->logbank.logs.Size (); ++i ) {
        if ( !comp->logbank.logs.ValidIndex ( i ) ) continue;
        AccessLog *log = comp->logbank.logs.GetData ( i );
        if ( !log ) continue;
        char *text = log->GetDescription ();
        RiJson j = RiJson::Object ();
        j.Set ( "index", RiJson::Num ( i ) ).Set ( "type", RiJson::Num ( log->TYPE ) )
         .Set ( "date", RiJson::Str ( Str ( log->date.GetShortString () ) ) )
         .Set ( "from_ip", RiJson::Str ( Str ( log->fromip ) ) ).Set ( "from_name", RiJson::Str ( Str ( log->fromname ) ) )
         .Set ( "suspicious", RiJson::Num ( log->SUSPICIOUS ) ).Set ( "text", RiJson::Str ( Str ( text ) ) );
        delete [] text;
        list.Push ( j );
    }
    reply.result.Set ( "ip", RiJson::Str ( Str ( p->remotehost ) ) ).Set ( "computer", RiJson::Str ( Str ( comp->name ) ) )
                .Set ( "count", RiJson::Num ( (double) list.items.size () ) ).Set ( "logs", list );
    return true;
}
RI_REGISTER_COMMAND ( "remote.logs", Cmd_RemoteLogs, "", RI_CMD_NEEDS_GAME,
                      "Access logs of the connected computer: index, type, date, from_ip, from_name, suspicious, text" );

// ---- smoke mode "cmdconnection" ----

#define FAILIF(cond, ...) do { if ( cond ) { char b_ [900]; snprintf ( b_, sizeof ( b_ ), __VA_ARGS__ ); error = b_; return -1; } } while (0)

RiJson Run ( const char *name, const char *argsJson = "{}" )
{
    RiJson args;
    std::string err;
    if ( !RiJsonParse ( argsJson, args, err ) ) args = RiJson::Object ();
    return RiCmdRun ( name, args );
}

std::string Code ( const RiJson &reply )
{
    const RiJson *e = reply.Get ( "error" );
    return e ? e->GetString ( "code", "" ) : std::string ();
}

// The connection.changed events after 'since' for 'ip' with the given link state.
bool HasChange ( long long since, const std::string &ip, bool connected, std::string &seen )
{
    RiJson r = RiEventsSince ( since );
    seen = RiJsonWrite ( r );
    const RiJson *events = r.Get ( "events" );
    for ( size_t i = 0; events && i < events->items.size (); ++i ) {
        const RiJson &e = events->items [i];
        if ( e.GetString ( "type", "" ) != "connection.changed" ) continue;
        const RiJson *d = e.Get ( "data" );
        if ( !d || d->GetBool ( "connected", !connected ) != connected ) continue;
        if ( connected && d->GetString ( "ip", "" ) != ip ) continue;
        return true;
    }
    return false;
}

long long s_cursor = 0;
std::string s_target;
int s_traceAction = 0, s_traceSpeed = 0;     // the target's own, put back after the traced cut

int Smoke_Stage ( int stage, std::string &, std::string &error )
{
    Player *p = ThePlayer ();
    FAILIF ( !p, "no agent" );
    char buf [256];

    if ( stage == 0 ) {
        // a fresh agent may still be on the registration server: already_connected, then the real disconnect
        if ( p->IsConnected () ) {
            snprintf ( buf, sizeof ( buf ), "{\"ip\":\"%s\"}", IP_INTERNIC );
            RiJson r = Run ( "connection.connect", buf );
            FAILIF ( Code ( r ) != "already_connected", "connect while connected: %s", RiJsonWrite ( r ).c_str () );
            r = Run ( "connection.disconnect" );
            FAILIF ( !r.GetBool ( "ok", false ), "disconnect: %s", RiJsonWrite ( r ).c_str () );
        }
        FAILIF ( p->IsConnected (), "still connected after connection.disconnect" );
        RiJson r = Run ( "connection.disconnect" );
        FAILIF ( Code ( r ) != "not_connected", "disconnect when idle: %s", RiJsonWrite ( r ).c_str () );
        r = Run ( "remote.files" );
        FAILIF ( Code ( r ) != "not_connected", "remote.files when idle: %s", RiJsonWrite ( r ).c_str () );
        r = Run ( "remote.logs" );
        FAILIF ( Code ( r ) != "not_connected", "remote.logs when idle: %s", RiJsonWrite ( r ).c_str () );

        // bad input comes back as codes
        FAILIF ( Code ( Run ( "connection.connect" ) ) != "bad_args", "connect without ip not refused" );
        FAILIF ( Code ( Run ( "connection.connect", "{\"ip\":7}" ) ) != "bad_args", "connect with a number ip not refused" );
        FAILIF ( Code ( Run ( "connection.connect", "{\"ip\":\"999.999.999.999.9\"}" ) ) != "unknown_ip", "unknown ip not refused" );
        snprintf ( buf, sizeof ( buf ), "{\"ip\":\"%s\"}", p->localhost.c_str () );
        FAILIF ( Code ( Run ( "connection.connect", buf ) ) != "is_gateway", "gateway as target not refused" );
        snprintf ( buf, sizeof ( buf ), "{\"ip\":\"%s\",\"hops\":-1}", IP_INTERNIC );
        FAILIF ( Code ( Run ( "connection.connect", buf ) ) != "bad_args", "negative hops not refused" );

        // not_known: any computer the agent has no link to (the world has many)
        DArray<VLocation *> *all = game->GetWorld ()->locations.ConvertToDArray ();
        std::string unknown;
        for ( int i = 0; all && i < all->Size () && unknown.empty (); ++i )
            if ( all->ValidIndex ( i ) && all->GetData ( i ) && all->GetData ( i )->GetComputer () &&
                 !p->HasLink ( all->GetData ( i )->ip ) && strcmp ( all->GetData ( i )->ip, p->localhost ) != 0 )
                unknown = all->GetData ( i )->ip;
        delete all;
        FAILIF ( unknown.empty (), "every computer is known: cannot test not_known" );
        snprintf ( buf, sizeof ( buf ), "{\"ip\":\"%s\"}", unknown.c_str () );
        RiJson nk = Run ( "connection.connect", buf );
        FAILIF ( Code ( nk ) != "not_known", "unknown link not refused: %s", RiJsonWrite ( nk ).c_str () );

        // a computer closed to the outside (a central mainframe) says why it turned the connection away
        {
            DArray<VLocation *> *locs = game->GetWorld ()->locations.ConvertToDArray ();
            std::string closed;
            for ( int i = 0; locs && i < locs->Size () && closed.empty (); ++i ) {
                Computer *cc = locs->ValidIndex ( i ) && locs->GetData ( i ) ? locs->GetData ( i )->GetComputer () : NULL;
                if ( cc && !cc->isexternallyopen && cc->isrunning ) closed = locs->GetData ( i )->ip;
            }
            delete locs;
            FAILIF ( closed.empty (), "no computer closed to the outside" );
            p->GiveLink ( (char *) closed.c_str () );
            snprintf ( buf, sizeof ( buf ), "{\"ip\":\"%s\",\"hops\":0}", closed.c_str () );
            RiJson io = Run ( "connection.connect", buf );
            FAILIF ( Code ( io ) != "internal_only" || p->IsConnected (), "closed computer: %s", RiJsonWrite ( io ).c_str () );
        }

        // force what the connect needs: the target and one bounce in the links
        p->GiveLink ( (char *) IP_INTERNIC );
        p->GiveLink ( (char *) IP_UPLINKPUBLICACCESSSERVER );
        s_target = IP_INTERNIC;
        Computer *target = ComputerAt ( s_target );
        FAILIF ( !target, "no InterNIC" );
        target->isrunning = true;
        // two files with free memory around them, so the row numbering has gaps to count
        int base = target->databank.GetSize ();
        if ( !target->databank.GetData ( (char *) "ri-smoke-alpha" ) ) target->databank.SetSize ( base + 16 );
        const char *titles [2] = { "ri-smoke-alpha", "ri-smoke-beta" };
        const int at [2] = { base + 2, base + 8 };
        for ( int k = 0; k < 2; ++k ) {
            if ( target->databank.GetData ( (char *) titles [k] ) ) continue;
            Data *d = new Data ();
            d->SetTitle ( (char *) titles [k] );
            d->SetDetails ( DATATYPE_DATA, 3 );
            target->databank.PutData ( d, at [k] );
        }

        RiJson links = Run ( "links.list", "{\"filter\":\"InterNIC\"}" );
        const RiJson *ll = links.Get ( "result" ) ? links.Get ( "result" )->Get ( "links" ) : NULL;
        bool listed = false;
        for ( size_t i = 0; ll && i < ll->items.size (); ++i ) if ( ll->items [i].GetString ( "ip", "" ) == s_target ) listed = true;
        FAILIF ( !listed, "links.list misses InterNIC: %s", RiJsonWrite ( links ).c_str () );
        RiJson none = Run ( "links.list", "{\"filter\":\"no such name at all\"}" );
        FAILIF ( none.Get ( "result" )->GetInt ( "count", -1 ) != 0, "links.list filter: %s", RiJsonWrite ( none ).c_str () );

        s_cursor = (long long) RiEventsSince ( 0 ).Get ( "next" )->number;
        snprintf ( buf, sizeof ( buf ), "{\"ip\":\"%s\",\"hops\":1}", IP_INTERNIC );
        RiJson c = Run ( "connection.connect", buf );
        FAILIF ( !c.GetBool ( "ok", false ), "connect: %s", RiJsonWrite ( c ).c_str () );
        const RiJson *cr = c.Get ( "result" );
        FAILIF ( cr->GetString ( "computer", "" ) != target->name || cr->GetString ( "ip", "" ) != s_target, "connect result: %s", RiJsonWrite ( c ).c_str () );
        const RiJson *route = cr->Get ( "route" );
        FAILIF ( !route || route->items.size () < 2 || route->items [0].string != p->localhost || route->items.back ().string != s_target,
                 "connect route: %s", RiJsonWrite ( c ).c_str () );
        FAILIF ( !p->IsConnected () || s_target != p->remotehost, "the game is not connected to %s", s_target.c_str () );
        FAILIF ( Code ( Run ( "connection.connect", buf ) ) != "already_connected", "second connect not refused" );

        RiJson st = Run ( "connection.state" );
        const RiJson *sr = st.Get ( "result" );
        FAILIF ( !sr || !sr->GetBool ( "connected", false ) || sr->GetString ( "ip", "" ) != s_target, "connection.state: %s", RiJsonWrite ( st ).c_str () );
        FAILIF ( sr->GetInt ( "hops", -1 ) != (int) route->items.size () - 2, "connection.state hops: %s", RiJsonWrite ( st ).c_str () );

        RiJson sc = Run ( "remote.screen" );
        const RiJson *scr = sc.Get ( "result" );
        FAILIF ( !scr || scr->GetString ( "computer", "" ) != target->name || scr->GetInt ( "screen", -1 ) < 0 || scr->GetInt ( "type", -1 ) < 0,
                 "remote.screen: %s", RiJsonWrite ( sc ).c_str () );

        RiJson files = Run ( "remote.files" );
        FAILIF ( !files.GetBool ( "ok", false ), "remote.files: %s", RiJsonWrite ( files ).c_str () );
        const RiJson *rows = files.Get ( "result" )->Get ( "rows" );
        // the same rows as the text bot's "files" (one line per row)
        std::string viaBot = RiBotExecute ( "files" );
        int botRows = 0;
        for ( size_t at = viaBot.find ( "row=" ); at != std::string::npos; at = viaBot.find ( "row=", at + 1 ) ) ++botRows;
        FAILIF ( !rows || (int) rows->items.size () != botRows, "remote.files has %d rows, bot files %d: %s / %s",
                 rows ? (int) rows->items.size () : -1, botRows, RiJsonWrite ( files ).c_str (), viaBot.c_str () );
        for ( size_t i = 0; i < rows->items.size (); ++i )
            FAILIF ( rows->items [i].GetInt ( "row", -1 ) != (int) i, "remote.files row %d numbered %d", (int) i, rows->items [i].GetInt ( "row", -1 ) );
        int smokeFiles = 0;
        for ( size_t i = 0; i < rows->items.size (); ++i ) {
            const RiJson &row = rows->items [i];
            if ( row.GetBool ( "free", true ) || row.GetString ( "title", "" ).compare ( 0, 9, "ri-smoke-" ) != 0 ) continue;
            ++smokeFiles;
            snprintf ( buf, sizeof ( buf ), "row=%d|%d|%s|", row.GetInt ( "row", -1 ), row.GetInt ( "index", -1 ), row.GetString ( "title", "" ).c_str () );
            FAILIF ( viaBot.find ( buf ) == std::string::npos, "bot files has no '%s': %s", buf, viaBot.c_str () );
            FAILIF ( i == 0 || !rows->items [i - 1].GetBool ( "free", false ), "no free row before %s: %s", buf, RiJsonWrite ( files ).c_str () );
        }
        FAILIF ( smokeFiles != 2, "remote.files lists %d of the 2 smoke files: %s", smokeFiles, RiJsonWrite ( files ).c_str () );

        RiJson logs = Run ( "remote.logs" );
        FAILIF ( !logs.GetBool ( "ok", false ), "remote.logs: %s", RiJsonWrite ( logs ).c_str () );
        int valid = 0;
        for ( int i = 0; i < target->logbank.logs.Size (); ++i ) if ( target->logbank.logs.ValidIndex ( i ) && target->logbank.logs.GetData ( i ) ) ++valid;
        FAILIF ( logs.Get ( "result" )->GetInt ( "count", -1 ) != valid, "remote.logs count != %d: %s", valid, RiJsonWrite ( logs ).c_str () );

        // the text bot reaches the same commands
        std::string viaCmd = RiBotExecute ( "cmd connection.state" );
        FAILIF ( viaCmd.find ( "\"ok\":true" ) == std::string::npos || viaCmd.find ( s_target ) == std::string::npos, "bot cmd connection.state: %s", viaCmd.c_str () );
        RiSmokeLog ( "cmdconnection: connected to %s via %d hop(s), screen %d (%s), %d file rows, %d logs", target->name.c_str (),
                     sr->GetInt ( "hops", 0 ), scr->GetInt ( "screen", -1 ), scr->GetString ( "kind", "" ).c_str (), botRows, valid );
        return 300;
    }
    if ( stage == 1 ) {
        std::string seen;
        FAILIF ( !HasChange ( s_cursor, s_target, true, seen ), "no connection.changed to %s: %s", s_target.c_str (), seen.c_str () );
        s_cursor = (long long) RiEventsSince ( s_cursor ).Get ( "next" )->number;

        RiJson d = Run ( "connection.disconnect" );
        FAILIF ( !d.GetBool ( "ok", false ) || d.Get ( "result" )->GetString ( "ip", "" ) != s_target, "disconnect: %s", RiJsonWrite ( d ).c_str () );
        FAILIF ( p->IsConnected (), "the game is still connected after connection.disconnect" );
        RiJson st = Run ( "connection.state" );
        FAILIF ( st.Get ( "result" )->GetBool ( "connected", true ), "connection.state after disconnect: %s", RiJsonWrite ( st ).c_str () );
        FAILIF ( Code ( Run ( "connection.disconnect" ) ) != "not_connected", "second disconnect not refused" );
        FAILIF ( Code ( Run ( "remote.files" ) ) != "not_connected", "remote.files after disconnect not refused" );
        return 300;
    }
    if ( stage == 2 ) {
        std::string seen;
        FAILIF ( !HasChange ( s_cursor, s_target, false, seen ), "no connection.changed (disconnected): %s", seen.c_str () );
        // a hand-picked route, as the world map builds it
        snprintf ( buf, sizeof ( buf ), "{\"ip\":\"%s\",\"route\":[\"%s\"],\"hops\":1}", s_target.c_str (), IP_UPLINKPUBLICACCESSSERVER );
        FAILIF ( Code ( Run ( "connection.connect", buf ) ) != "bad_args", "route with hops not refused" );
        snprintf ( buf, sizeof ( buf ), "{\"ip\":\"%s\",\"route\":[\"%s\",\"%s\"]}", s_target.c_str (), IP_UPLINKPUBLICACCESSSERVER, IP_UPLINKPUBLICACCESSSERVER );
        FAILIF ( Code ( Run ( "connection.connect", buf ) ) != "route_refused", "a repeated bounce not refused" );
        snprintf ( buf, sizeof ( buf ), "{\"ip\":\"%s\",\"route\":[7]}", s_target.c_str () );
        FAILIF ( Code ( Run ( "connection.connect", buf ) ) != "bad_args", "a number in the route not refused" );
        snprintf ( buf, sizeof ( buf ), "{\"ip\":\"%s\",\"route\":[\"%s\"]}", s_target.c_str (), IP_UPLINKPUBLICACCESSSERVER );
        RiJson r = Run ( "connection.connect", buf );
        FAILIF ( !r.GetBool ( "ok", false ), "connect through a route: %s", RiJsonWrite ( r ).c_str () );
        const RiJson *route = r.Get ( "result" )->Get ( "route" );
        bool through = false;
        for ( size_t i = 0; route && i < route->items.size (); ++i ) if ( route->items [i].string == IP_UPLINKPUBLICACCESSSERVER ) through = true;
        FAILIF ( !through || r.Get ( "result" )->GetInt ( "hops", 0 ) != 1, "route not used: %s", RiJsonWrite ( r ).c_str () );
        Run ( "connection.disconnect" );
        RiSmokeLog ( "cmdconnection: connect, route, state, screen, files, logs, disconnect and error codes OK" );

        // A trace that completes cuts the link from the remote end: connection.lost {reason traced}
        // and trace.ended {traced}. Force it: a disconnecting target, the trace one hop from done.
        Computer *target = ComputerAt ( s_target );
        FAILIF ( !target, "no computer at %s", s_target.c_str () );
        snprintf ( buf, sizeof ( buf ), "{\"ip\":\"%s\",\"hops\":1}", s_target.c_str () );
        FAILIF ( !Run ( "connection.connect", buf ).GetBool ( "ok", false ), "connect for the trace" );
        s_traceAction = target->traceaction;
        s_traceSpeed = target->tracespeed;
        target->traceaction = COMPUTER_TRACEACTION_DISCONNECT;
        if ( target->tracespeed < 0 ) target->tracespeed = 5;
        s_cursor = (long long) RiEventsSince ( 0 ).Get ( "next" )->number;
        p->GetConnection ()->BeginTrace ();
        RiEventsSince ( s_cursor );                     // the watcher sees the running trace (trace.started)
        p->GetConnection ()->traceprogress = p->GetConnection ()->GetSize () - 1;    // complete on the next world update (about once a game second)
        return 2500;
    }
    if ( stage == 3 ) {
        Computer *target = ComputerAt ( s_target );
        if ( target ) { target->traceaction = s_traceAction; target->tracespeed = s_traceSpeed; }
        FAILIF ( p->IsConnected (), "a completed trace left the agent connected to %s", Str ( p->remotehost ).c_str () );
        RiJson r = RiEventsSince ( s_cursor );
        std::string seen = RiJsonWrite ( r );
        const RiJson *events = r.Get ( "events" );
        int started = -1, lost = -1, ended = -1;
        for ( size_t i = 0; events && i < events->items.size (); ++i ) {
            const RiJson &e = events->items [i];
            const RiJson *d = e.Get ( "data" );
            std::string t = e.GetString ( "type", "" );
            if ( t == "trace.started" && started < 0 ) started = (int) i;
            if ( t == "connection.lost" && d && d->GetString ( "reason", "" ) == "traced" && d->GetString ( "ip", "" ) == s_target
                 && target && d->GetString ( "computer", "" ) == Str ( target->name ) ) lost = (int) i;
            if ( t == "trace.ended" && d && d->GetBool ( "traced", false ) ) ended = (int) i;
        }
        FAILIF ( started < 0, "no trace.started: %s", seen.c_str () );
        FAILIF ( lost < 0, "no connection.lost {reason traced} for %s: %s", s_target.c_str (), seen.c_str () );
        FAILIF ( ended < 0, "no trace.ended {traced true}: %s", seen.c_str () );
        // a disconnect of our own is no cut
        s_cursor = (long long) RiEventsSince ( 0 ).Get ( "next" )->number;
        snprintf ( buf, sizeof ( buf ), "{\"ip\":\"%s\",\"hops\":1}", s_target.c_str () );
        FAILIF ( !Run ( "connection.connect", buf ).GetBool ( "ok", false ), "connect after the trace" );
        Run ( "connection.disconnect" );
        r = RiEventsSince ( s_cursor );
        FAILIF ( RiJsonWrite ( r ).find ( "connection.lost" ) != std::string::npos, "connection.lost after a disconnect of our own: %s", RiJsonWrite ( r ).c_str () );
        RiSmokeLog ( "cmdconnection: a completed trace cuts the link with connection.lost {traced} and trace.ended {traced}" );
        return 0;
    }
    return 0;
}

const RiSmokeMode kMode = { "cmdconnection", Smoke_Stage, NULL, NULL, 0, NULL };
RI_REGISTER_SMOKE_MODE ( kMode );

}   // namespace

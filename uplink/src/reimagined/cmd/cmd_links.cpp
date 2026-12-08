// ReImagined: the links screens as commands (docs/reimagined/COMMANDS.md).
//   remote.links  the links screen shown (InterNIC's list of every server, a company's local links, the
//                 agent's own links): its rows after the screen's filter, optionally typing a new filter
//   link.add      the + button of a row: the address goes into the agent's links
//   link.delete   the delete button of a row on the agent's own links screen
// Each action scrolls the screen to the row and clicks the row's own button. Smoke mode "cmdlinks".

#include <stdio.h>
#include <string.h>
#include <string>

#include "eclipse.h"

#include "game/game.h"
#include "game/data/data.h"
#include "interface/interface.h"
#include "interface/scrollbox.h"
#include "interface/remoteinterface/remoteinterface.h"
#include "interface/remoteinterface/remoteinterfacescreen.h"
#include "interface/remoteinterface/linksscreen_interface.h"
#include "world/world.h"
#include "world/player.h"
#include "world/vlocation.h"
#include "world/computer/computer.h"
#include "world/computer/computerscreen/linksscreen.h"

#include "reimagined/cmd/cmd.h"

#include "mmgr.h"

namespace {

RemoteInterface *Remote ()
{
    return game && game->GetInterface () ? game->GetInterface ()->GetRemoteInterface () : NULL;
}

struct ScreenPeek : RemoteInterface
{
    static RemoteInterfaceScreen *Of ( RemoteInterface *ri ) { return ri ? ri->*( &ScreenPeek::screen ) : NULL; }
};

// The screen keeps its rows and scroll offset protected: read the rows, scroll through its own handler.
struct LinksPeek : LinksScreenInterface
{
    static LList <char *> *Rows ( LinksScreenInterface *s ) { return &( s->*( &LinksPeek::filteredlist ) ); }
    static int  Offset ()                                    { return baseoffset; }
    static int  OnScreen ()                                  { return NumLinksOnScreen (); }
    static void Scroll ( int value )                         { ScrollChange ( "linksscreen_scroll", value ); }
};

const char *TypeName ( int t )
{
    return t == LINKSSCREENTYPE_ALLLINKS ? "all" : t == LINKSSCREENTYPE_PLAYERLINKS ? "player" : t == LINKSSCREENTYPE_LOCALLINKS ? "local" : "none";
}

LinksScreenInterface *Shown ( RiCmdReply &reply, int &type )
{
    // Not connected is fine: the agent's own links are the gateway's screen.
    RemoteInterfaceScreen *ui = ScreenPeek::Of ( Remote () );
    if ( !ui || !ui->IsVisible () || ui->ScreenID () != SCREEN_LINKSSCREEN ) { reply.Fail ( "wrong_screen", "no links screen is shown" ); return NULL; }
    LinksScreenInterface *ls = (LinksScreenInterface *) ui;
    LinksScreen *cs = (LinksScreen *) ls->GetComputerScreen ();
    type = cs ? cs->SCREENTYPE : LINKSSCREENTYPE_NONE;
    return ls;
}

void Rows ( LinksScreenInterface *ls, int type, RiJson &out )
{
    Player *p = game->GetWorld ()->GetPlayer ();
    LList <char *> *rows = LinksPeek::Rows ( ls );
    RiJson items = RiJson::Array ();
    for ( int i = 0; i < rows->Size (); ++i ) {
        const char *ip = rows->ValidIndex ( i ) ? rows->GetData ( i ) : NULL;
        if ( !ip ) continue;
        VLocation *vl = game->GetWorld ()->GetVLocation ( ip );
        Computer *c = vl ? vl->GetComputer () : NULL;
        items.Push ( RiJson::Object ().Set ( "index", RiJson::Num ( i ) ).Set ( "ip", RiJson::Str ( ip ) )
                                      .Set ( "computer", RiJson::Str ( c ? c->name.str () : std::string () ) )
                                      .Set ( "known", RiJson::Bool ( p->HasLink ( ip ) ) ) );
    }
    Button *f = EclGetButton ( (char *) "linksscreen_filtertext" );
    out.Set ( "type", RiJson::Str ( TypeName ( type ) ) ).Set ( "filter", RiJson::Str ( f && f->caption ? f->caption : "" ) )
       .Set ( "count", RiJson::Num ( (double) items.items.size () ) ).Set ( "items", items );
}

// Index of 'ip' in the screen's rows, -1 if it is not listed.
int RowOf ( LinksScreenInterface *ls, const std::string &ip )
{
    LList <char *> *rows = LinksPeek::Rows ( ls );
    for ( int i = 0; i < rows->Size (); ++i ) if ( rows->ValidIndex ( i ) && rows->GetData ( i ) && ip == rows->GetData ( i ) ) return i;
    return -1;
}

// Scrolls the row onto the screen (as dragging the scroll bar does) and returns its button for 'prefix'.
std::string Aim ( int row, const char *prefix )
{
    ScrollBox *box = ScrollBox::GetScrollBox ( (char *) "linksscreen_scroll" );
    if ( box && ( row < LinksPeek::Offset () || row >= LinksPeek::Offset () + LinksPeek::OnScreen () ) ) {
        box->SetCurrentIndex ( row );
        LinksPeek::Scroll ( box->currentIndex );
    }
    char name [64];
    snprintf ( name, sizeof ( name ), "%s %d", prefix, row - LinksPeek::Offset () );
    return EclGetButton ( name ) ? name : "";
}

// ---- remote.links ----

bool Cmd_Links ( const RiJson &args, RiCmdReply &reply )
{
    int type;
    LinksScreenInterface *ls = Shown ( reply, type );
    if ( !ls ) return false;
    if ( args.Has ( "filter" ) ) {
        Button *f = EclGetButton ( (char *) "linksscreen_filtertext" );
        if ( !f ) return reply.Fail ( "not_ready", "this links screen has no filter box" );
        std::string filter = args.GetString ( "filter", "" );
        f->SetCaption ( filter.c_str () );                       // typing, then the Filter button
        Button *go = EclGetButton ( (char *) "linksscreen_filter" );
        if ( go ) go->MouseUp ();
        else ls->ApplyFilter ( filter.empty () ? NULL : filter.c_str () );
    }
    Rows ( ls, type, reply.result );
    return true;
}
RI_REGISTER_COMMAND ( "remote.links", Cmd_Links, "filter:string?", RI_CMD_NEEDS_GAME,
                      "The links screen shown: type (all/local/player), filter, items [{index, ip, computer, known}]; filter types into its filter box" );

// ---- link.add / link.delete ----

bool Cmd_Add ( const RiJson &args, RiCmdReply &reply )
{
    int type;
    LinksScreenInterface *ls = Shown ( reply, type );
    if ( !ls ) return false;
    if ( type == LINKSSCREENTYPE_PLAYERLINKS ) return reply.Fail ( "wrong_screen", "these are your own links already" );
    std::string ip = args.GetString ( "ip", "" );
    int row = RowOf ( ls, ip );
    if ( row < 0 ) return reply.Fail ( "no_link", "that address is not on this screen (see remote.links)" );
    Player *p = game->GetWorld ()->GetPlayer ();
    if ( p->HasLink ( ip.c_str () ) ) return reply.Fail ( "known", "already in your links" );
    std::string button = Aim ( row, "linksscreen_addlink" );
    if ( button.empty () ) return reply.Fail ( "not_ready", "the row is not on screen" );
    EclGetButton ( (char *) button.c_str () )->MouseUp ();
    if ( !p->HasLink ( ip.c_str () ) ) return reply.Fail ( "refused", "the link was not added" );
    reply.result.Set ( "ip", RiJson::Str ( ip ) ).Set ( "added", RiJson::Bool ( true ) );
    return true;
}
RI_REGISTER_COMMAND ( "link.add", Cmd_Add, "ip:string", RI_CMD_NEEDS_GAME | RI_CMD_ACTION,
                      "Add a row of the links screen shown to your links, as its + button does" );

bool Cmd_Delete ( const RiJson &args, RiCmdReply &reply )
{
    int type;
    LinksScreenInterface *ls = Shown ( reply, type );
    if ( !ls ) return false;
    if ( type != LINKSSCREENTYPE_PLAYERLINKS ) return reply.Fail ( "wrong_screen", "open your own links screen first" );
    std::string ip = args.GetString ( "ip", "" );
    int row = RowOf ( ls, ip );
    if ( row < 0 ) return reply.Fail ( "no_link", "that address is not on this screen (see remote.links)" );
    if ( ip == IP_INTERNIC ) return reply.Fail ( "protected", "InterNIC cannot be removed from your links" );
    std::string button = Aim ( row, "linksscreen_deletelink" );
    if ( button.empty () ) return reply.Fail ( "not_ready", "the row is not on screen" );
    EclGetButton ( (char *) button.c_str () )->MouseUp ();
    Player *p = game->GetWorld ()->GetPlayer ();
    if ( p->HasLink ( ip.c_str () ) ) return reply.Fail ( "refused", "the link was not removed" );
    reply.result.Set ( "ip", RiJson::Str ( ip ) ).Set ( "deleted", RiJson::Bool ( true ) );
    return true;
}
RI_REGISTER_COMMAND ( "link.delete", Cmd_Delete, "ip:string", RI_CMD_NEEDS_GAME | RI_CMD_ACTION,
                      "Remove a link on your own links screen, as its delete button does (not InterNIC)" );

}   // namespace

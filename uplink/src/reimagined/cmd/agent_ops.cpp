// ReImagined: agent actions shared by the game commands and the text bot (agent_ops.h).

#include <math.h>
#include <string.h>
#include <string>
#include <vector>

#include "vanbakel.h"
#include "taskwrapper.h"

#include "game/game.h"
#include "game/data/data.h"
#include "interface/interface.h"
#include "interface/taskmanager/taskmanager.h"
#include "world/world.h"
#include "world/person.h"
#include "world/player.h"
#include "world/message.h"
#include "world/computer/databank.h"
#include "world/computer/gateway.h"
#include "world/company/sale.h"
#include "world/company/companyuplink.h"
#include "world/company/mission.h"

#include "reimagined/cmd/agent_ops.h"
#include "reimagined/cmd/cmd.h"
#include "reimagined/location/locbonus.h"
#include "reimagined/opening/opening.h"

#include "mmgr.h"

namespace {

// NULL unless an agent is logged in; never asserts (also called halfway through a load).
Player *ThePlayer ()
{
    if ( !RiCmdInSession () ) return NULL;                 // running or paused in the game
    BTree <Person *> *node = game->GetWorld ()->people.LookupTree ( "PLAYER" );
    return node && node->data ? (Player *) node->data : NULL;
}

CompanyUplink *Shop ()
{
    char name [] = "Uplink";
    return (CompanyUplink *) game->GetWorld ()->GetCompany ( name );
}

// A writable copy of a string, for the engine's char * parameters (they copy what they are given).
struct CStr
{
    std::vector<char> buf;
    explicit CStr ( const std::string &s ) : buf ( s.begin (), s.end () ) { buf.push_back ( 0 ); }
    char *get () { return &buf [0]; }
};

}   // namespace

const char *RiSoftwareTypeName ( int type )
{
    switch ( type ) {
        case SOFTWARETYPE_FILEUTIL:   return "fileutil";
        case SOFTWARETYPE_HWDRIVER:   return "hwdriver";
        case SOFTWARETYPE_SECURITY:   return "security";
        case SOFTWARETYPE_CRACKERS:   return "crackers";
        case SOFTWARETYPE_BYPASSER:   return "bypasser";
        case SOFTWARETYPE_LANTOOL:    return "lantool";
        case SOFTWARETYPE_HUDUPGRADE: return "hudupgrade";
        case SOFTWARETYPE_OTHER:      return "other";
        default:                      return "none";
    }
}

bool RiAgentSoftware ( std::vector<RiSoftwareItem> &out, int *memoryTotal, int *memoryUsed )
{
    out.clear ();
    Player *p = ThePlayer ();
    if ( !p ) return false;
    DataBank *bank = &p->gateway.databank;
    int used = 0;
    for ( int i = 0; i < bank->GetDataSize (); ++i ) {
        Data *d = bank->GetDataFile ( i );
        if ( !d ) continue;
        RiSoftwareItem it;
        it.index = i;
        it.title = d->title;
        it.version = d->version;
        it.size = d->size;
        it.program = d->TYPE == DATATYPE_PROGRAM;
        it.softwareType = d->softwareTYPE;
        it.encrypted = d->encrypted;
        it.compressed = d->compressed;
        it.slot = bank->GetMemoryIndex ( i );
        used += d->size;
        out.push_back ( it );
    }
    if ( memoryTotal ) *memoryTotal = bank->GetSize ();
    if ( memoryUsed ) *memoryUsed = used;
    return true;
}

RiRunResult RiAgentRunSoftware ( const std::string &title, float version, float &ran, int *pid )
{
    Player *p = ThePlayer ();
    if ( !p || !game->GetInterface () || !game->GetInterface ()->GetTaskManager () ) return RI_RUN_NO_GAME;
    DataBank *bank = &p->gateway.databank;
    int best = -1;
    bool dataOnly = false;
    for ( int i = 0; i < bank->GetDataSize (); ++i ) {
        Data *d = bank->GetDataFile ( i );
        if ( !d || title != d->title ) continue;
        if ( d->TYPE != DATATYPE_PROGRAM ) { dataOnly = true; continue; }
        if ( version > 0 && fabs ( d->version - version ) > 0.05f ) continue;
        if ( best < 0 || d->version > bank->GetDataFile ( best )->version ) best = i;
    }
    if ( best < 0 ) return dataOnly ? RI_RUN_NOT_PROGRAM : RI_RUN_NOT_OWNED;
    Data *d = bank->GetDataFile ( best );
    ran = d->version;
    CStr name ( d->title.str () );
    std::vector<int> before;
    for ( int i = 0; i < SvbNumTasks (); ++i ) if ( SvbGetTaskWrapperAtIndex ( i ) ) before.push_back ( SvbGetTaskWrapperAtIndex ( i )->pid );
    game->GetInterface ()->GetTaskManager ()->RunSoftware ( name.get (), ran );
    for ( int i = 0; i < SvbNumTasks (); ++i ) {
        TaskWrapper *w = SvbGetTaskWrapperAtIndex ( i );
        if ( !w ) continue;
        bool old = false;
        for ( size_t k = 0; k < before.size () && !old; ++k ) old = before [k] == w->pid;
        if ( !old ) { if ( pid ) *pid = w->pid; return RI_RUN_OK; }
    }
    return RI_RUN_REFUSED;
}

bool RiShopItems ( std::vector<RiShopItem> &out )
{
    out.clear ();
    Player *p = ThePlayer ();
    CompanyUplink *cu = p ? Shop () : NULL;
    if ( !cu ) return false;
    for ( int i = 0; cu->GetSWSale ( i ); ++i ) {
        Sale *s = cu->GetSWSale ( i );
        RiShopItem it;
        it.title = s->title;
        it.softwareType = s->swhwTYPE;
        it.owned = p->gateway.databank.GetData ( s->title ) != NULL;
        // version 0 is a placeholder; the shop screen starts at 1
        for ( int v = 1; s->GetVersion ( v ); ++v ) {
            SaleVersion *sv = s->GetVersion ( v );
            RiShopVersion rv = { sv->data, RiLocScaleI ( "shop_software", sv->cost ), sv->size };
            it.versions.push_back ( rv );
        }
        out.push_back ( it );
    }
    return true;
}

RiBuyResult RiShopBuy ( const std::string &title, int &version, int &cost, std::string &why )
{
    Player *p = ThePlayer ();
    CompanyUplink *cu = p ? Shop () : NULL;
    if ( !cu ) { why = "no game running"; return RI_BUY_NO_GAME; }
    Sale *sale = NULL;
    for ( int i = 0; cu->GetSWSale ( i ); ++i )
        if ( title == cu->GetSWSale ( i )->title ) { sale = cu->GetSWSale ( i ); break; }
    if ( !sale ) { why = "'" + title + "' is not on sale (see shop.list)"; return RI_BUY_NOT_FOR_SALE; }
    SaleVersion *sv = NULL;
    for ( int v = 1; sale->GetVersion ( v ); ++v )
        if ( version <= 0 || sale->GetVersion ( v )->data == version ) { sv = sale->GetVersion ( v ); break; }
    if ( !sv ) { why = "that version of '" + title + "' is not on sale (see shop.list)"; return RI_BUY_NOT_FOR_SALE; }
    version = sv->data;
    cost = RiLocScaleI ( "shop_software", sv->cost );

    // The checks and the order of SWSalesScreenInterface::AcceptClick.
    Gateway &gw = p->gateway;
    bool hud = sale->swhwTYPE == SOFTWARETYPE_HUDUPGRADE;
    int hudFlag = 0;
    if ( hud ) {
        if      ( strcmp ( sale->title, "HUD_MapShowTrace" ) == 0 )       hudFlag = HUDUPGRADE_MAPSHOWSTRACE;
        else if ( strcmp ( sale->title, "HUD_ConnectionAnalysis" ) == 0 ) hudFlag = HUDUPGRADE_CONNECTIONANALYSIS;
        else if ( strcmp ( sale->title, "HUD_IRC-Client" ) == 0 )         hudFlag = HUDUPGRADE_IRCCLIENT;
        else if ( strcmp ( sale->title, "HUD_LANView" ) == 0 )            hudFlag = HUDUPGRADE_LANVIEW;
        else { why = "unknown HUD upgrade '" + title + "'"; return RI_BUY_NOT_FOR_SALE; }
    }
    Data *newsw = new Data ();
    newsw->SetTitle ( sale->title );
    newsw->SetDetails ( DATATYPE_PROGRAM, sv->size, 0, 0, (float) sv->data, sale->swhwTYPE );
    int memoryindex = gw.databank.FindValidPlacement ( newsw );
    if ( memoryindex == -1 && !hud ) { delete newsw; why = "not enough gateway memory"; return RI_BUY_NO_MEMORY; }
    if ( p->GetBalance () < cost ) { delete newsw; why = "not enough credits"; return RI_BUY_NO_MONEY; }
    if ( sale->swhwTYPE == SOFTWARETYPE_BYPASSER && !gw.HasHUDUpgrade ( HUDUPGRADE_CONNECTIONANALYSIS ) ) {
        delete newsw; why = "bypassers need HUD_ConnectionAnalysis"; return RI_BUY_NEEDS_UPGRADE;
    }
    if ( sale->swhwTYPE == SOFTWARETYPE_LANTOOL && !gw.HasHUDUpgrade ( HUDUPGRADE_LANVIEW ) ) {
        delete newsw; why = "LAN tools need HUD_LANView"; return RI_BUY_NEEDS_UPGRADE;
    }
    if ( hud ) { delete newsw; gw.GiveHUDUpgrade ( hudFlag ); }     // the Purchase button leaks it; we do not
    else gw.databank.PutData ( newsw, memoryindex );
    char reason [] = "Uplink Corporation Software sales";
    p->ChangeBalance ( -cost, reason );
    RiOpeningOnSoftwarePurchase ();
    return RI_BUY_OK;
}

RiReplyResult RiMissionReply ( int index, const std::string &attach, int &paid, std::string &employer )
{
    paid = 0;
    Player *p = ThePlayer ();
    if ( !p ) return RI_REPLY_NO_GAME;
    if ( !p->missions.ValidIndex ( index ) || !p->missions.GetData ( index ) ) return RI_REPLY_NO_MISSION;
    Mission *m = p->missions.GetData ( index );
    employer = m->employer;
    Person *contact = game->GetWorld ()->GetPerson ( m->contact );
    if ( !contact ) return RI_REPLY_NO_CONTACT;

    Data *file = NULL;
    if ( !attach.empty () ) {
        DataBank *db = &p->gateway.databank;
        for ( int i = 0; i < db->GetDataSize () && !file; ++i )
            if ( db->GetDataFile ( i ) && attach == db->GetDataFile ( i )->title ) file = db->GetDataFile ( i );
        if ( !file ) return RI_REPLY_NOT_OWNED;
    }

    // As SendMailInterface::SendClick builds it.
    Message *msg = new Message ();
    CStr to ( m->contact.str () ), subject ( std::string ( "Re: " ) + m->description.str () ), body ( m->description.str () );
    char from [] = "PLAYER";
    msg->SetTo ( to.get () );
    msg->SetFrom ( from );
    msg->SetSubject ( subject.get () );
    msg->SetBody ( body.get () );
    if ( file ) msg->AttachData ( new Data ( file ) );

    int before = p->GetBalance ();
    msg->Send ();                                   // the message now belongs to the contact (or the mail server)

    // The contact reads its mail now, with the code World::Update runs for every person each tick.
    contact = game->GetWorld ()->GetPerson ( to.get () );
    for ( int guard = contact ? contact->messages.Size () : 0; guard > 0 && contact->messages.Size () > 0; --guard )
        contact->Person::Update ();

    paid = p->GetBalance () - before;
    // Done = the mission left the list (compared by address only; m is not read again, it may be deleted).
    for ( int k = 0; k < p->missions.Size (); ++k )
        if ( p->missions.ValidIndex ( k ) && p->missions.GetData ( k ) == m ) return RI_REPLY_NOT_ACCEPTED;
    return RI_REPLY_OK;
}

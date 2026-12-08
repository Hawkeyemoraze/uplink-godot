// ReImagined: agent actions shared by the game commands and the text bot (agent_ops.h).

#include <algorithm>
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

// The gateway file to attach: data index 'file' when given (its title must match a non-empty
// 'title'), else the copy titled 'title' with the least encryption (an encrypted and a decrypted
// copy share the title; the employer wants it decrypted and uncompressed), first in memory on a tie.
static Data *GatewayFile ( Player *p, const std::string &title, int file = -1 )
{
    DataBank *db = &p->gateway.databank;
    if ( file >= 0 ) {
        Data *d = file < db->GetDataSize () ? db->GetDataFile ( file ) : NULL;
        return d && ( title.empty () || title == d->title ) ? d : NULL;
    }
    Data *best = NULL;
    for ( int i = 0; i < db->GetDataSize (); ++i ) {
        Data *d = db->GetDataFile ( i );
        if ( d && title == d->title && ( !best || d->encrypted < best->encrypted
                                         || ( d->encrypted == best->encrypted && d->compressed < best->compressed ) ) ) best = d;
    }
    return best;
}

RiMailResult RiMailSend ( const std::string &toIn, const std::string &subjectIn, const std::string &bodyIn,
                          const std::string &attach, RiMailOutcome &out, int fileIndex )
{
    out = RiMailOutcome ();
    Player *p = ThePlayer ();
    if ( !p ) return RI_MAIL_NO_GAME;
    std::string to = toIn;
    if ( to.size () >= SIZE_PERSON_NAME ) to.resize ( SIZE_PERSON_NAME - 1 );     // as SendClick cuts the To box
    if ( to.empty () ) return RI_MAIL_NO_TO;
    Data *file = NULL;
    if ( ( !attach.empty () || fileIndex >= 0 ) && !( file = GatewayFile ( p, attach, fileIndex ) ) ) return RI_MAIL_NOT_OWNED;

    std::vector<Message *> inbox;
    for ( int i = 0; i < p->messages.Size (); ++i ) inbox.push_back ( p->messages.ValidIndex ( i ) ? p->messages.GetData ( i ) : NULL );
    std::vector<Mission *> missions;
    for ( int i = 0; i < p->missions.Size (); ++i ) missions.push_back ( p->missions.ValidIndex ( i ) ? p->missions.GetData ( i ) : NULL );

    // As SendMailInterface::SendClick builds it.
    Message *msg = new Message ();
    CStr cto ( to ), subject ( subjectIn ), body ( bodyIn );
    char from [] = "PLAYER";
    msg->SetTo ( cto.get () );
    msg->SetFrom ( from );
    msg->SetSubject ( subject.get () );
    msg->SetBody ( body.get () );
    if ( file ) msg->AttachData ( new Data ( file ) );

    int before = p->GetBalance ();
    msg->Send ();                                   // the message now belongs to the recipient (or the mail server)

    // The recipient reads its mail now, with the code World::Update runs for every person each tick.
    Person *contact = game->GetWorld ()->GetPerson ( cto.get () );
    if ( contact && contact != p )
        for ( int guard = contact->messages.Size (); guard > 0 && contact->messages.Size () > 0; --guard )
            contact->Person::Update ();

    out.paid = p->GetBalance () - before;
    out.delivered = true;
    for ( int i = 0; i < p->messages.Size (); ++i ) {
        Message *m = p->messages.ValidIndex ( i ) ? p->messages.GetData ( i ) : NULL;
        if ( !m || std::find ( inbox.begin (), inbox.end (), m ) != inbox.end () ) continue;
        out.replies.push_back ( i );
        if ( strcmp ( m->from, "MAIL SERVER" ) == 0 ) out.delivered = false;
    }
    for ( size_t k = 0; k < missions.size (); ++k ) {
        if ( !missions [k] ) continue;
        bool still = false;
        for ( int i = 0; i < p->missions.Size () && !still; ++i ) still = p->missions.ValidIndex ( i ) && p->missions.GetData ( i ) == missions [k];
        if ( !still ) out.missionsDone.push_back ( (int) k );
    }
    for ( int i = 0; i < p->missions.Size (); ++i ) {
        Mission *m = p->missions.ValidIndex ( i ) ? p->missions.GetData ( i ) : NULL;
        if ( m && std::find ( missions.begin (), missions.end (), m ) == missions.end () ) out.missionsNew.push_back ( i );
    }
    return RI_MAIL_OK;
}

RiReplyResult RiMissionReply ( int index, const std::string &attach, int &paid, std::string &employer, const std::string &text, int file )
{
    paid = 0;
    Player *p = ThePlayer ();
    if ( !p ) return RI_REPLY_NO_GAME;
    if ( !p->missions.ValidIndex ( index ) || !p->missions.GetData ( index ) ) return RI_REPLY_NO_MISSION;
    Mission *m = p->missions.GetData ( index );
    employer = m->employer;
    if ( !game->GetWorld ()->GetPerson ( m->contact ) ) return RI_REPLY_NO_CONTACT;
    if ( ( !attach.empty () || file >= 0 ) && !GatewayFile ( p, attach, file ) ) return RI_REPLY_NOT_OWNED;

    // The employer recognises the job by its description in the body (Person::Update).
    std::string description = m->description.str (), body = description;
    if ( !text.empty () ) body = text.find ( description ) != std::string::npos ? text : description + "\n\n" + text;
    RiMailOutcome out;
    if ( RiMailSend ( m->contact.str (), "Re: " + description, body, attach, out, file ) != RI_MAIL_OK ) return RI_REPLY_NO_GAME;
    paid = out.paid;
    // Done = the mission left the list.
    for ( size_t k = 0; k < out.missionsDone.size (); ++k ) if ( out.missionsDone [k] == index ) return RI_REPLY_OK;
    return RI_REPLY_NOT_ACCEPTED;
}

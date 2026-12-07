// ReImagined (F-MAIL): RiCorrespHost for the real game, the Message::Send hook,
// the correspondence actions and the save block. See corresp_game.h.

#include "stdafx.h"

#include <string>

#include "app/app.h"
#include "app/globals.h"
#include "game/game.h"
#include "game/data/data.h"

#include "world/world.h"
#include "world/player.h"
#include "world/person.h"
#include "world/message.h"
#include "world/vlocation.h"
#include "world/computer/computer.h"
#include "world/computer/databank.h"
#include "world/computer/recordbank.h"
#include "world/generator/worldgenerator.h"

#include "reimagined/cond/cond_game.h"
#include "reimagined/core/saveext.h"
#include "reimagined/corresp/corresp.h"
#include "reimagined/corresp/corresp_game.h"
#include "reimagined/corresp/mailtemplate.h"
#include "reimagined/data/gamedata.h"
#include "reimagined/localization/localization.h"
#include "reimagined/story/actions.h"

#include "mmgr.h"

namespace {

char *Ch ( const std::string &s ) { return (char *) s.c_str (); }

bool HaveWorld () { return game && game->GetWorld () && game->GetWorld ()->people.LookupTree ( "PLAYER" ); }

struct GameHost : RiCorrespHost
{
    long long Now () { return RiCondGameNow (); }

    std::string Text ( const char *key, const char *english ) { return UT ( key, english ); }

    int PersonStatus ( const std::string &address )
    {
        Person *p = HaveWorld () ? game->GetWorld ()->GetPerson ( Ch ( address ) ) : NULL;
        return p ? p->GetStatus () : PERSON_STATUS_NONE;
    }

    void Deliver ( const RiBuiltMail &mail )
    {
        if ( !HaveWorld () ) return;
        const RiContactDef *c = RiContactByAddress ( mail.from );
        if ( c ) RiCorrespEnsurePerson ( c->id );

        Message *msg = new Message ();
        msg->SetTo ( (char *) "PLAYER" );
        msg->SetFrom ( Ch ( mail.from ) );
        msg->SetSubject ( Ch ( RiUtf8ToLatin1 ( mail.subject ) ) );
        msg->SetBody ( Ch ( RiUtf8ToLatin1 ( mail.body ) ) );

        for ( size_t i = 0; i < mail.links.size (); ++i ) {
            Computer *comp = RiCondFindComputer ( mail.links [i] );
            if ( comp ) msg->GiveLink ( comp->ip );
            else printf ( "ReImagined corresp: mail \"%s\": no computer \"%s\" for give_link\n", mail.subject.c_str (), mail.links [i].c_str () );
        }
        for ( size_t i = 0; i < mail.codes.size (); ++i ) {
            Computer *comp = RiCondFindComputer ( mail.codes [i].first );
            Record *rec = RiCondFindRecord ( comp, mail.codes [i].second );
            char *password = rec ? rec->GetField ( RECORDBANK_PASSWORD ) : NULL;
            if ( !comp || !password ) { printf ( "ReImagined corresp: mail \"%s\": no account \"%s\" on \"%s\" for give_code\n", mail.subject.c_str (), mail.codes [i].second.c_str (), mail.codes [i].first.c_str () ); continue; }
            char code [256];
            Computer::GenerateAccessCode ( Ch ( mail.codes [i].second ), password, code, sizeof ( code ) );
            msg->GiveCode ( comp->ip, code );
            msg->GiveLink ( comp->ip );
        }
        if ( mail.hasAttachment ) {
            Data *data = new Data ();
            std::string title = mail.attachTitle.substr ( 0, SIZE_DATA_TITLE - 1 );
            data->SetTitle ( Ch ( title ) );
            if ( mail.attachProgram ) data->SetDetails ( DATATYPE_PROGRAM, mail.attachSize, mail.attachEncrypted, 0, (float) mail.attachVersion, SOFTWARETYPE_OTHER );
            else                      data->SetDetails ( DATATYPE_DATA, mail.attachSize, mail.attachEncrypted, 0 );
            msg->AttachData ( data );
        }
        msg->Send ();
    }

    void Ring ( const RiContactDef &contact, const std::string & )
    {
        if ( !HaveWorld () ) return;
        RiCorrespEnsurePerson ( contact.id );
        RiCorrespOpenPhone ( contact.id );
    }
};

GameHost g_host;
bool     g_loaded = false;

void ContactsFileFn ( const RiJson &root, const std::string &source, int, void * ) { RiCorrespAddFromJson ( root, source ); }

// ---- actions ---------------------------------------------------------------------------

void A_Mail ( const RiJson &a, RiActionContext &ctx ) { RiCorrespSendMail ( a, ctx ); }

void A_Call ( const RiJson &a, RiActionContext &ctx )
{
    std::string dialogue = RiActionArg ( a, "dialogue", ctx );
    const RiDialogueDef *d = RiDialogueFind ( dialogue );
    std::string contact = a.IsObject () && a.Has ( "contact" ) ? RiActionArg ( a, "contact", ctx ) : d ? d->contact : "";
    const RiContactDef *c = RiContactFind ( contact );
    if ( !d || !c ) { printf ( "DATA : %s: action \"call\": unknown dialogue \"%s\" or contact \"%s\"\n", ctx.source.c_str (), dialogue.c_str (), contact.c_str () ); return; }
    RiCorrespSetKnown ( c->id, true );
    RiCorrespSetPendingCall ( c->id, d->id );
    RiCorrespGetHost ()->Ring ( *c, d->id );
}

void A_KnowContact ( const RiJson &a, RiActionContext &ctx )
{
    std::string id = RiActionArg ( a, "contact", ctx );
    if ( !RiContactFind ( id ) ) { printf ( "DATA : %s: action \"know_contact\": unknown contact \"%s\"\n", ctx.source.c_str (), id.c_str () ); return; }
    RiCorrespSetKnown ( id, true );
    RiCorrespEnsurePerson ( id );
}

void A_Hostile ( const RiJson &a, RiActionContext &ctx )
{
    RiCorrespSetHostile ( RiActionArg ( a, "contact", ctx ), !a.IsObject () || a.GetBool ( "value", true ) );
}

RI_REGISTER_ACTION ( "mail", A_Mail );
RI_REGISTER_ACTION ( "call", A_Call );
RI_REGISTER_ACTION ( "know_contact", A_KnowContact );
RI_REGISTER_ACTION ( "hostile", A_Hostile );

// ---- save --------------------------------------------------------------------------------

void Corresp_Save  ( FILE *f )          { RiCorrespStateSave ( f ); }
bool Corresp_Load  ( FILE *f, int v )   { return RiCorrespStateLoad ( f, v ); }
void Corresp_Reset ()                   { RiCorrespStateReset (); }

RI_REGISTER_SAVE_EXTENSION ( "CORRESP.state", RI_CORRESP_SAVE_VERSION, Corresp_Save, Corresp_Load, Corresp_Reset );

} // namespace


void RiCorrespLoadData ()
{
    RiCorrespSetHost ( &g_host );
    if ( g_loaded ) return;
    g_loaded = true;
    RiCorrespClearDefs ();
    RiForEachDataFile ( "data/contacts/", ContactsFileFn, NULL );
}

Person *RiCorrespEnsurePerson ( const std::string &contactid )
{
    const RiContactDef *c = RiContactFind ( contactid );
    if ( !c || !HaveWorld () ) return NULL;
    World *world = game->GetWorld ();
    Person *p = world->GetPerson ( Ch ( c->address ) );
    if ( p ) return p;

    // Like the vanilla "internal@Company.net" contacts: a Person who only exists to get mail.
    p = world->CreatePerson ( Ch ( c->address ), (char *) IP_UPLINKINTERNALSERVICES );
    p->SetIsTargetable ( false );
    p->SetPhotoIndex ( c->photo );
    p->SetVoiceIndex ( c->voice > 0 ? c->voice : 1 );
    if ( c->phone == "auto" ) {
        // The phone system belongs to a company named after its owner (as GeneratePersonalComputer does it).
        if ( c->address.size () < SIZE_COMPANY_NAME && !world->GetCompany ( Ch ( c->address ) ) ) world->CreateCompany ( Ch ( c->address ) );
        Computer *phone = world->GetCompany ( Ch ( c->address ) ) ? WorldGenerator::GenerateVoicePhoneSystem ( Ch ( c->address ) ) : NULL;
        if ( phone ) p->SetPhoneNumber ( phone->ip );		// ReImagined: RiString
    }
    else if ( !c->phone.empty () && c->phone.size () < SIZE_VLOCATION_IP ) p->SetPhoneNumber ( Ch ( c->phone ) );
    return p;
}

bool RiCorrespOnSend ( Message *msg )
{
    if ( !msg || strcmp ( msg->from, "PLAYER" ) != 0 || !HaveWorld () ) return false;
    if ( !RiContactByAddress ( msg->to.str () ) ) return false;

    RiOutgoingMail mail;
    mail.to = msg->to;
    mail.subject = msg->GetSubject () ? msg->GetSubject () : "";
    mail.body = msg->GetBody () ? msg->GetBody () : "";
    Data *data = msg->GetData ();
    if ( data ) {
        mail.hasAttachment = true;
        mail.attachTitle = data->title;
        mail.attachEncrypted = data->encrypted;
    }
    if ( !RiCorrespOnPlayerMail ( mail ) ) return false;
    delete msg;                 // ours now; it never reaches a Person's inbox
    return true;
}

void RiCorrespUpdate ()
{
    if ( HaveWorld () ) RiCorrespTick ();
}

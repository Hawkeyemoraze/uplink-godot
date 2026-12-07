// ReImagined (phase 2, data-driven world): a plain-text description of computers and companies,
// one "key=value" line each, for comparing worlds. Bot command:
//
//   world describe <computer name>     one computer
//   world describe-company <name>      one company, its computers and its contact addresses
//   world describe-fixed               every company the vanilla generator makes by hand
//                                      (Player, Government, Uplink, ...) with all their computers
//   world vanilla                      which of those the last world built from data, which from code
//                                      (and, with RI_VANILLA_PROBE=1, the next rand () after each group)
//   world vanilla-snapshot             RI_VANILLA_PROBE=1 only: describe-all, describe-fixed and every person,
//                                      as they were right after the story companies (before the game ran)
//   world describe-all                 every company and computer (server templates, phase 2)
//   world templates                    the random-server templates and what the last world built from them
//   world template-parity [seeds=N] [kind ...]   templateparity.cpp
//   world lans                         the random-LAN data (landata.cpp) and what the last world built from it
//   world lan-parity [seeds=N] [part ...]        lanparity.cpp
//   world people                       the people and agent tables (data/people/) and what was built from them
//   world people-parity [seeds=N] [kind ...]     peopleparity.cpp
//   world describe-people              every person, record and bank account (comparing whole worlds by hand)
//
// tools/ci/vanilla-parity.sh compares "describe-fixed" for a world whose vanilla servers come from
// data against one where they come from the C++ generators (RI_VANILLA_FROM_CODE=1).
// Values that are random in both (passwords, positions, people) are found by running two seeds.

#include "stdafx.h"
#include <stdio.h>
#include <string.h>
#include <algorithm>
#include <string>
#include <vector>
#include "game/game.h"
#include "world/world.h"
#include "world/person.h"
#include "world/vlocation.h"
#include "world/company/company.h"
#include "world/computer/computer.h"
#include "app/serialise.h"
#include "world/computer/lancomputer.h"
#include "world/computer/databank.h"
#include "world/computer/logbank.h"
#include "world/computer/recordbank.h"
#include "world/computer/security.h"
#include "world/computer/securitysystem.h"
#include "world/computer/computerscreen/genericscreen.h"
#include "world/computer/computerscreen/messagescreen.h"
#include "world/computer/computerscreen/menuscreen.h"
#include "world/computer/computerscreen/dialogscreen.h"
#include "world/computer/computerscreen/passwordscreen.h"
#include "world/computer/computerscreen/useridscreen.h"
#include "world/computer/computerscreen/logscreen.h"
#include "world/computer/computerscreen/bbsscreen.h"
#include "world/computer/computerscreen/linksscreen.h"
#include "world/computer/computerscreen/shareslistscreen.h"
#include "world/computer/computerscreen/cypherscreen.h"
#include "world/computer/computerscreen/highsecurityscreen.h"
#include "world/computer/computerscreen/disconnectedscreen.h"
#include "reimagined/bot/bot.h"
#include "reimagined/world/worlddescribe.h"
#include "reimagined/world/worlddata.h"
#include "reimagined/world/landata.h"
#include "reimagined/world/peopledata.h"

namespace {

std::string Esc ( const char *s )
{
    std::string out;
    if ( !s ) return "(null)";
    for ( const char *p = s; *p; ++p ) {
        if ( *p == '\n' ) out += "\\n";
        else if ( *p == '\r' ) out += "\\r";
        else if ( *p == '\\' ) out += "\\\\";
        else out += *p;
    }
    return out;
}

void Line ( std::string &out, const std::string &key, const std::string &value ) { out += key + "=" + value + "\n"; }
void Line ( std::string &out, const std::string &key, const char *value ) { Line ( out, key, Esc ( value ) ); }
void Line ( std::string &out, const std::string &key, int value ) { char b [32]; snprintf ( b, sizeof b, "%d", value ); Line ( out, key, std::string ( b ) ); }

std::string Idx ( const std::string &prefix, int i ) { char b [32]; snprintf ( b, sizeof b, "[%d]", i ); return prefix + b; }

void DescribeScreen ( std::string &out, const std::string &k, ComputerScreen *cs )
{
    if ( !cs ) { Line ( out, k, "none" ); return; }
    Line ( out, k + ".title", cs->maintitle );
    Line ( out, k + ".subtitle", cs->subtitle );
    if ( MessageScreen *s = dynamic_cast<MessageScreen *> ( cs ) ) {
        Line ( out, k + ".class", "message" );
        Line ( out, k + ".text", s->textmessage );
        Line ( out, k + ".button", s->buttonmessage );
        Line ( out, k + ".next", s->nextpage );
        Line ( out, k + ".mail_to_me", (int) s->mailthistome );
    }
    else if ( PasswordScreen *s = dynamic_cast<PasswordScreen *> ( cs ) ) {
        Line ( out, k + ".class", "password" );
        Line ( out, k + ".password", s->password );
        Line ( out, k + ".difficulty", s->difficulty );
        Line ( out, k + ".next", s->nextpage );
    }
    else if ( UserIDScreen *s = dynamic_cast<UserIDScreen *> ( cs ) ) {
        Line ( out, k + ".class", "userid" );
        Line ( out, k + ".difficulty", s->difficulty );
        Line ( out, k + ".next", s->nextpage );
    }
    else if ( CypherScreen *s = dynamic_cast<CypherScreen *> ( cs ) ) {
        Line ( out, k + ".class", "cypher" );
        Line ( out, k + ".difficulty", s->difficulty );
        Line ( out, k + ".next", s->nextpage );
    }
    else if ( HighSecurityScreen *s = dynamic_cast<HighSecurityScreen *> ( cs ) ) {
        Line ( out, k + ".class", "highsecurity" );
        for ( int i = 0; i < s->systems.Size (); ++i ) {
            MenuScreenOption *o = s->systems.GetData ( i );
            Line ( out, Idx ( k + ".system", i ), Esc ( o->caption.c_str () ) + " -> " + std::to_string ( o->nextpage ) );
        }
        Line ( out, k + ".next", s->nextpage );
    }
    else if ( MenuScreen *s = dynamic_cast<MenuScreen *> ( cs ) ) {
        Line ( out, k + ".class", "menu" );
        for ( int i = 0; i < s->NumOptions (); ++i )
            Line ( out, Idx ( k + ".option", i ), Esc ( s->GetCaption ( i ) ) + " | " + Esc ( s->GetTooltip ( i ) ) +
                   " -> " + std::to_string ( s->GetNextPage ( i ) ) + " security " + std::to_string ( s->GetSecurity ( i ) ) );
    }
    else if ( DialogScreen *s = dynamic_cast<DialogScreen *> ( cs ) ) {
        Line ( out, k + ".class", "dialog" );
        for ( int i = 0; i < s->widgets.Size (); ++i ) {
            DialogScreenWidget *w = s->widgets.GetData ( i );
            char b [256];
            snprintf ( b, sizeof b, " type %d at %d,%d size %dx%d data %d,%d", w->WIDGETTYPE, w->x, w->y, w->width, w->height, w->data1, w->data2 );
            Line ( out, Idx ( k + ".widget", i ), Esc ( w->GetName () ) + " | " + Esc ( w->GetCaption () ) + " | " + Esc ( w->GetTooltip () ) +
                   " | " + Esc ( w->GetStringData1 () ) + " | " + Esc ( w->GetStringData2 () ) + b );
        }
        Line ( out, k + ".return_key", s->returnkeybutton );
        Line ( out, k + ".escape_key", s->escapekeybutton );
    }
    else if ( LogScreen *s = dynamic_cast<LogScreen *> ( cs ) ) {
        Line ( out, k + ".class", "logs" );
        Line ( out, k + ".target", s->TARGET );
        Line ( out, k + ".next", s->nextpage );
    }
    else if ( LinksScreen *s = dynamic_cast<LinksScreen *> ( cs ) ) {
        Line ( out, k + ".class", "links" );
        Line ( out, k + ".links", s->SCREENTYPE );
        Line ( out, k + ".next", s->nextpage );
    }
    else if ( BBSScreen *s = dynamic_cast<BBSScreen *> ( cs ) ) {
        Line ( out, k + ".class", "bbs" );
        Line ( out, k + ".next", s->nextpage );
        Line ( out, k + ".contact", s->contactpage );
    }
    else if ( SharesListScreen *s = dynamic_cast<SharesListScreen *> ( cs ) ) {
        Line ( out, k + ".class", "shares" );
        Line ( out, k + ".shares", s->SCREENTYPE );
        Line ( out, k + ".next", s->nextpage );
        Line ( out, k + ".view", s->viewpage );
    }
    else if ( DisconnectedScreen *s = dynamic_cast<DisconnectedScreen *> ( cs ) ) {
        Line ( out, k + ".class", "disconnected" );
        Line ( out, k + ".text", s->textmessage );
        Line ( out, k + ".next", s->nextpage );
    }
    else if ( GenericScreen *s = dynamic_cast<GenericScreen *> ( cs ) ) {
        Line ( out, k + ".class", "generic" );
        Line ( out, k + ".screen_type", s->SCREEN_TYPE );
        Line ( out, k + ".next", s->nextpage );
    }
    else Line ( out, k + ".class", std::string ( "other:" ) + Esc ( cs->GetID () ) );
}

void DescribeRecords ( std::string &out, const std::string &k, Computer *comp )
{
    // Accounts (records with a Password) in full; other records (one per person, usually) as a
    // count and the field names they use, since their values come from the people in the world.
    int others = 0, accounts = 0;
    std::vector<std::string> fields;
    for ( int i = 0; i < comp->recordbank.records.Size (); ++i ) {
        Record *r = comp->recordbank.records.GetData ( i );
        if ( !r ) continue;
        DArray<char *> *names = r->fields.ConvertIndexToDArray ();
        DArray<char *> *values = r->fields.ConvertToDArray ();
        bool account = r->GetField ( (char *) RECORDBANK_PASSWORD ) != NULL;
        std::string desc;
        for ( int f = 0; f < names->Size (); ++f ) {
            if ( !names->ValidIndex ( f ) ) continue;
            if ( account ) desc += Esc ( names->GetData ( f ) ) + ":" + Esc ( values->GetData ( f ) ) + "; ";
            else if ( std::find ( fields.begin (), fields.end (), names->GetData ( f ) ) == fields.end () ) fields.push_back ( names->GetData ( f ) );
        }
        delete names;
        delete values;
        if ( account ) Line ( out, Idx ( k + ".account", accounts++ ), desc );
        else ++others;
    }
    std::sort ( fields.begin (), fields.end () );
    std::string list;
    for ( size_t i = 0; i < fields.size (); ++i ) list += ( i ? "," : "" ) + Esc ( fields[i].c_str () );
    Line ( out, k + ".records", others );
    Line ( out, k + ".record_fields", list );
}

} // namespace

std::string RiWorldDescribeComputer ( Computer *comp )
{
    std::string out;
    if ( !comp ) return "error: no such computer\n";
    std::string k = std::string ( "computer[" ) + comp->name + "]";
    Line ( out, k + ".company", comp->companyname );
    Line ( out, k + ".ip", comp->ip );
    VLocation *vl = game->GetWorld ()->GetVLocation ( comp->ip );
    if ( vl ) {
        Line ( out, k + ".listed", (int) vl->listed );
        Line ( out, k + ".pos", std::to_string ( vl->x ) + "," + std::to_string ( vl->y ) );
    }
    Line ( out, k + ".type", comp->TYPE );
    Line ( out, k + ".trace_speed", comp->tracespeed );
    Line ( out, k + ".trace_action", comp->traceaction );
    Line ( out, k + ".targetable", (int) comp->istargetable );
    Line ( out, k + ".externally_open", (int) comp->isexternallyopen );
    for ( int i = 0; i < comp->security.NumSystems (); ++i ) {
        SecuritySystem *s = comp->security.GetSystem ( i );
        if ( s ) Line ( out, Idx ( k + ".security", i ), std::to_string ( s->TYPE ) + " level " + std::to_string ( s->level ) );
    }
    for ( int i = 0; i < comp->screens.Size (); ++i )
        DescribeScreen ( out, Idx ( k + ".screen", i ), comp->screens.ValidIndex ( i ) ? comp->screens.GetData ( i ) : NULL );
    DescribeRecords ( out, k, comp );
    int files = 0;
    int nfiles = comp->databank.NumDataFiles ();
    for ( int i = 0; files < nfiles && i < 100000; ++i ) {
        Data *d = comp->databank.GetDataFile ( i );
        if ( !d ) continue;
        Line ( out, Idx ( k + ".file", files++ ), Esc ( d->title ) + " type " + std::to_string ( d->TYPE ) + " size " + std::to_string ( d->size ) +
               " enc " + std::to_string ( d->encrypted ) + " comp " + std::to_string ( d->compressed ) +
               " version " + std::to_string ( (int) ( d->version * 10 ) ) + " swtype " + std::to_string ( d->softwareTYPE ) );
    }
    Line ( out, k + ".databank_size", comp->databank.GetSize () );
    int logs = 0;
    for ( int i = 0; i < comp->logbank.logs.Size (); ++i ) {
        if ( !comp->logbank.logs.ValidIndex ( i ) ) continue;
        // Server templates (phase 2): each log in full, so a random log from another address shows.
        AccessLog *al = comp->logbank.logs.GetData ( i );
        if ( al ) Line ( out, Idx ( k + ".log", logs ), std::string ( Esc ( al->fromip ) ) + " | " + Esc ( al->fromname ) + " | " +
                         Esc ( al->data1 ) + " | " + Esc ( al->date.GetLongString () ) + " | type " + std::to_string ( al->TYPE ) );
        ++logs;
    }
    Line ( out, k + ".logs", logs );
    // Random LANs (phase 2): every LAN system and link.
    if ( comp->GetOBJECTID () == OID_LANCOMPUTER ) {
        LanComputer *lan = (LanComputer *) comp;
        for ( int i = 0; i < lan->systems.Size (); ++i ) {
            if ( !lan->systems.ValidIndex ( i ) ) continue;
            LanComputerSystem *s = lan->systems.GetData ( i );
            char b [256];
            snprintf ( b, sizeof b, "type %d at %d,%d visible %d subnet %d security %d screen %d data_screen %d data %d,%d,%d subnets",
                       s->TYPE, s->x, s->y, s->visible, s->subnet, s->security, s->screenIndex, s->dataScreenIndex, s->data1, s->data2, s->data3 );
            std::string subnets;
            for ( int n = 0; n < s->validSubnets.Size (); ++n )
                if ( s->validSubnets.ValidIndex ( n ) ) subnets += " " + std::to_string ( s->validSubnets.GetData ( n ) );
            Line ( out, Idx ( k + ".lansystem", i ), std::string ( b ) + subnets );
        }
        for ( int i = 0; i < lan->links.Size (); ++i ) {
            if ( !lan->links.ValidIndex ( i ) ) continue;
            LanComputerLink *l = lan->links.GetData ( i );
            char b [256];
            snprintf ( b, sizeof b, "%d (%.4f,%.4f) -> %d (%.4f,%.4f) port %d security %d visible %d", l->from, l->fromX, l->fromY,
                       l->to, l->toX, l->toY, l->port, l->security, l->visible );
            Line ( out, Idx ( k + ".lanlink", i ), b );
        }
    }
    return out;
}

std::string RiWorldDescribeCompany ( const char *name )
{
    Company *c = game->GetWorld ()->GetCompany ( (char *) name );
    if ( !c ) return std::string ( "error: no company '" ) + name + "'\n";
    std::string out, k = std::string ( "company[" ) + c->name + "]";
    Line ( out, k + ".type", c->TYPE );
    Line ( out, k + ".size", c->size );
    Line ( out, k + ".growth", c->growth );
    Line ( out, k + ".alignment", c->alignment );
    Line ( out, k + ".boss", c->boss );
    Line ( out, k + ".administrator", c->administrator );
    // Phase 2 (story companies): whether the CEO and the administrator, when they are people of the
    // world, can be picked as mission targets (PlotGenerator::Initialise_ARC hides them).
    Person *boss = game->GetWorld ()->GetPerson ( c->boss );
    Person *admin = game->GetWorld ()->GetPerson ( c->administrator );
    if ( boss ) Line ( out, k + ".boss_targetable", (int) boss->istargetable );
    if ( admin ) Line ( out, k + ".administrator_targetable", (int) admin->istargetable );

    std::vector<std::string> names, contacts;
    DArray<Computer *> *comps = game->GetWorld ()->computers.ConvertToDArray ();
    for ( int i = 0; i < comps->Size (); ++i )
        if ( comps->ValidIndex ( i ) && strcmp ( comps->GetData ( i )->companyname, c->name ) == 0 ) names.push_back ( comps->GetData ( i )->name.str () );
    delete comps;
    std::sort ( names.begin (), names.end () );
    for ( size_t i = 0; i < names.size (); ++i ) {
        Computer *comp = game->GetWorld ()->GetComputer ( (char *) names[i].c_str () );
        out += RiWorldDescribeComputer ( comp );
        // Contact addresses ("internal@<company>.net" and the like) that live on this computer.
        DArray<Person *> *people = game->GetWorld ()->people.ConvertToDArray ();
        for ( int p = 0; p < people->Size (); ++p ) {
            if ( !people->ValidIndex ( p ) ) continue;
            Person *person = people->GetData ( p );
            if ( strchr ( person->name, '@' ) && strcmp ( person->localhost, comp->ip ) == 0 ) contacts.push_back ( std::string ( person->name ) + " on " + comp->name +
                                 ( person->istargetable ? "" : " (not targetable)" ) );
        }
        delete people;
    }
    std::sort ( contacts.begin (), contacts.end () );
    for ( size_t i = 0; i < contacts.size (); ++i ) Line ( out, Idx ( k + ".contact", (int) i ), contacts[i] );
    return out;
}

const char *const kRiFixedCompanies [] = {
    "Player", "Government", "Uplink", "Protovision", "OCP", "Steve Jackson Games", "Introversion Software",
    "ARC", "Arunmor", "Darwin Research Associates", NULL };       // phase 2: the story companies (PlotGenerator::Initialise)

std::string RiWorldDescribeFixed ()
{
    std::string out;
    for ( int i = 0; kRiFixedCompanies[i]; ++i ) out += RiWorldDescribeCompany ( kRiFixedCompanies[i] );
    return out;
}

// Server templates (phase 2): every company and every computer of the world, for comparing whole worlds.
std::string RiWorldDescribeAll ()
{
    std::string out;
    DArray<Company *> *cs = game->GetWorld ()->companies.ConvertToDArray ();
    for ( int i = 0; i < cs->Size (); ++i ) {
        if ( !cs->ValidIndex ( i ) || !cs->GetData ( i ) ) continue;
        Company *c = cs->GetData ( i );
        std::string k = std::string ( "company[" ) + c->name + "]";
        Line ( out, k, std::to_string ( c->TYPE ) + " size " + std::to_string ( c->size ) + " growth " + std::to_string ( c->growth ) +
                       " alignment " + std::to_string ( c->alignment ) + " boss " + Esc ( c->boss ) + " admin " + Esc ( c->administrator ) );
    }
    delete cs;
    DArray<Computer *> *comps = game->GetWorld ()->computers.ConvertToDArray ();
    for ( int i = 0; i < comps->Size (); ++i )
        if ( comps->ValidIndex ( i ) && comps->GetData ( i ) ) out += RiWorldDescribeComputer ( comps->GetData ( i ) );
    delete comps;
    return out;
}

// Phase 2 (story companies): every person of the world, for comparing whole worlds.
std::string RiWorldDescribePeople ()
{
    std::string out;
    DArray<Person *> *people = game->GetWorld ()->people.ConvertToDArray ();
    for ( int i = 0; i < people->Size (); ++i ) {
        if ( !people->ValidIndex ( i ) || !people->GetData ( i ) ) continue;
        Person *p = people->GetData ( i );
        Line ( out, std::string ( "person[" ) + p->name.c_str () + "]", std::string ( "age " ) + std::to_string ( p->age ) +
               " localhost " + Esc ( p->localhost.c_str () ) + " phone " + Esc ( p->phonenumber.c_str () ) +
               " targetable " + std::to_string ( (int) p->istargetable ) );
    }
    delete people;
    return out;
}

namespace {

std::string BotWorld ( const std::string &args )
{
    if ( !game || !game->IsRunning () ) return "error: no game running\n";
    size_t sp = args.find ( ' ' );
    std::string cmd = args.substr ( 0, sp ), rest = sp == std::string::npos ? "" : args.substr ( sp + 1 );
    if ( cmd == "describe" && !rest.empty () ) {
        Computer *comp = game->GetWorld ()->GetComputer ( (char *) rest.c_str () );
        return comp ? RiWorldDescribeComputer ( comp ) : "error: no computer '" + rest + "'\n";
    }
    if ( cmd == "describe-company" && !rest.empty () ) return RiWorldDescribeCompany ( rest.c_str () );
    if ( cmd == "describe-fixed" ) return RiWorldDescribeFixed ();
    if ( cmd == "vanilla" ) return RiWorldVanillaReport ();
    if ( cmd == "vanilla-snapshot" ) return RiWorldVanillaSnapshot ();
    if ( cmd == "describe-all" ) return RiWorldDescribeAll ();
    if ( cmd == "templates" ) return RiWorldTemplateReport ();
    if ( cmd == "template-parity" ) return RiWorldTemplateParity ( rest );
    if ( cmd == "lans" ) return RiLanReport () + RiLanVariantReport ();
    if ( cmd == "lan-parity" ) return RiLanParity ( rest );
    if ( cmd == "people" ) return RiPeopleReport ();
    if ( cmd == "people-parity" ) return RiPeopleParity ( rest );
    if ( cmd == "describe-people" ) return RiPeopleDescribeAll ();
    return "error: world describe <computer>|describe-company <name>|describe-fixed|describe-all|describe-people|vanilla|vanilla-snapshot|templates|template-parity [seeds=N] [kind ...]|lans|lan-parity [seeds=N] [part ...]|people|people-parity [seeds=N] [kind ...]\n";
}

struct WorldDescribeReg { WorldDescribeReg () { RiBotRegisterCommand ( "world", BotWorld ); } } s_reg;

} // namespace

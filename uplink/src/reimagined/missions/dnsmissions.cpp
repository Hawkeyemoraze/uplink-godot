// ReImagined (B8, mission half): contracts built on the DNS root servers.
//
//   dns_steal / dns_destroy   the target is given by host name only; find its
//                             address with DNS Lookup or on a root server.
//   dns_redirect              change a host record's Address on a root server
//                             so the name points to the employer's machine.
//   dns_blackout              break a host record so the name no longer resolves.
//
// Zone edits are done on the root servers' "Host records" screen (records
// screen, Commit). Because DNS Lookup reads the same records, a redirected
// name then resolves to the new address and a blacked-out one to "Host not
// found". See docs/reimagined/DNS.md and MISSIONS.md.

#include <stdio.h>
#include <string.h>

#include <string>
#include <vector>

#include "app/globals.h"
#include "app/miscutils.h"

#include "game/game.h"
#include "game/data/data.h"

#include "world/world.h"
#include "world/vlocation.h"
#include "world/player.h"
#include "world/rating.h"
#include "world/message.h"
#include "world/computer/computer.h"
#include "world/computer/recordbank.h"
#include "world/company/company.h"
#include "world/company/companyuplink.h"
#include "world/company/mission.h"
#include "world/generator/missiongenerator.h"
#include "world/generator/numbergenerator.h"
#include "world/generator/worldgenerator.h"

#include "reimagined/data/rijson.h"
#include "reimagined/localization/localization.h"
#include "reimagined/missions/missiondata.h"
#include "reimagined/missions/missionregistry.h"
#include "reimagined/missions/missiontwists.h"
#include "reimagined/taskmanager/dnsrules.h"

#include "mmgr.h"

#define MISSION_RI_DNSREDIRECT      ( RI_MISSIONTYPE_FIRST ( RI_SLOT_B8 ) + 0 )
#define MISSION_RI_DNSBLACKOUT      ( RI_MISSIONTYPE_FIRST ( RI_SLOT_B8 ) + 1 )

#ifndef DEMOGAME

// ---- helpers -------------------------------------------------------------------

static Computer *Root ( bool b )
{
    return game->GetWorld ()->GetComputer ( (char *) ( b ? RI_DNS_ROOT_B : RI_DNS_ROOT_A ) );
}

static Computer *ComputerAt ( const char *ip )
{
    VLocation *vl = ip ? game->GetWorld ()->GetVLocation ( (char *) ip ) : NULL;
    return vl ? vl->GetComputer () : NULL;
}

struct HostPick { Record *record; Computer *computer; };

// Host records on a root whose computer has one of the given types and does
// not belong to 'exclude'.
static bool PickHost ( Computer *root, int typemask, const char *exclude, HostPick &out )
{
    if ( !root ) return false;
    std::vector<HostPick> picks;
    for ( int i = 0; i < root->recordbank.records.Size (); ++i ) {
        Record *rec = root->recordbank.records.GetData ( i );
        if ( !rec || !rec->GetField ( (char *) RECORDBANK_NAME ) ) continue;
        Computer *c = ComputerAt ( rec->GetField ( (char *) "Address" ) );
        if ( !c || !( c->TYPE & typemask ) || !c->istargetable || !c->isrunning ) continue;
        if ( exclude && strcmp ( c->companyname, exclude ) == 0 ) continue;
        if ( strcmp ( c->companyname, "Government" ) == 0 || strcmp ( c->companyname, "Uplink" ) == 0 ) continue;
        HostPick p = { rec, c };
        picks.push_back ( p );
    }
    if ( picks.empty () ) return false;
    out = picks [NumberGenerator::RandomNumber ( (int) picks.size () )];
    return true;
}

static bool SameHost ( const char *a, const char *b )
{
    for ( ; *a && *b; ++a, ++b ) {
        char x = ( *a >= 'A' && *a <= 'Z' ) ? *a - 'A' + 'a' : *a;
        char y = ( *b >= 'A' && *b <= 'Z' ) ? *b - 'A' + 'a' : *b;
        if ( x != y ) return false;
    }
    return *a == *b;
}

static Record *FindHost ( Computer *root, const char *host )
{
    if ( !root || !host ) return NULL;
    for ( int i = 0; i < root->recordbank.records.Size (); ++i ) {
        Record *rec = root->recordbank.records.GetData ( i );
        char *name = rec ? rec->GetField ( (char *) RECORDBANK_NAME ) : NULL;
        if ( name && SameHost ( name, host ) ) return rec;
    }
    return NULL;
}

static std::string ReplaceAll ( std::string s, const std::string &from, const std::string &to )
{
    if ( from.empty () ) return s;
    for ( size_t at = s.find ( from ); at != std::string::npos; at = s.find ( from, at + to.size () ) )
        s.replace ( at, from.size (), to );
    return s;
}

static int Difficulty ( int base )
{
    int d = (int) NumberGenerator::RandomNormalNumber ( (float) base, DIFFICULTY_MISSION_VARIANCE );
    return d < base ? base : d;
}

static Mission *NewContract ( Company *employer, int TYPE, int difficulty, int paymentper, const char *description,
                              const char *fulldetails )
{
    int payment = RiMissionRoundPayment ( NumberGenerator::RandomNormalNumber ( (float) ( difficulty * paymentper ),
                                                                                (float) ( difficulty * paymentper * PAYMENT_MISSION_VARIANCE ) ) );
    int minrating = difficulty > 10 ? 10 : difficulty;
    int acceptrating = minrating + NumberGenerator::RandomNumber ( 3 );
    if ( acceptrating > 10 ) acceptrating = 10;

    char contact [SIZE_PERSON_NAME];
    UplinkSnprintf ( contact, sizeof ( contact ), "internal@%s.net", employer->name.c_str () );		// ReImagined: RiString

    char details [512];
    UtFormat ( details, sizeof ( details ),
               UT ( "missions.b6.details", "Payment for this job is {1} credits.\n"
                                           "This job has been assigned an Uplink difficulty of {2}.\n"
                                           "An UplinkRating of {3} or above will be sufficient for automatic acceptance.\n\n" ),
               UtArg ( payment ), UtArg ( difficulty ), Rating::GetUplinkRatingString ( acceptrating ) );

    std::string full = std::string ( fulldetails );
    char sendto [256];
    UtFormat ( sendto, sizeof ( sendto ), UT ( "missions.b8.sendto", "Mail {1} when the job is done.\n\nEND" ), contact );
    full += "\n\n";
    full += sendto;

    Mission *m = new Mission ();
    m->SetTYPE         ( TYPE );
    m->SetEmployer     ( employer->name );
    m->SetContact      ( contact );
    m->SetPayment      ( payment, (int) ( payment * 1.1 ) );
    m->SetDifficulty   ( difficulty );
    m->SetMinRating    ( minrating );
    m->SetAcceptRating ( acceptrating );
    RiMissionSetDescription ( m, description );                         // translations may be longer
    m->SetDetails      ( details );
    m->SetFullDetails  ( (char *) full.c_str () );
    return m;
}

static void Post ( Mission *m )
{
    CompanyUplink *cu = (CompanyUplink *) game->GetWorld ()->GetCompany ( (char *) "Uplink" );
    UplinkAssert ( cu );
    cu->CreateMission ( m );
}

static bool UseRootB ( const RiJson *params )
{
    double chance = 0.3;
    if ( const RiJson *v = params ? params->Get ( "root_b" ) : NULL )
        if ( v->IsNumber () && v->number >= 0.0 && v->number <= 1.0 ) chance = v->number;
    return NumberGenerator::RandomUniformNumber () < chance && Root ( true );
}

// ---- host-name-only steal / destroy ----------------------------------------------

static Mission *ByHostName ( Mission *m, Computer *target, const char *host )
{
    if ( !m ) return NULL;
    // The briefing names the host, never the address, and gives no link.
    std::string full = ReplaceAll ( m->GetFullDetails () ? m->GetFullDetails () : "", target->ip.str (), host );
    m->SetFullDetails ( (char *) full.c_str () );
    while ( m->links.Size () > 0 ) {
        char *ip = m->links.GetData ( 0 );
        m->links.RemoveData ( 0 );
        delete [] ip;
    }
    char note [512], fullnote [512];
    UtFormat ( note, sizeof ( note ), UT ( "missions.b8.byname.note",
               "We only know the target by its host name. You will need to resolve it yourself." ) );
    UtFormat ( fullnote, sizeof ( fullnote ), UT ( "missions.b8.byname.fullnote",
               "HOST NAME ONLY: The target system is {1}. We do not have its address; "
               "a DNS Lookup, or the host records on a DNS root server, will give it to you." ), host );
    RiMissionAddNote ( m, note, fullnote );
    return m;
}

static Mission *GenDnsSteal ( const RiMissionGenContext &c )
{
    HostPick p;
    if ( !PickHost ( Root ( false ), COMPUTER_TYPE_INTERNALSERVICESMACHINE, c.employer->name, p ) ) return NULL;
    std::string host = p.record->GetField ( (char *) RECORDBANK_NAME );
    return ByHostName ( MissionGenerator::Generate_StealSingleFile ( c.employer, p.computer ), p.computer, host.c_str () );
}

static Mission *GenDnsDestroy ( const RiMissionGenContext &c )
{
    HostPick p;
    if ( !PickHost ( Root ( false ), COMPUTER_TYPE_INTERNALSERVICESMACHINE, c.employer->name, p ) ) return NULL;
    std::string host = p.record->GetField ( (char *) RECORDBANK_NAME );
    return ByHostName ( MissionGenerator::Generate_DestroySingleFile ( c.employer, p.computer ), p.computer, host.c_str () );
}

// Investigation: an unlisted network (LAN) known only to the master zone on
// DNS Root Server B. Public lookups (Root A, DNS Lookup V1) don't find it.
static Mission *GenDnsLan ( const RiMissionGenContext &c )
{
    Computer *rootb = Root ( true );
    HostPick p;
    bool found = false;
    for ( int tries = 0; tries < 6 && !found; ++tries ) {
        if ( !PickHost ( rootb, COMPUTER_TYPE_LAN, c.employer->name, p ) ) return NULL;
        found = FindHost ( Root ( false ), p.record->GetField ( (char *) RECORDBANK_NAME ) ) == NULL;
    }
    if ( !found ) return NULL;
    std::string host = p.record->GetField ( (char *) RECORDBANK_NAME );
    Mission *m = ByHostName ( MissionGenerator::Generate_StealAllFiles ( c.employer, p.computer ), p.computer, host.c_str () );
    if ( !m ) return NULL;
    char note [512], fullnote [512];
    UtFormat ( note, sizeof ( note ), UT ( "missions.b8.lan.note",
               "INVESTIGATION: The target is a private network that is not publicly listed." ) );
    UtFormat ( fullnote, sizeof ( fullnote ), UT ( "missions.b8.lan.fullnote",
               "INVESTIGATION: {1} is unlisted. Public name servers will not know it; only the master zone on {2} does." ),
               host.c_str (), RI_DNS_ROOT_B );
    RiMissionAddNote ( m, note, fullnote );
    m->SetHowSecure ( UT ( "missions.b8.lan.secure", "Private networks are usually well defended, and finding this one is half the job." ) );
    return m;
}

// ---- zone edits ------------------------------------------------------------------

static Computer *EmployerServer ( Company *employer )
{
    DArray <Computer *> *comps = game->GetWorld ()->computers.ConvertToDArray ();
    Computer *found = NULL;
    for ( int i = 0; i < comps->Size () && !found; ++i ) {
        if ( !comps->ValidIndex ( i ) ) continue;
        Computer *c = comps->GetData ( i );
        if ( c && c->TYPE == COMPUTER_TYPE_PUBLICACCESSSERVER && strcmp ( c->companyname, employer->name ) == 0 ) found = c;
    }
    for ( int i = 0; i < comps->Size () && !found; ++i ) {          // no public server: any machine of theirs
        if ( !comps->ValidIndex ( i ) ) continue;
        Computer *c = comps->GetData ( i );
        if ( c && c->istargetable && strcmp ( c->companyname, employer->name ) == 0 ) found = c;
    }
    delete comps;
    return found;
}

static Mission *GenDnsRedirect ( const RiMissionGenContext &c )
{
    bool b = UseRootB ( c.params );
    Computer *root = Root ( b );
    HostPick p;
    if ( !PickHost ( root, COMPUTER_TYPE_PUBLICACCESSSERVER, c.employer->name, p ) ) return NULL;
    Computer *ours = EmployerServer ( c.employer );
    if ( !ours ) return NULL;
    std::string host = p.record->GetField ( (char *) RECORDBANK_NAME );

    char full [1024];
    UtFormat ( full, sizeof ( full ), UT ( "missions.b8.redirect.full",
               "Visitors to {1} should end up on our own server instead.\n\n"
               "Change the host record for {1} on {2} so its Address is {3}.\n\n"
               "ROOT SERVER: {2}\nIP        : {4}\nHOST      : {1}\nNEW ADDRESS: {3}" ),
               host.c_str (), root->name, ours->ip, root->ip );
    Mission *m = NewContract ( c.employer, MISSION_RI_DNSREDIRECT, Difficulty ( b ? 7 : 4 ), PAYMENT_MISSION_CHANGEDATA,
                               UT ( "missions.b8.redirect.desc", "Redirect a rival's web address to our server" ), full );
    m->SetCompletion ( root->name, (char *) host.c_str (), ours->ip, NULL, NULL );
    m->GiveLink ( root->ip );
    m->SetWhySoMuchMoney ( UT ( "missions.b8.why", "The name registry is well protected." ) );
    Post ( m );
    return m;
}

static Mission *GenDnsBlackout ( const RiMissionGenContext &c )
{
    bool b = UseRootB ( c.params );
    Computer *root = Root ( b );
    HostPick p;
    if ( !PickHost ( root, COMPUTER_TYPE_PUBLICACCESSSERVER | COMPUTER_TYPE_PUBLICBANKSERVER, c.employer->name, p ) ) return NULL;
    std::string host = p.record->GetField ( (char *) RECORDBANK_NAME );

    char full [1024];
    UtFormat ( full, sizeof ( full ), UT ( "missions.b8.blackout.full",
               "We want {1} to disappear from the network for a while.\n\n"
               "Break the host record for {1} on {2} so the name no longer resolves "
               "(an Address that leads nowhere will do).\n\n"
               "ROOT SERVER: {2}\nIP        : {3}\nHOST      : {1}" ),
               host.c_str (), root->name, root->ip );
    Mission *m = NewContract ( c.employer, MISSION_RI_DNSBLACKOUT, Difficulty ( b ? 6 : 3 ), PAYMENT_MISSION_DESTROYFILE,
                               UT ( "missions.b8.blackout.desc", "Take a rival's host name off the network" ), full );
    m->SetCompletion ( root->name, (char *) host.c_str (), NULL, NULL, NULL );
    m->GiveLink ( root->ip );
    m->SetWhySoMuchMoney ( UT ( "missions.b8.why", "The name registry is well protected." ) );
    Post ( m );
    return m;
}

static bool DoneDnsRedirect ( Mission *m, Person *person, Message *msg )
{
    Record *rec = FindHost ( game->GetWorld ()->GetComputer ( m->completionA ), m->completionB );
    char *addr = rec ? rec->GetField ( (char *) "Address" ) : NULL;
    if ( addr && strcmp ( addr, m->completionC ) == 0 ) {
        MissionGenerator::MissionCompleted ( m, person, msg );
        return true;
    }
    MissionGenerator::MissionNotCompleted ( m, person, msg,
        UT ( "missions.b8.redirect.notdone", "That host name still does not point to our server." ) );
    return false;
}

static bool DoneDnsBlackout ( Mission *m, Person *person, Message *msg )
{
    Record *rec = FindHost ( game->GetWorld ()->GetComputer ( m->completionA ), m->completionB );
    char *addr = rec ? rec->GetField ( (char *) "Address" ) : NULL;
    if ( !addr || !game->GetWorld ()->GetVLocation ( addr ) ) {
        MissionGenerator::MissionCompleted ( m, person, msg );
        return true;
    }
    MissionGenerator::MissionNotCompleted ( m, person, msg,
        UT ( "missions.b8.blackout.notdone", "That host name still resolves." ) );
    return false;
}

//                                    key            TYPE                   generate        complete         mask flags neuro vanilla
static const RiMissionKind kDnsSteal    = { "dns_steal",    MISSION_STEALFILE,      GenDnsSteal,    NULL,            0,   0,    0,   false };
static const RiMissionKind kDnsDestroy  = { "dns_destroy",  MISSION_DESTROYFILE,    GenDnsDestroy,  NULL,            0,   0,    0,   false };
static const RiMissionKind kDnsRedirect = { "dns_redirect", MISSION_RI_DNSREDIRECT, GenDnsRedirect, DoneDnsRedirect, 0,   0,  -10,   false };
static const RiMissionKind kDnsBlackout = { "dns_blackout", MISSION_RI_DNSBLACKOUT, GenDnsBlackout, DoneDnsBlackout, 0,   0,    5,   false };
static const RiMissionKind kDnsLan      = { "dns_lan",      MISSION_STEALFILE,      GenDnsLan,      NULL,            0,   RI_OFFER_INVESTIGATION, 0, false };
RI_REGISTER_MISSION_KIND ( kDnsLan );
RI_REGISTER_MISSION_KIND ( kDnsSteal );
RI_REGISTER_MISSION_KIND ( kDnsDestroy );
RI_REGISTER_MISSION_KIND ( kDnsRedirect );
RI_REGISTER_MISSION_KIND ( kDnsBlackout );

#endif

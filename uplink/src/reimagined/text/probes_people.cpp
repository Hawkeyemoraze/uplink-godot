// ReImagined (UTF-8 strings phase): text probes for people's text fields (docs/reimagined/TEXT.md).
// Each probe puts a long UTF-8 text into a fresh object, saves it, loads it into another and returns the result.
#include <string>

#include "game/game.h"
#include "game/gameobituary.h"

#include "world/agent.h"
#include "world/connection.h"
#include "world/date.h"
#include "world/message.h"
#include "world/person.h"
#include "world/rating.h"
#include "world/vlocation.h"
#include "world/world.h"
#include "world/computer/bankaccount.h"
#include "world/computer/logbank.h"
#include "world/generator/plotgenerator.h"
#include "world/scheduler/arrestevent.h"
#include "world/scheduler/attemptmissionevent.h"
#include "world/scheduler/bankrobberyevent.h"
#include "world/scheduler/seizegatewayevent.h"
#include "world/scheduler/shotbyfedsevent.h"

#include "reimagined/text/textcheck.h"

#include "mmgr.h"

namespace {

std::string Probe_RatingOwner ( const std::string &text )
{
    Rating a, b;
    a.SetOwner ( text.c_str () );
    if ( !RiTextSaveLoad ( a, b ) ) return "";
    return b.owner.str ();
}
RI_REGISTER_TEXT_PROBE ( "rating.owner", Probe_RatingOwner );

std::string Probe_ConnectionOwner ( const std::string &text )
{
    Connection a, b;
    a.SetOwner ( text.c_str () );
    if ( !RiTextSaveLoad ( a, b ) ) return "";
    return b.owner.str ();
}
RI_REGISTER_TEXT_PROBE ( "connection.owner", Probe_ConnectionOwner );

// ---- Person / Agent ----
// Person::SetLocalHost (and the others) assert that the IP is a known location, and Person::Load refuses a
// localhost or remotehost that is not one, so the probe text is registered as a location for the round trip.
// Needs the running world: without one the probes report a skip.
struct ProbeLocation
{
    std::string ip;
    VLocation location;
    bool added;
    explicit ProbeLocation ( const std::string &text ) : ip ( text ), added ( false )
    {
        if ( !RiTextGameReady () ) return;
        if ( !game->GetWorld ()->locations.LookupTree ( ip.c_str () ) ) {
            game->GetWorld ()->locations.PutData ( ip.c_str (), &location );
            added = true;
        }
    }
    ~ProbeLocation ()
    {
        if ( added && RiTextGameReady () ) game->GetWorld ()->locations.RemoveData ( ip.c_str () );
    }
    bool Ok () const { return RiTextGameReady () && game->GetWorld ()->locations.LookupTree ( ip.c_str () ); }
};

void SetPersonText ( Person &p, const std::string &text )
{
    p.SetName ( text.c_str () );
    p.SetLocalHost ( text.c_str () );
    p.SetRemoteHost ( text.c_str () );
    p.SetPhoneNumber ( text.c_str () );
}

enum PersonField { PF_NAME, PF_LOCALHOST, PF_REMOTEHOST, PF_PHONENUMBER };

std::string GetPersonField ( const Person &p, PersonField field )
{
    switch ( field ) {
        case PF_NAME:        return p.name.str ();
        case PF_LOCALHOST:   return p.localhost.str ();
        case PF_REMOTEHOST:  return p.remotehost.str ();
        case PF_PHONENUMBER: return p.phonenumber.str ();
    }
    return "";
}

std::string PersonRoundTrip ( const std::string &text, PersonField field )
{
    ProbeLocation where ( text );
    if ( !RiTextGameReady () ) return RiTextProbeSkip ();
    if ( !where.Ok () ) return "";
    Person a, b;
    SetPersonText ( a, text );
    if ( !RiTextSaveLoad ( a, b ) ) return "";
    return GetPersonField ( b, field );
}

std::string Probe_PersonName ( const std::string &text )        { return PersonRoundTrip ( text, PF_NAME ); }
std::string Probe_PersonLocalHost ( const std::string &text )   { return PersonRoundTrip ( text, PF_LOCALHOST ); }
std::string Probe_PersonRemoteHost ( const std::string &text )  { return PersonRoundTrip ( text, PF_REMOTEHOST ); }
std::string Probe_PersonPhoneNumber ( const std::string &text ) { return PersonRoundTrip ( text, PF_PHONENUMBER ); }
RI_REGISTER_TEXT_PROBE ( "person.name", Probe_PersonName );
RI_REGISTER_TEXT_PROBE ( "person.localhost", Probe_PersonLocalHost );
RI_REGISTER_TEXT_PROBE ( "person.remotehost", Probe_PersonRemoteHost );
RI_REGISTER_TEXT_PROBE ( "person.phonenumber", Probe_PersonPhoneNumber );

std::string Probe_AgentHandle ( const std::string &text )
{
    ProbeLocation where ( text );
    if ( !RiTextGameReady () ) return RiTextProbeSkip ();
    if ( !where.Ok () ) return "";
    Agent a, b;
    SetPersonText ( a, text );
    a.SetHandle ( text.c_str () );
    if ( !RiTextSaveLoad ( a, b ) ) return "";
    return b.handle.str ();
}
RI_REGISTER_TEXT_PROBE ( "agent.handle", Probe_AgentHandle );

// ---- Message ----
std::string Probe_MessageTo ( const std::string &text )
{
    Message a, b;
    a.SetTo ( text.c_str () );
    if ( !RiTextSaveLoad ( a, b ) ) return "";
    return b.to.str ();
}
RI_REGISTER_TEXT_PROBE ( "message.to", Probe_MessageTo );

std::string Probe_MessageFrom ( const std::string &text )
{
    Message a, b;
    a.SetFrom ( text.c_str () );
    if ( !RiTextSaveLoad ( a, b ) ) return "";
    return b.from.str ();
}
RI_REGISTER_TEXT_PROBE ( "message.from", Probe_MessageFrom );

// ---- scheduler events ----
std::string Probe_SeizeGatewayName ( const std::string &text )
{
    SeizeGatewayEvent a, b;
    a.SetName ( text.c_str () );
    if ( !RiTextSaveLoad ( a, b ) ) return "";
    return b.name.str ();
}
RI_REGISTER_TEXT_PROBE ( "seizegatewayevent.name", Probe_SeizeGatewayName );

std::string Probe_AttemptMissionAgentName ( const std::string &text )
{
    AttemptMissionEvent a, b;
    a.SetAgentName ( text.c_str () );
    if ( !RiTextSaveLoad ( a, b ) ) return "";
    return b.agentname.str ();
}
RI_REGISTER_TEXT_PROBE ( "attemptmissionevent.agentname", Probe_AttemptMissionAgentName );

std::string Probe_ShotByFedsName ( const std::string &text )
{
    ShotByFedsEvent a, b;
    a.SetName ( text.c_str () );
    if ( !RiTextSaveLoad ( a, b ) ) return "";
    return b.name.str ();
}
RI_REGISTER_TEXT_PROBE ( "shotbyfedsevent.name", Probe_ShotByFedsName );

std::string Probe_ArrestName ( const std::string &text )
{
    ArrestEvent a, b;
    a.SetName ( text.c_str () );
    if ( !RiTextSaveLoad ( a, b ) ) return "";
    return b.name.str ();
}
RI_REGISTER_TEXT_PROBE ( "arrestevent.name", Probe_ArrestName );

enum RobberyField { RF_SOURCEIP, RF_SOURCEACCNO, RF_TARGETIP, RF_TARGETACCNO };

std::string RobberyRoundTrip ( const std::string &text, RobberyField field )
{
    // Each field gets its own text (the probe text with a field marker in front), so a mix-up shows too.
    std::string t [4] = { "s" + text, "a" + text, "t" + text, "c" + text };
    BankRobberyEvent a, b;
    Date when;
    a.SetDetails ( t [0].c_str (), t [1].c_str (), t [2].c_str (), t [3].c_str (), 1000, &when );
    if ( !RiTextSaveLoad ( a, b ) ) return "";
    const RiString *got [4] = { &b.source_ip, &b.source_accno, &b.target_ip, &b.target_accno };
    for ( int i = 0; i < 4; ++i ) if ( got [i]->str () != t [i] ) return got [field]->str () == t [field] ? "mixed up" : "";
    return got [field]->str ().substr ( 1 );
}

std::string Probe_RobberySourceIp ( const std::string &text )    { return RobberyRoundTrip ( text, RF_SOURCEIP ); }
std::string Probe_RobberySourceAccno ( const std::string &text ) { return RobberyRoundTrip ( text, RF_SOURCEACCNO ); }
std::string Probe_RobberyTargetIp ( const std::string &text )    { return RobberyRoundTrip ( text, RF_TARGETIP ); }
std::string Probe_RobberyTargetAccno ( const std::string &text ) { return RobberyRoundTrip ( text, RF_TARGETACCNO ); }
RI_REGISTER_TEXT_PROBE ( "bankrobberyevent.source_ip", Probe_RobberySourceIp );
RI_REGISTER_TEXT_PROBE ( "bankrobberyevent.source_accno", Probe_RobberySourceAccno );
RI_REGISTER_TEXT_PROBE ( "bankrobberyevent.target_ip", Probe_RobberyTargetIp );
RI_REGISTER_TEXT_PROBE ( "bankrobberyevent.target_accno", Probe_RobberyTargetAccno );

// ---- plot generator (no setters: the generator writes these protected fields itself) ----
struct ProbePlot : public PlotGenerator
{
    RiString &Field ( int index )
    {
        switch ( index ) {
            case 0: return act1scene3agent;
            case 1: return act1scene4agent;
            case 2: return act2scene1agent;
            case 3: return saveitforthejury_guytobeframed;
            case 4: return saveitforthejury_targetbankip;
            default: return tracer_lastknownip;
        }
    }
};

std::string PlotRoundTrip ( const std::string &text, int field )
{
    ProbePlot a, b;
    a.Field ( field ) = text;
    if ( !RiTextSaveLoad ( a, b ) ) return "";
    return b.Field ( field ).str ();
}

std::string Probe_PlotAct1Scene3Agent ( const std::string &text ) { return PlotRoundTrip ( text, 0 ); }
std::string Probe_PlotAct1Scene4Agent ( const std::string &text ) { return PlotRoundTrip ( text, 1 ); }
std::string Probe_PlotAct2Scene1Agent ( const std::string &text ) { return PlotRoundTrip ( text, 2 ); }
std::string Probe_PlotGuyToBeFramed ( const std::string &text )   { return PlotRoundTrip ( text, 3 ); }
std::string Probe_PlotTargetBankIp ( const std::string &text )    { return PlotRoundTrip ( text, 4 ); }
std::string Probe_PlotTracerLastKnownIp ( const std::string &text ) { return PlotRoundTrip ( text, 5 ); }
RI_REGISTER_TEXT_PROBE ( "plotgenerator.act1scene3agent", Probe_PlotAct1Scene3Agent );
RI_REGISTER_TEXT_PROBE ( "plotgenerator.act1scene4agent", Probe_PlotAct1Scene4Agent );
RI_REGISTER_TEXT_PROBE ( "plotgenerator.act2scene1agent", Probe_PlotAct2Scene1Agent );
RI_REGISTER_TEXT_PROBE ( "plotgenerator.saveitforthejury_guytobeframed", Probe_PlotGuyToBeFramed );
RI_REGISTER_TEXT_PROBE ( "plotgenerator.saveitforthejury_targetbankip", Probe_PlotTargetBankIp );
RI_REGISTER_TEXT_PROBE ( "plotgenerator.tracer_lastknownip", Probe_PlotTracerLastKnownIp );

// ---- game obituary (no setter: Evaluate () copies the player's handle) ----
std::string Probe_ObituaryName ( const std::string &text )
{
    GameObituary a, b;
    a.name = text;
    char reason [] = "probe";
    a.SetGameOverReason ( reason );
    if ( !RiTextSaveLoad ( a, b ) ) return "";
    return b.name.str ();
}
RI_REGISTER_TEXT_PROBE ( "gameobituary.name", Probe_ObituaryName );

// ---- bank account, access log ----
std::string Probe_BankAccountName ( const std::string &text )
{
    BankAccount a, b;
    a.SetOwner ( text.c_str () );
    if ( !RiTextSaveLoad ( a, b ) ) return "";
    return b.name.str ();
}
RI_REGISTER_TEXT_PROBE ( "bankaccount.name", Probe_BankAccountName );

std::string Probe_BankAccountPassword ( const std::string &text )
{
    BankAccount a, b;
    a.SetSecurity ( text.c_str (), 1 );
    if ( !RiTextSaveLoad ( a, b ) ) return "";
    return b.password.str ();
}
RI_REGISTER_TEXT_PROBE ( "bankaccount.password", Probe_BankAccountPassword );

std::string Probe_AccessLogFromIp ( const std::string &text )
{
    AccessLog a, b;
    Date when;
    a.SetProperties ( &when, text.c_str (), "probe" );
    if ( !RiTextSaveLoad ( a, b ) ) return "";
    return b.fromip.str ();
}
RI_REGISTER_TEXT_PROBE ( "accesslog.fromip", Probe_AccessLogFromIp );

std::string Probe_AccessLogFromName ( const std::string &text )
{
    AccessLog a, b;
    Date when;
    a.SetProperties ( &when, "127.0.0.1", text.c_str () );
    if ( !RiTextSaveLoad ( a, b ) ) return "";
    return b.fromname.str ();
}
RI_REGISTER_TEXT_PROBE ( "accesslog.fromname", Probe_AccessLogFromName );

}   // namespace

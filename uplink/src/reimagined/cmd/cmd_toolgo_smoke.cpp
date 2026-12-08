// ReImagined: smoke mode "cmdtoolgo" for tool.go and tool.finished (cmd_tools.cpp, docs/reimagined/COMMANDS.md).
// The task manager is hidden, as under Godot. Refusals; IP_Lookup adds an unknown address to the links;
// DNS_Lookup resolves a host name from DNS Root Server A; IP_Probe mails its report; Defrag runs; then on
// InterNIC (given a proxy and a firewall) Proxy_Disable and Firewall_Disable turn them off (judged by the
// suspicious log each leaves). Each tool
// reports tool.finished with its answer.

#include <stdio.h>
#include <string.h>
#include <string>
#include <vector>

#include "vanbakel.h"

#include "game/game.h"
#include "game/data/data.h"
#include "world/world.h"
#include "world/player.h"
#include "world/message.h"
#include "world/vlocation.h"
#include "world/computer/computer.h"
#include "world/computer/databank.h"
#include "world/computer/logbank.h"
#include "world/computer/recordbank.h"
#include "world/computer/securitysystem.h"

#include "reimagined/cmd/cmd.h"
#include "reimagined/cmd/events.h"
#include "reimagined/smoketest/smoketest.h"
#include "reimagined/taskmanager/dnsrules.h"
#include "reimagined/taskmanager/softwarerules.h"

#include "mmgr.h"

namespace {

#define FAILIF(cond, ...) do { if ( cond ) { char b_ [900]; snprintf ( b_, sizeof ( b_ ), __VA_ARGS__ ); error = "phase " + std::to_string ( s_phase ) + ": " + b_; return -1; } } while (0)

int s_phase = 0, s_wait = 0;
long long s_cursor = 0;
std::string s_lookupIp, s_dnsHost, s_dnsIp;
int s_probeMailsBefore = 0, s_proxyLogs = 0, s_firewallLogs = 0;

RiJson Run ( const char *name, const RiJson &args = RiJson::Object () ) { return RiCmdRun ( name, args ); }
std::string Code ( const RiJson &r ) { const RiJson *e = r.Get ( "error" ); return e ? e->GetString ( "code", "" ) : ""; }
std::string W ( const RiJson &r ) { return RiJsonWrite ( r ); }
const RiJson &Res ( const RiJson &r ) { static RiJson none = RiJson::Object (); const RiJson *x = r.Get ( "result" ); return x ? *x : none; }
RiJson Go ( const char *title, const std::string &input = "" )
{
    RiJson a = RiJson::Object ().Set ( "title", RiJson::Str ( title ) );
    if ( !input.empty () ) a.Set ( "input", RiJson::Str ( input ) );
    return Run ( "tool.go", a );
}

void Give ( Player *p, const char *title, float version )
{
    DataBank &db = p->gateway.databank;
    for ( int i = 0; i < db.GetDataSize (); ++i )
        if ( db.GetDataFile ( i ) && db.GetDataFile ( i )->title.str () == title && db.GetDataFile ( i )->version >= version ) return;
    Data *d = new Data ();
    d->SetTitle ( (char *) title );
    d->SetDetails ( DATATYPE_PROGRAM, 1, 0, 0, version, SOFTWARETYPE_OTHER );
    int at = db.FindValidPlacement ( d );
    if ( at < 0 ) { db.SetSize ( db.GetSize () + 4 ); at = db.FindValidPlacement ( d ); }
    db.PutData ( d, at );
}

int ProbeMails ( Player *p )
{
    int n = 0;
    for ( int i = 0; i < p->messages.Size (); ++i )
        if ( p->messages.ValidIndex ( i ) && p->messages.GetData ( i ) && strcmp ( p->messages.GetData ( i )->from, "IP Probe" ) == 0 ) ++n;
    return n;
}

// tool.finished events since the start, by tool name.
const RiJson *Finished ( const char *name, RiJson &events )
{
    events = RiEventsSince ( s_cursor, 1024 );
    const RiJson *list = events.Get ( "events" );
    for ( size_t i = 0; list && i < list->items.size (); ++i ) {
        const RiJson &e = list->items [i];
        const RiJson *d = e.Get ( "data" );
        if ( e.GetString ( "type", "" ) == "tool.finished" && d && d->GetString ( "name", "" ) == name ) return d;
    }
    return NULL;
}

int Smoke_Stage ( int, std::string &, std::string &error )
{
    Player *p = RiCmdInSession () ? game->GetWorld ()->GetPlayer () : NULL;
    FAILIF ( !p, "no agent" );
    switch ( s_phase ) {
    case 0: {
        if ( p->IsConnected () ) Run ( "connection.disconnect" );
        FAILIF ( Code ( Run ( "tool.go" ) ) != "bad_args", "tool.go with nothing not refused" );
        FAILIF ( Code ( Run ( "tool.go", RiJson::Object ().Set ( "pid", RiJson::Num ( -5 ) ) ) ) != "no_task", "tool.go on no task not refused" );
        FAILIF ( Code ( Go ( "File_Copier" ) ) != "wrong_tool", "tool.go on File_Copier not refused" );
        FAILIF ( Code ( Go ( "IP_Lookup" ) ) != "bad_args", "IP_Lookup with no input not refused" );
        FAILIF ( Code ( Go ( "Proxy_Disable" ) ) != "not_connected", "Proxy_Disable while not connected not refused" );
        FAILIF ( Code ( Run ( "tool.edit", RiJson::Object ().Set ( "pid", RiJson::Num ( -5 ) ) ) ) != "no_task", "tool.edit on no task not refused" );
        FAILIF ( Code ( Go ( "IP_Probe", "1.2.3.4" ) ) != "not_owned", "an unowned IP_Probe not refused" );

        Give ( p, "IP_Lookup", 1.0f );
        Give ( p, "IP_Probe", 3.0f );
        Give ( p, "DNS_Lookup", 2.0f );
        Give ( p, "Defrag", 1.0f );
        Give ( p, "Proxy_Disable", 5.0f );
        Give ( p, "Firewall_Disable", 5.0f );
        SvbRemoveInterface ();                  // as under the Godot front end: no task manager on screen
        s_cursor = RiEventLastSeq ();

        // an address the agent has no link to
        DArray<VLocation *> *locs = game->GetWorld ()->locations.ConvertToDArray ();
        for ( int i = 0; locs && i < locs->Size () && s_lookupIp.empty (); ++i ) {
            VLocation *vl = locs->ValidIndex ( i ) ? locs->GetData ( i ) : NULL;
            if ( vl && vl->GetComputer () && vl->listed && !p->HasLink ( vl->ip ) ) s_lookupIp = vl->ip.str ();
        }
        delete locs;
        FAILIF ( s_lookupIp.empty (), "the agent has a link to every listed address" );
        RiJson l = Go ( "IP_Lookup", s_lookupIp );
        FAILIF ( !l.GetBool ( "ok", false ) || Res ( l ).GetString ( "state", "" ) != "working" || !Res ( l ).GetBool ( "started", false ), "IP_Lookup: %s", W ( l ).c_str () );
        FAILIF ( Code ( Run ( "tool.go", RiJson::Object ().Set ( "pid", RiJson::Num ( Res ( l ).GetInt ( "pid", -1 ) ) ).Set ( "input", RiJson::Str ( "x" ) ) ) ) != "busy",
                 "tool.go on a working lookup not refused" );

        // a host name DNS Root Server A knows
        Computer *root = game->GetWorld ()->GetComputer ( (char *) RI_DNS_ROOT_A );
        for ( int i = 0; root && i < root->recordbank.records.Size () && s_dnsHost.empty (); ++i ) {
            Record *rec = root->recordbank.records.GetData ( i );
            const char *name = rec ? rec->GetField ( (char *) RECORDBANK_NAME ) : NULL;
            const char *addr = rec ? rec->GetField ( (char *) "Address" ) : NULL;
            if ( name && addr && game->GetWorld ()->GetVLocation ( (char *) addr ) ) { s_dnsHost = name; s_dnsIp = addr; }
        }
        FAILIF ( s_dnsHost.empty (), "DNS Root Server A has no host records" );
        RiJson d = Go ( "DNS_Lookup", s_dnsHost );
        FAILIF ( !d.GetBool ( "ok", false ), "DNS_Lookup: %s", W ( d ).c_str () );

        s_probeMailsBefore = ProbeMails ( p );
        RiJson pr = Go ( "IP_Probe", s_lookupIp );
        FAILIF ( !pr.GetBool ( "ok", false ), "IP_Probe: %s", W ( pr ).c_str () );
        RiJson df = Go ( "Defrag" );
        FAILIF ( !df.GetBool ( "ok", false ) || Res ( df ).GetString ( "state", "" ) != "working", "Defrag: %s", W ( df ).c_str () );
        s_wait = 0;
        s_phase = 1;
        return 250;
    }
    case 1: {
        RiJson ev1, ev2, ev3;                   // each answer points into its own event list
        const RiJson *l = Finished ( "IP_Lookup", ev1 );
        const RiJson *d = Finished ( "DNS_Lookup", ev2 );
        const RiJson *df = Finished ( "Defrag", ev3 );
        bool probed = ProbeMails ( p ) > s_probeMailsBefore;
        if ( !l || !d || !df || !probed ) {
            FAILIF ( ++s_wait > 120, "lookup %s, dns %s, defrag %s, probe mail %s", l ? "done" : "missing", d ? "done" : "missing", df ? "done" : "missing", probed ? "yes" : "no" );
            return 250;
        }
        FAILIF ( !l->GetBool ( "found", false ) || l->GetString ( "ip", "" ) != s_lookupIp || !p->HasLink ( (char *) s_lookupIp.c_str () ),
                 "IP_Lookup answer: %s", W ( *l ).c_str () );
        FAILIF ( !d->GetBool ( "found", false ) || d->GetString ( "ip", "" ) != s_dnsIp || d->GetString ( "query", "" ) != s_dnsHost,
                 "DNS_Lookup answer for %s (want %s): %s", s_dnsHost.c_str (), s_dnsIp.c_str (), W ( *d ).c_str () );
        FAILIF ( df->GetString ( "state", "" ) != "finished", "Defrag: %s", W ( *df ).c_str () );

        // InterNIC with a proxy and a firewall
        Computer *c = game->GetWorld ()->GetComputer ( game->GetWorld ()->GetVLocation ( (char *) IP_INTERNIC )->computer.c_str () );
        FAILIF ( !c, "no InterNIC" );
        if ( !c->security.IsRunning_Proxy () ) c->security.AddSystem ( SECURITY_TYPE_PROXY, 1 );
        if ( !c->security.IsRunning_Firewall () ) c->security.AddSystem ( SECURITY_TYPE_FIREWALL, 1 );
        for ( int i = 0; i < c->security.NumSystems (); ++i ) {
            SecuritySystem *ss = c->security.GetSystem ( i );
            if ( ss && ( ss->TYPE == SECURITY_TYPE_PROXY || ss->TYPE == SECURITY_TYPE_FIREWALL ) ) { ss->Enable (); ss->level = 1; }
            else if ( ss && ss->TYPE == SECURITY_TYPE_MONITOR ) ss->Disable ();
        }
        char ptext [128], ftext [128];
        RiSecurityToolLogText ( RI_LOGKIND_PROXY, ptext, sizeof ( ptext ) );
        RiSecurityToolLogText ( RI_LOGKIND_FIREWALL, ftext, sizeof ( ftext ) );
        for ( int i = 0; i < c->logbank.logs.Size (); ++i ) {
            AccessLog *log = c->logbank.logs.ValidIndex ( i ) ? c->logbank.logs.GetData ( i ) : NULL;
            if ( log && log->data1 && strcmp ( log->data1, ptext ) == 0 ) ++s_proxyLogs;
            if ( log && log->data1 && strcmp ( log->data1, ftext ) == 0 ) ++s_firewallLogs;
        }
        RiJson r = Run ( "connection.connect", RiJson::Object ().Set ( "ip", RiJson::Str ( IP_INTERNIC ) ).Set ( "hops", RiJson::Num ( 0 ) ) );
        FAILIF ( !r.GetBool ( "ok", false ), "connect: %s", W ( r ).c_str () );
        RiJson px = Go ( "Proxy_Disable" ), fw = Go ( "Firewall_Disable" );
        FAILIF ( !px.GetBool ( "ok", false ) || Res ( px ).GetString ( "state", "" ) != "analysing", "Proxy_Disable: %s", W ( px ).c_str () );
        FAILIF ( !fw.GetBool ( "ok", false ) || Res ( fw ).GetString ( "state", "" ) != "analysing", "Firewall_Disable: %s", W ( fw ).c_str () );
        s_wait = 0;
        s_phase = 2;
        return 250;
    }
    case 2: {
        RiJson ev1, ev2;
        const RiJson *px = Finished ( "Proxy_Disable", ev1 );
        const RiJson *fw = Finished ( "Firewall_Disable", ev2 );
        if ( !px || !fw ) {
            FAILIF ( ++s_wait > 240, "Proxy_Disable %s, Firewall_Disable %s", px ? "done" : "running", fw ? "done" : "running" );
            return 250;
        }
        FAILIF ( px->GetString ( "state", "" ) != "finished" || fw->GetString ( "state", "" ) != "finished", "disablers: %s / %s", W ( *px ).c_str (), W ( *fw ).c_str () );
        Computer *c = game->GetWorld ()->GetComputer ( game->GetWorld ()->GetVLocation ( (char *) IP_INTERNIC )->computer.c_str () );
        // What the disablers record: their suspicious log on the computer (A11). The systems themselves come
        // back on at the computer's next update (Computer::ChangeSecurityCodes), so they are no measure.
        int proxyLogs = 0, firewallLogs = 0;
        char ptext [128], ftext [128];
        RiSecurityToolLogText ( RI_LOGKIND_PROXY, ptext, sizeof ( ptext ) );
        RiSecurityToolLogText ( RI_LOGKIND_FIREWALL, ftext, sizeof ( ftext ) );
        for ( int i = 0; i < c->logbank.logs.Size (); ++i ) {
            AccessLog *log = c->logbank.logs.ValidIndex ( i ) ? c->logbank.logs.GetData ( i ) : NULL;
            if ( !log || !log->data1 ) continue;
            if ( strcmp ( log->data1, ptext ) == 0 ) ++proxyLogs;
            if ( strcmp ( log->data1, ftext ) == 0 ) ++firewallLogs;
        }
        FAILIF ( proxyLogs <= s_proxyLogs || firewallLogs <= s_firewallLogs, "no new disable logs on InterNIC: proxy %d -> %d, firewall %d -> %d",
                 s_proxyLogs, proxyLogs, s_firewallLogs, firewallLogs );
        Run ( "connection.disconnect" );
        SvbCreateInterface ( 335, 15 );        // the HUD's task manager back, as the harness had it
        RiSmokeLog ( "cmdtoolgo: looked up %s, resolved %s -> %s, probe mailed, defragged, disabled InterNIC's proxy and firewall",
                     s_lookupIp.c_str (), s_dnsHost.c_str (), s_dnsIp.c_str () );
        return 0;
    }
    }
    return 0;
}

const RiSmokeMode kMode = { "cmdtoolgo", Smoke_Stage, NULL, NULL, 0, NULL };
RI_REGISTER_SMOKE_MODE ( kMode );

}   // namespace

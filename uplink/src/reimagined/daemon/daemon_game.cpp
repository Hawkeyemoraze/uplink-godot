// ReImagined: Script Daemon over the real game (C3-AI): the DaemonHost, the per-frame
// tick, event commentary, the save extension, the software-menu entry and the HUD button.
// See docs/reimagined/DAEMON.md.

#include "stdafx.h"

#include <stdlib.h>
#include <string.h>

#include <map>
#include <string>
#include <vector>

#include "eclipse.h"
#include "vanbakel.h"
#include "soundgarden.h"
#include "redshirt.h"

#include "app/app.h"
#include "app/globals.h"
#include "app/miscutils.h"
#include "app/serialise.h"

#include "game/game.h"
#include "interface/interface.h"
#include "interface/localinterface/localinterface.h"
#include "interface/remoteinterface/remoteinterface.h"
#include "interface/localinterface/worldmap/worldmap_interface.h"
#include "interface/taskmanager/taskmanager.h"
#include "interface/taskmanager/uplinktask.h"
#include "world/world.h"
#include "world/player.h"
#include "world/vlocation.h"
#include "world/connection.h"
#include "world/message.h"
#include "world/computer/computer.h"
#include "world/computer/databank.h"
#include "world/company/companyuplink.h"
#include "world/company/mission.h"
#include "world/company/news.h"
#include "world/generator/missiongenerator.h"

#include "reimagined/core/hooks.h"
#include "reimagined/hardware/hwpresets.h"       // (HW) cpu preset <name>
#include "reimagined/core/hudbuttons.h"
#include "reimagined/core/saveext.h"
#include "reimagined/core/toolregistry.h"
#include "reimagined/localization/localization.h"
#include "reimagined/notes/notes.h"
#include "reimagined/routes/routes_game.h"
#include "reimagined/stats/lifestats.h"

#include "reimagined/daemon/daemon_api.h"
#include "reimagined/daemon/daemon_core.h"
#include "reimagined/daemon/daemon_game.h"
#include "reimagined/daemon/daemon_ids.h"

#define HUD_BUTTON "ri_c3ai_hud"

static Player *ThePlayer () { return game->GetWorld ()->GetPlayer (); }

static bool GameUp ()
{
    return game && game->IsRunning () && game->GetWorld () && game->GetWorld ()->GetPlayer ();
}

// Best installed version of a program, 0 if it is not in memory.
static float InstalledVersion ( const char *title )
{
    DataBank *db = &( ThePlayer ()->gateway.databank );
    float best = 0;
    for ( int i = 0; i < db->GetDataSize (); ++i ) {
        Data *d = db->GetDataFile ( i );
        if ( d && d->TYPE == DATATYPE_PROGRAM && strcmp ( d->title, title ) == 0 && d->version > best ) best = d->version;
    }
    return best;
}

// ---- the host -----------------------------------------------------------------

struct GameHost : DaemonHost
{
    int Tier ()
    {
        if ( !GameUp () ) return 0;
        float v = InstalledVersion ( RI_DAEMON_SOFTWARE );
        return v >= 3 ? 3 : v >= 2 ? 2 : v >= 1 ? 1 : 0;
    }

    void OwnedSoftware ( std::vector<DaemonProgram> &out )
    {
        out.clear ();
        DataBank *db = &( ThePlayer ()->gateway.databank );
        for ( int i = 0; i < db->GetDataSize (); ++i ) {
            Data *d = db->GetDataFile ( i );
            if ( !d || d->TYPE != DATATYPE_PROGRAM ) continue;
            if ( strcmp ( d->title, RI_DAEMON_SOFTWARE ) == 0 || !RiFindTool ( d->title ) ) continue;
            bool seen = false;
            for ( size_t k = 0; k < out.size (); ++k )
                if ( out [k].name == d->title.str () && out [k].version == d->version ) seen = true;
            if ( seen ) continue;
            DaemonProgram p;
            p.name = d->title;
            p.version = d->version;
            out.push_back ( p );
        }
    }

    void RunningPrograms ( std::vector<DaemonRunning> &out )
    {
        out.clear ();
        for ( int i = 0; i < SvbNumTasks (); ++i ) {
            TaskWrapper *tw = SvbGetTaskWrapperAtIndex ( i );
            if ( !tw || !tw->name || !tw->task ) continue;
            if ( strcmp ( tw->name, RI_DAEMON_SOFTWARE ) == 0 ) continue;
            DaemonRunning r;
            r.pid = tw->pid;
            r.name = tw->name;
            r.version = ( (UplinkTask *) tw->task )->version;
            r.share = SvbGetShare ( tw->pid );
            out.push_back ( r );
        }
    }

    bool Run ( const char *name, float version, std::string &err )
    {
        TaskManager *tm = game->GetInterface ()->GetTaskManager ();
        int refusal = tm->CheckCanRun ( (char *) name );
        if ( refusal == 1 ) {
            err = UT ( "reimagined.c3ai.tm_full", "the task manager is full. close something first." );
            return false;
        }
        if ( refusal != 0 ) {
            err = UT ( "reimagined.c3ai.tm_copies", "the task manager will not run another copy of that." );
            return false;
        }
        int before = SvbNumTasks ();
        tm->RunSoftware ( (char *) name, version );
        if ( SvbNumTasks () <= before ) return false;
        SgPlaySound ( RsArchiveFileOpen ( "sounds/runsoftware.wav" ), "sounds/runsoftware.wav", false );
        return true;
    }

    bool Stop ( int pid )
    {
        TaskWrapper *tw = SvbGetTaskWrapper ( pid );
        if ( !tw || !tw->name ) return false;
        // the story's own programs are not the daemon's to close
        if ( strcmp ( tw->name, "Tutorial" ) == 0 || strcmp ( tw->name, "Revelation" ) == 0 ) return false;
        SvbRemoveTask ( pid );
        return true;
    }

    bool HoldCpu ( int pid, double share ) { return SvbHoldShare ( pid, share ); }
    void ReleaseCpu ( int pid ) { SvbClearLimits ( pid ); }

    bool CpuPreset ( const char *name, std::string &said )       // (HW) reimagined/hardware/hwpresets.h
    {
        const RiCpuPresetStore &store = RiHwPresets ();
        char buf [256];
        if ( !name || !*name ) {
            if ( store.list.empty () ) { said = UT ( "reimagined.hw.daemon_no_presets", "no cpu presets saved. make one with the CPU button." ); return true; }
            std::string list;
            for ( size_t i = 0; i < store.list.size (); ++i ) { if ( i ) list += ", "; list += store.list [i].name; }
            UtFormat ( buf, sizeof ( buf ), UT ( "reimagined.hw.daemon_presets", "cpu presets: {1}." ), list.c_str () );
            said = buf;
            return true;
        }
        std::string error;
        if ( !RiHwPresetApply ( name, &error ) ) {
            for ( size_t i = 0; i < error.size (); ++i ) if ( error [i] >= 'A' && error [i] <= 'Z' ) error [i] = (char) ( error [i] - 'A' + 'a' );
            said = error;
            return false;
        }
        int i = store.Find ( name );
        UtFormat ( buf, sizeof ( buf ), UT ( "reimagined.hw.daemon_preset_on", "cpu preset {1}: {2}." ),
                   store.list [i].name.c_str (), RiCpuPresetSummary ( store.list [i], 3 ).c_str () );
        said = buf;
        for ( size_t k = 0; k < said.size (); ++k ) if ( said [k] >= 'A' && said [k] <= 'Z' ) said [k] = (char) ( said [k] - 'A' + 'a' );
        return true;
    }
    void CpuPresetOff () { RiHwPresetOff (); }

    bool Connected () { return ThePlayer ()->IsConnected (); }

    bool ReconnectLast ( std::string &err ) { return RiRouteReconnectLastQuiet ( err ); }
    bool ConnectRoute ( const char *name, std::string &err ) { return RiRouteConnectNamed ( name, err ); }

    bool Disconnect ()
    {
        // what the world map's Disconnect button does (the large map would be left
        // covered by the new remote screen, so it goes back to the small one first)
        if ( WorldMapInterface::IsVisibleWorldMapInterface () == WORLDMAP_LARGE )
            WorldMapInterface::CreateWorldMapInterface ( WORLDMAP_SMALL );
        ThePlayer ()->GetConnection ()->Disconnect ();
        ThePlayer ()->GetConnection ()->Reset ();
        game->GetInterface ()->GetRemoteInterface ()->RunNewLocation ();
        game->GetInterface ()->GetRemoteInterface ()->RunScreen ( 1 );
        return true;
    }

    DaemonTrace Trace ()
    {
        DaemonTrace t;
        t.tracker = (int) InstalledVersion ( "Trace_Tracker" );
        Connection *c = ThePlayer ()->GetConnection ();
        t.traced = c->Traced ();
        t.active = ThePlayer ()->IsConnected () && c->TraceInProgress () && !t.traced;
        if ( t.active ) {
            int size = c->GetSize ();
            if ( size > 1 ) t.percent = (int) ( 100.0f * (float) c->traceprogress / (float) ( size - 1 ) );
            if ( t.percent > 100 ) t.percent = 100;
            t.imminent = ( c->traceprogress >= size - 2 );
            t.seconds = ThePlayer ()->TimeRemaining ();
        }
        return t;
    }

    bool AddNote ( const char *text )
    {
        RiNotePage *page = RiNotesGetPage ( RI_NOTES_GENERAL_KEY, UT ( "reimagined.a5.general", "General" ) );
        return page && RiNotesAddItem ( page, text );
    }

    std::string Hint ()
    {
        LList<Mission *> &missions = ThePlayer ()->missions;
        Mission *pick = NULL;
        const std::string &focus = RiNotesGetFocus ();
        for ( int i = 0; i < missions.Size (); ++i ) {
            if ( !missions.ValidIndex ( i ) ) continue;
            Mission *m = missions.GetData ( i );
            if ( !pick || RiNotesMissionKey ( m->employer, m->contact, m->description ) == focus ) pick = m;
            if ( !focus.empty () && RiNotesMissionKey ( m->employer, m->contact, m->description ) == focus ) break;
        }
        if ( !pick ) return std::string ();

        const char *advice;
        switch ( pick->TYPE ) {
            case MISSION_STEALFILE:     advice = UT ( "reimagined.c3ai.hint.steal", "a copy job. get in, find the file on their file server, copy it to your memory, and send it to the employer. encrypted files need a decrypter first. clear the logs as you leave." ); break;
            case MISSION_DESTROYFILE:   advice = UT ( "reimagined.c3ai.hint.destroy", "a delete job. find every copy of the file on the target and delete it. the employer checks. clear the logs as you leave." ); break;
            case MISSION_FINDDATA:      advice = UT ( "reimagined.c3ai.hint.find", "an information job. the answer is in a record on a public database. look the person up, read the record, and mail the answer to the employer." ); break;
            case MISSION_CHANGEDATA:    advice = UT ( "reimagined.c3ai.hint.change", "a records job. find the record the contract names, change the field it names, and commit. databases like these log everything." ); break;
            case MISSION_FRAMEUSER:     advice = UT ( "reimagined.c3ai.hint.frame", "a framing job. leave evidence that points at the person named: a crime in their name, a log with their address. then let the authorities find it." ); break;
            case MISSION_TRACEUSER:     advice = UT ( "reimagined.c3ai.hint.trace", "a tracing job. somebody passed through the system the contract names. the logs there say where they came from. follow them back, hop by hop. deleted logs can be recovered." ); break;
            case MISSION_CHANGEACCOUNT: advice = UT ( "reimagined.c3ai.hint.account", "a bank job. you need the account and the access to it, then a transfer. banks trace fast, and the transfer log on both sides points at you." ); break;
            case MISSION_REMOVECOMPUTER:advice = UT ( "reimagined.c3ai.hint.computer", "a demolition job. the machine has to stop working: wipe its files and shut it down from the console. expect it to be watched." ); break;
            case MISSION_REMOVECOMPANY: advice = UT ( "reimagined.c3ai.hint.company", "a ruin job. the company has to stop existing. that means its machines, its money, or both." ); break;
            case MISSION_REMOVEUSER:    advice = UT ( "reimagined.c3ai.hint.user", "an arrest job. somebody has to end up in prison. criminal records decide who goes there." ); break;
            case MISSION_PAYFINE:       advice = UT ( "reimagined.c3ai.hint.fine", "a fine. pay it from your account before the deadline, or it gets worse." ); break;
            default:                    advice = UT ( "reimagined.c3ai.hint.special", "this one is not routine. read the mail again, every word. i have no script for it." ); break;
        }
        char buf [512];
        UtFormat ( buf, sizeof ( buf ), UT ( "reimagined.c3ai.hint.lead", "\"{1}\": {2}" ), pick->description, advice );
        return buf;
    }
};

static GameHost g_host;

static const char *DaemonUT ( const char *key, const char *english ) { return UT ( key, english ); }

static Daemon &TheDaemon ()
{
    Daemon &d = RiDaemon ();
    static bool wired = false;
    if ( !wired ) {
        wired = true;
        d.SetHost ( &g_host );
        DaemonSetTextFn ( DaemonUT );
    }
    return d;
}

// ---- event commentary -----------------------------------------------------------

struct Watch
{
    bool   primed;
    int    tier;
    bool   connected;
    int    missions;
    int    uplinkrating;
    int    uplinkscore;
    int    news;
    int    mail;
    int    balance;
    int    plot;
    double lastPoll;
    double lastBalance;
    double nextIdle;
    double lastSpoke;
    unsigned revision;
    std::map<std::string, double> topics;
};

static Watch g_watch;
static bool  g_panelShown = false;

static void ResetWatch ()
{
    g_watch.primed = false;
    g_watch.lastPoll = -1000;
    g_watch.lastBalance = -1000;
    g_watch.nextIdle = 0;
    g_watch.lastSpoke = 0;
    g_watch.revision = 0;
    g_watch.topics.clear ();
}

static double NowSeconds () { return EclGetAccurateTime () / 1000.0; }

static CompanyUplink *Uplink () { return (CompanyUplink *) game->GetWorld ()->GetCompany ( "Uplink" ); }

static int PlotMarker ()
{
    PlotGenerator &pg = game->GetWorld ()->plotgenerator;
    return pg.GetSpecialMissionsCompleted () * 8 + ( pg.revelation_releaseuncontrolled ? 1 : 0 )
           + ( pg.revelation_releasefailed ? 2 : 0 ) + ( pg.revelation_arcbusted ? 4 : 0 );
}

static void ConnectRemark ( Daemon &d )
{
    VLocation *vl = ThePlayer ()->GetRemoteHost ();
    Computer *c = vl ? vl->GetComputer () : NULL;
    if ( !c ) return;
    int ev = DVE_CONNECT;
    if ( c->GetOBJECTID () == OID_BANKCOMPUTER || ( c->TYPE & COMPUTER_TYPE_PUBLICBANKSERVER ) ) ev = DVE_CONNECT_BANK;
    else if ( c->GetOBJECTID () == OID_LANCOMPUTER || ( c->TYPE & COMPUTER_TYPE_LAN ) ) ev = DVE_CONNECT_LAN;
    else if ( strcmp ( c->companyname, "Government" ) == 0 ) ev = DVE_CONNECT_GOV;
    else if ( strcmp ( c->companyname, "Uplink" ) == 0 ) ev = DVE_CONNECT_UPLINK;
    d.Voice ( ev, c->name );
}

static void PollWorld ( Daemon &d, double now )
{
    Player *p = ThePlayer ();
    int tier = d.Tier ();
    bool connected = p->IsConnected ();
    int missions = p->missions.Size ();
    CompanyUplink *cu = Uplink ();
    int news = cu ? cu->news.Size () : 0;
    int mail = p->messages.Size ();
    int plot = PlotMarker ();

    if ( !g_watch.primed ) {
        g_watch.primed = true;
        g_watch.tier = tier;
        g_watch.connected = connected;
        g_watch.missions = missions;
        g_watch.uplinkrating = p->rating.uplinkrating;
        g_watch.uplinkscore = p->rating.uplinkscore;
        g_watch.news = news;
        g_watch.mail = mail;
        g_watch.balance = p->GetBalance ();
        g_watch.lastBalance = now;
        g_watch.plot = plot;
        g_watch.nextIdle = now + 240 + ( rand () % 240 );
        if ( tier > 0 ) {
            if ( d.IntroSeen () ) d.Voice ( DVE_BOOT );
            else { d.SetIntroSeen (); d.Voice ( DVE_FIRST_RUN ); }
        }
        return;
    }

    if ( tier > g_watch.tier ) {
        if ( !d.IntroSeen () ) { d.SetIntroSeen (); d.Voice ( DVE_FIRST_RUN ); }
        else d.Voice ( DVE_UPGRADE );
    }
    g_watch.tier = tier;
    if ( tier == 0 ) return;

    if ( connected && !g_watch.connected ) ConnectRemark ( d );
    g_watch.connected = connected;

    if ( p->rating.uplinkrating > g_watch.uplinkrating ) d.Voice ( DVE_PROMOTION, p->rating.GetUplinkRating () );
    else if ( missions > g_watch.missions ) d.Voice ( DVE_MISSION_ACCEPTED );
    else if ( missions < g_watch.missions && p->rating.uplinkscore > g_watch.uplinkscore ) d.Voice ( DVE_MISSION_DONE );
    g_watch.uplinkrating = p->rating.uplinkrating;
    if ( missions != g_watch.missions ) g_watch.uplinkscore = p->rating.uplinkscore;
    g_watch.missions = missions;

    if ( plot != g_watch.plot ) d.Voice ( DVE_PLOT );
    g_watch.plot = plot;

    if ( news > g_watch.news && cu && cu->news.ValidIndex ( 0 ) && cu->news.GetData ( 0 ) )
        d.Voice ( DVE_NEWS, cu->news.GetData ( 0 )->headline );
    g_watch.news = news;

    if ( mail > g_watch.mail && p->messages.ValidIndex ( mail - 1 ) && p->messages.GetData ( mail - 1 ) )
        d.Voice ( DVE_EMAIL, p->messages.GetData ( mail - 1 )->from );
    g_watch.mail = mail;

    if ( now - g_watch.lastBalance >= 5 ) {             // the balance walks every bank account: not every second
        g_watch.lastBalance = now;
        int balance = p->GetBalance ();
        if ( balance - g_watch.balance >= 3000 ) d.Voice ( DVE_MONEY_UP );
        else if ( g_watch.balance - balance >= 5000 ) d.Voice ( DVE_MONEY_DOWN );
        g_watch.balance = balance;
    }

    if ( d.Revision () != g_watch.revision ) {          // anything said or typed pushes idle chatter back
        g_watch.revision = d.Revision ();
        g_watch.nextIdle = now + 300 + ( rand () % 300 );
    }
    else if ( now >= g_watch.nextIdle && !connected ) {
        d.Voice ( DVE_IDLE );
        g_watch.nextIdle = now + 300 + ( rand () % 300 );
    }
}

static void UpdateHudCaption ( Daemon &d )
{
    Button *b = EclGetButton ( HUD_BUTTON );
    if ( !b ) return;
    const char *want = ( d.Unread () > 0 && !g_panelShown ) ? UT ( "reimagined.c3ai.hud_unread", "Dmn*" )
                                                            : UT ( "reimagined.c3ai.hud", "Dmn" );
    if ( !b->caption || strcmp ( b->caption, want ) != 0 ) b->SetCaption ( (char *) want );
}

static void Daemon_Tick ()
{
    if ( !GameUp () ) return;
    Daemon &d = TheDaemon ();
    double now = NowSeconds ();

    d.Tick ( now );

    if ( now - g_watch.lastPoll >= 1.0 || now < g_watch.lastPoll ) {
        g_watch.lastPoll = now;
        PollWorld ( d, now );
    }
    if ( g_panelShown ) d.MarkRead ();
    UpdateHudCaption ( d );
}

RI_REGISTER_TICK ( Daemon_Tick );

// ---- API ----------------------------------------------------------------------

void RiDaemonSubmit ( const std::string &line )
{
    if ( !GameUp () ) return;
    RiStatAdd ( "c3ai.orders", 1 );
    TheDaemon ().Submit ( line );
}

void RiDaemonPanelShown ( bool shown )
{
    g_panelShown = shown;
    if ( shown ) TheDaemon ().MarkRead ();
}

int RiDaemonTier ()
{
    return GameUp () ? TheDaemon ().Tier () : 0;
}

bool RiDaemonSay ( const char *topic, const char *text, bool urgent )
{
    if ( !GameUp () || !text || !*text ) return false;
    Daemon &d = TheDaemon ();
    if ( d.Tier () == 0 ) return false;
    double now = NowSeconds ();
    std::string key = topic ? topic : "";
    std::map<std::string, double>::iterator it = g_watch.topics.find ( key );
    if ( !key.empty () && it != g_watch.topics.end () && now - it->second < 120 && now >= it->second ) return false;
    unsigned before = d.Revision ();
    d.Remark ( text, urgent );
    if ( d.Revision () == before ) return false;
    if ( !key.empty () ) g_watch.topics [key] = now;
    return true;
}

void RiDaemonOpenPanel ()
{
    if ( !GameUp () || RiDaemonTier () == 0 ) return;
    LocalInterface *li = game->GetInterface ()->GetLocalInterface ();
    if ( li->InScreen () != SCREEN_RI_DAEMON ) li->RunScreen ( SCREEN_RI_DAEMON );
}

// ---- save extension -------------------------------------------------------------

static void Daemon_Save ( FILE *file ) { TheDaemon ().Save ( file ); }
static bool Daemon_Load ( FILE *file, int version ) { return TheDaemon ().Load ( file, version ); }
static void Daemon_Reset () { TheDaemon ().Reset (); ResetWatch (); }
static bool Daemon_ShouldSave () { return TheDaemon ().IntroSeen () || TheDaemon ().LineCount () > 0; }

static RiSaveExtRegistrar g_daemonSave ( "C3AI.daemon", 1, Daemon_Save, Daemon_Load, Daemon_Reset, Daemon_ShouldSave );

// ---- software menu entry: running "Script_Daemon" opens the panel -------------------

class DaemonLauncher : public UplinkTask
{
public:
    void Initialise () {}
    void Tick ( int )
    {
        RiDaemonOpenPanel ();
        game->GetInterface ()->GetTaskManager ()->SetTargetProgram ( -1 );
        SvbRemoveTask ( SvbLookupPID ( this ) );            // deletes this
    }
    void CreateInterface () {}
    void RemoveInterface () {}
    void ShowInterface () {}
    bool IsInterfaceVisible () { return false; }
};

RI_REGISTER_TOOL ( RI_DAEMON_SOFTWARE, DaemonLauncher, RI_TOOL_NONE );

// ---- HUD button -------------------------------------------------------------------

static bool DaemonHudVisible () { return RiDaemonTier () > 0; }

static const RiHudButton kDaemonButton = {
    HUD_BUTTON, "Dmn", "Talk to your Script Daemon",
    NULL, NULL, NULL, SCREEN_RI_DAEMON, NULL, DaemonHudVisible, 40
};
RI_REGISTER_HUD_BUTTON ( kDaemonButton );

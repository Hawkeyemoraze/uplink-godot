// ReImagined (B3): smoke mode "b3": plays both shipped storylines in the real game.
//
//   uplink --smoketest=b3
//
// Sinkhole from Wren's call to the ending (joining blocks the ARC / Arunmor offers,
// the outbreak is contained, the archive is burned), then Echoes from the first mail
// to the ending. Waiting times are skipped by running each beat directly; everything
// else goes through the same code as play: mail the player sends, files and records on
// real servers, the phone buttons. State must survive the real save / load.

#include <string.h>

#include <string>

#include "eclipse.h"

#include "app/app.h"
#include "game/game.h"
#include "game/data/data.h"
#include "world/world.h"
#include "world/player.h"
#include "world/message.h"
#include "world/company/company.h"
#include "world/company/mission.h"
#include "world/computer/computer.h"
#include "world/computer/databank.h"
#include "world/computer/recordbank.h"
#include "world/generator/plotgenerator.h"
#include "world/scheduler/eventscheduler.h"
#include "world/scheduler/runplotsceneevent.h"
#include "options/options.h"
#include "app/serialise.h"
#include "interface/interface.h"
#include "interface/localinterface/localinterface.h"

#include "reimagined/c3/taprules.h"
#include "reimagined/cond/cond.h"
#include "reimagined/cond/cond_game.h"
#include "reimagined/corresp/corresp.h"
#include "reimagined/corresp/corresp_ids.h"
#include "reimagined/corresp/phonecall.h"
#include "reimagined/puzzles/c5game.h"
#include "reimagined/puzzles/c5ids.h"
#include "reimagined/puzzles/c5screen.h"
#include "reimagined/smoketest/smoketest.h"
#include "reimagined/stats/lifestats.h"
#include "reimagined/story/story.h"
#include "reimagined/story/story_game.h"

namespace {

std::string g_error;

bool Fail ( const std::string &what ) { if ( g_error.empty () ) g_error = what; return false; }
#define NEED(cond, what)  do { if ( !(cond) ) return Fail ( what ); } while ( 0 )

World  *W () { return game->GetWorld (); }
Player *P () { return game->GetWorld ()->GetPlayer (); }

bool Click ( const char *name )
{
    Button *b = EclGetButton ( (char *) name );
    if ( !b || !b->HasMouseUpFunction () ) return false;
    b->MouseUp ();
    return true;
}

bool Ringing ()
{
    return game->GetInterface ()->GetLocalInterface ()->InScreen () == SCREEN_RI_CORRESP_PHONE && EclGetButton ( (char *) "ri_corresp_answer" );
}

// Answers the ringing phone and talks: at each line picks the first choice containing one of
// the wanted texts, else the first choice. Uses the screen's own buttons.
bool Talk ( const char *want1, const char *want2 = NULL )
{
    NEED ( Ringing () && Click ( "ri_corresp_answer" ) && RiCallActive (), "the phone could not be answered" );
    for ( int steps = 0; steps < 30 && RiCallActive (); ++steps ) {
        RiCallView v = RiCallCurrent ();
        if ( v.choices.empty () ) break;
        int pick = 0;
        for ( size_t i = 0; i < v.choices.size (); ++i )
            if ( ( want1 && v.choices [i].find ( want1 ) != std::string::npos ) || ( want2 && v.choices [i].find ( want2 ) != std::string::npos ) ) { pick = (int) i; break; }
        char name [64];
        snprintf ( name, sizeof ( name ), "ri_corresp_choice %d", pick );
        NEED ( Click ( name ), "a call choice has no button" );
    }
    if ( RiCallActive () ) Click ( "ri_corresp_hangup" );
    NEED ( !RiCallActive (), "the call did not end" );
    return true;
}

void Mail ( const std::string &to, const char *body, const char *attachment )
{
    Message *msg = new Message ();
    msg->SetTo ( (char *) to.c_str () );
    msg->SetFrom ( (char *) "PLAYER" );
    msg->SetSubject ( (char *) "Report" );
    msg->SetBody ( (char *) body );
    if ( attachment ) {
        Data *data = new Data ();
        data->SetTitle ( (char *) attachment );
        data->SetDetails ( DATATYPE_DATA, 1, 0, 0 );
        msg->AttachData ( data );
    }
    msg->Send ();
    RiStoryUpdateNow ();
}

bool HasFile ( const std::string &server, const char *title )
{
    Computer *c = RiCondFindComputer ( server );
    if ( !c ) return false;
    for ( int i = 0; i < c->databank.GetDataSize (); ++i )
        if ( c->databank.GetDataFile ( i ) && strcmp ( c->databank.GetDataFile ( i )->title, title ) == 0 ) return true;
    return false;
}

bool PutFile ( const std::string &server, const char *title )
{
    Computer *c = RiCondFindComputer ( server );
    if ( !c ) return false;
    Data *data = new Data ();
    data->SetTitle ( (char *) title );
    data->SetDetails ( DATATYPE_DATA, 1, 0, 0 );
    if ( c->databank.PutData ( data ) ) return true;
    c->databank.SetSize ( c->databank.GetSize () + 16 );
    return c->databank.PutData ( data ) != 0;
}

bool DeleteFile ( const std::string &server, const char *title )
{
    Computer *c = RiCondFindComputer ( server );
    if ( !c ) return false;
    bool found = false;
    for ( int i = c->databank.GetDataSize () - 1; i >= 0; --i )
        if ( c->databank.GetDataFile ( i ) && strcmp ( c->databank.GetDataFile ( i )->title, title ) == 0 ) { c->databank.RemoveDataFile ( i ); found = true; }
    return found;
}

bool HasMission ( const char *title )
{
    for ( int i = 0; i < P ()->missions.Size (); ++i )
        if ( P ()->missions.ValidIndex ( i ) && strcmp ( P ()->missions.GetData ( i )->description, title ) == 0 ) return true;
    return false;
}

bool HasMail ( const char *subject )
{
    for ( int i = 0; i < P ()->messages.Size (); ++i )
        if ( P ()->messages.ValidIndex ( i ) && P ()->messages.GetData ( i )->GetSubject () && strstr ( P ()->messages.GetData ( i )->GetSubject (), subject ) ) return true;
    return false;
}

bool Done ( const char *storyline, const char *mission ) { return RiStoryMissionState ( storyline, mission ) == RI_STORY_MISSION_DONE; }
bool Accepted ( const char *storyline, const char *mission ) { return RiStoryMissionState ( storyline, mission ) == RI_STORY_MISSION_ACCEPTED; }
std::string Var ( const char *storyline, const char *name ) { return RiStoryVar ( storyline, name ); }

bool Beat ( const char *storyline, const char *beat )
{
    NEED ( RiStoryRunBeat ( storyline, beat ), std::string ( "no beat " ) + storyline + ":" + beat );
    RiStoryUpdateNow ();
    return true;
}

// A C5 puzzle the story placed: known to the puzzle system, unsolved, and remembered by the storyline.
bool Placed ( const char *storyline, const char *puzzle )
{
    return RiC5Def ( puzzle ) && !RiC5IsSolved ( puzzle ) && Var ( storyline, ( std::string ( "c5.puzzle." ) + puzzle ).c_str () ) == "1";
}

// A puzzle stands in front of one of the server's screens.
bool Gated ( const std::string &server )
{
    Computer *c = RiCondFindComputer ( server );
    if ( !c ) return false;
    for ( int i = 0; i < c->screens.Size (); ++i )
        if ( c->screens.ValidIndex ( i ) && c->screens.GetData ( i ) && c->screens.GetData ( i )->GetOBJECTID () == OID_RI_C5_PUZZLESCREEN
             && ( (PuzzleHackScreen *) c->screens.GetData ( i ) )->gateindex == i ) return true;
    return false;
}

// What the puzzle screen reports when the player gets it wrong three times / gets it right.
void FailPuzzle ( const char *puzzle, const std::string &server )
{
    for ( int i = 0; i < 3; ++i ) RiC5RecordFailure ( puzzle, RiCondFindComputer ( server ) );
    RiStoryUpdateNow ();
}

// ---- Story delay option ----------------------------------------------------------------------

// The next waiting scene of the main plot.
UplinkEvent *PlotScene ()
{
    EventScheduler &sch = W ()->scheduler;
    for ( int i = 0; i < sch.events.Size (); ++i ) {
        UplinkEvent *e = sch.events.GetData ( i );
        if ( e && e->GetOBJECTID () == OID_RUNPLOTSCENEEVENT && ( (RunPlotSceneEvent *) e )->act >= 1 && ( (RunPlotSceneEvent *) e )->act <= 6 ) return e;
    }
    return NULL;
}

bool SameTime ( Date &a, Date &b )
{
    return a.GetYear () == b.GetYear () && a.GetMonth () == b.GetMonth () && a.GetDay () == b.GetDay () && a.GetHour () == b.GetHour () && a.GetMinute () == b.GetMinute ();
}

void SetDelay ( int days )
{
    app->GetOptions ()->SetOptionValue ( (char *) RI_STORY_DELAY_OPTION, days );
    RiStoryUpdateNow ();
}

bool StoryDelay ()
{
    NEED ( app->GetOptions ()->GetOption ( (char *) RI_STORY_DELAY_OPTION ), "the story delay option does not exist" );
    SetDelay ( 0 );
    NEED ( PlotScene () && RiStoryDelayApplied () == 0, "no plot scene is waiting in a new game" );
    Date base; base.SetDate ( &PlotScene ()->rundate );
    int events = W ()->scheduler.events.Size ();

    SetDelay ( 10 );
    Date want; want.SetDate ( &base ); want.AdvanceDay ( 10 );
    NEED ( RiStoryDelayApplied () == 10 && PlotScene () && SameTime ( PlotScene ()->rundate, want ), "a 10 day delay did not move the plot 10 days" );
    NEED ( W ()->scheduler.events.Size () == events, "delaying the plot lost or added events" );
    RiStoryUpdateNow ();
    NEED ( SameTime ( PlotScene ()->rundate, want ), "the delay was applied twice" );

    SetDelay ( 5 );             // lowering it brings the plot back by the difference
    want.SetDate ( &base ); want.AdvanceDay ( 5 );
    NEED ( RiStoryDelayApplied () == 5 && SameTime ( PlotScene ()->rundate, want ), "lowering the delay to 5 days did not move the plot back" );
    for ( int i = 1; i < W ()->scheduler.events.Size (); ++i )
        NEED ( !W ()->scheduler.events.GetData ( i )->rundate.Before ( &W ()->scheduler.events.GetData ( i - 1 )->rundate ), "the event queue is out of order after a delay" );
    return true;                // 5 days stay applied: the save must remember them
}

// ---- Sinkhole ------------------------------------------------------------------------------

bool SinkholeInvite ()
{
    const RiStorylineDef *s = RiStoryFind ( "sinkhole" ), *e = RiStoryFind ( "echoes" );
    NEED ( s && e, "the shipped storylines did not load" );
    NEED ( RiStoryValidate ( *s ) == 0 && RiStoryValidate ( *e ) == 0 && RiCorrespValidate () == 0, "the shipped storylines have data problems" );
    NEED ( !RiStoryStarted ( "sinkhole" ) && !RiStoryStarted ( "echoes" ), "a storyline started in a brand new game" );
    NEED ( StoryDelay (), g_error );
    NEED ( !RiStoryBlocksVanillaOffers (), "vanilla offers are blocked before the player joined" );

    RiStoryStart ( "sinkhole" );
    NEED ( Beat ( "sinkhole", "invite" ), g_error );
    NEED ( HasMail ( "Before the others reach you" ) && RiCorrespKnown ( "lattice.wren" ), "no invitation from Wren" );
    NEED ( Ringing (), "Wren is not ringing" );
    return true;
}

bool SinkholeJoin ()
{
    NEED ( Talk ( "I'm in.", "I'm listening." ), g_error );
    NEED ( RiStoryFlag ( "b3.lattice.joined" ) && !RiStoryFlag ( "b3.lattice.closed" ), "accepting Wren's offer did not join the Lattice" );
    NEED ( RiStoryBlocksVanillaOffers (), "joining the Lattice does not block the ARC / Arunmor offers" );
    RiJson lattice; std::string e;
    RiJsonParse ( "{ \"loyalty\": \"lattice\" }", lattice, e );
    NEED ( RiCondCheck ( lattice, 0, "b3 smoke" ), "loyalty is not 'lattice' after joining" );

    RiStoryUpdateNow ();
    NEED ( Accepted ( "sinkhole", "s1" ) && HasMission ( "Sinkhole: Dial Tone" ), "S1 was not given" );
    NEED ( HasFile ( "Meridian Telecom Subscriber Database", "Intercept export log" ), "the export log was not placed" );
    return true;
}

bool SinkholeMiddle ()
{
    Mail ( "wren@lattice.net", "here", "Intercept export log" );
    NEED ( Done ( "sinkhole", "s1" ), "S1 did not complete on the mailed log" );

    NEED ( Beat ( "sinkhole", "wrong_number" ), g_error );
    Computer *dns = RiCondFindComputer ( "DNS Root Server B" );
    Record *rec = dns ? RiCondFindRecord ( dns, Var ( "sinkhole", "exfil" ) ) : NULL;
    NEED ( Accepted ( "sinkhole", "s2" ) && rec && !Var ( "sinkhole", "sink.ip" ).empty (), "S2: no DNS entry or no sinkhole" );
    NEED ( RiCondFindComputer ( "Lattice Sinkhole" ), "the sinkhole server was not created" );
    RiStoryUpdateNow ();
    NEED ( Accepted ( "sinkhole", "s2" ), "S2 completed before the record was changed" );
    rec->ChangeField ( (char *) "Address", (char *) Var ( "sinkhole", "sink.ip" ).c_str () );
    RiStoryUpdateNow ();
    NEED ( Done ( "sinkhole", "s2" ), "S2 did not complete on the edited DNS record" );

    NEED ( Beat ( "sinkhole", "switchboard" ), g_error );
    std::string sw = Var ( "sinkhole", "switch.ip" );
    NEED ( Accepted ( "sinkhole", "s3" ) && RiCondFindComputer ( sw ), "S3: no switching centre" );
    NEED ( P ()->HasLink ( (char *) sw.c_str () ), "S3: no link to the switching centre" );
    NEED ( Placed ( "sinkhole", "sinkhole_switch" ), "S3: the patch panel puzzle was not placed" );
    // The slow way: three bad commits, then Wren points at the billing backup.
    NEED ( !HasFile ( "Meridian Telecom Subscriber Database", "Trunk routing backup" ), "S3: the backup exists before the player failed" );
    FailPuzzle ( "sinkhole_switch", sw );
    NEED ( RiC5FallbackOffered ( "sinkhole_switch" ) && RiStoryFlag ( "c5.fallback.sinkhole_switch" ), "S3: three failures did not offer the fallback" );
    NEED ( HasMail ( "Leave the panel" ) && HasFile ( "Meridian Telecom Subscriber Database", "Trunk routing backup" ), "S3: no fallback mail or backup file" );
    NEED ( Accepted ( "sinkhole", "s3" ), "S3 completed on failures alone" );
    Data *copy = new Data ();
    copy->SetTitle ( (char *) "Trunk routing backup" );
    copy->SetDetails ( DATATYPE_DATA, 1, 0, 0 );
    NEED ( P ()->gateway.databank.PutData ( copy ), "no room on the gateway" );
    RiStoryUpdateNow ();
    NEED ( Done ( "sinkhole", "s3" ), "S3 did not complete on the copied backup" );

    NEED ( Beat ( "sinkhole", "night_owl" ), g_error );
    Computer *owl = RiCondFindComputer ( "Night Owl Exchange" ), *cdr = RiCondFindComputer ( "Meridian Telecom Call Records" );
    NEED ( Accepted ( "sinkhole", "s4" ) && owl && RiCondFindRecord ( owl, "Night shift, usual terms" ), "S4: no board post" );
    Record *line = cdr ? RiCondFindRecord ( cdr, "Unregistered line 0733" ) : NULL;
    std::string mole = RiStoryCast ( "sinkhole", "mole" );
    NEED ( line && !mole.empty () && line->GetField ( (char *) "Intercept" ) && strstr ( line->GetField ( (char *) "Intercept" ), mole.c_str () ), "S4: the unregistered line does not name the mole" );
    Mail ( "wren@lattice.net", ( "It is " + mole ).c_str (), NULL );
    NEED ( RiStoryFlag ( "b3.lattice.mole_named" ) && RiCorrespKnown ( "lattice.mole" ) && Ringing (), "S4: naming the mole did not bring his call" );
    return true;
}

bool SinkholeMole ()
{
    NEED ( Talk ( "Work for us", "The Lattice has it" ), g_error );
    NEED ( RiStoryFlag ( "b3.lattice.informant" ) && Done ( "sinkhole", "s4" ) || ( RiStoryUpdateNow (), Done ( "sinkhole", "s4" ) ), "S4 did not complete on turning the mole" );
    NEED ( RiStatGet ( "b3.lattice.turned_mole" ) == 1, "the turned-mole stat is missing" );

    // The outbreak: the hook in Act 5 Scene 2 hands it to the storyline.
    NEED ( RiStoryTakesOverOutbreak (), "the Lattice does not take over the outbreak" );
    NEED ( !RiStoryContainsOutbreak (), "the outbreak is contained before the sinkhole is armed" );
    RiStoryUpdateNow ();
    NEED ( Accepted ( "sinkhole", "s5" ) && HasMail ( "CARRIER" ) && Ringing (), "S5 did not start with Wren's call" );
    return true;
}

bool SinkholeEnd ()
{
    NEED ( Talk ( "I'm on it." ), g_error );
    NEED ( Placed ( "sinkhole", "sinkhole_carrier" ), "S5: the carrier breach was not placed" );
    RiStoryUpdateNow ();
    NEED ( Accepted ( "sinkhole", "s5" ) && !RiStoryFlag ( "c5.fallback.sinkhole_carrier" ), "S5 moved before the breach was run" );
    RiC5RecordSolved ( "sinkhole_carrier", "", false, true );
    NEED ( Done ( "sinkhole", "s5" ) && RiStoryFlag ( "b3.lattice.sinkholed" ), "S5 did not complete" );
    NEED ( RiStoryContainsOutbreak (), "the armed sinkhole does not contain the outbreak" );
    NEED ( W ()->plotgenerator.revelation_releasefailed, "the vanilla plot does not know Revelation failed" );
    NEED ( game->IsRunning () && game->GameSpeed () != GAMESPEED_GAMEOVER, "the game ended although the sinkhole held" );

    NEED ( Beat ( "sinkhole", "hang_up" ), g_error );
    std::string sw = Var ( "sinkhole", "switch.ip" );
    // The trunk files are behind the patch panel the player gave up on in S3: finish it now.
    NEED ( !RiC5IsSolved ( "sinkhole_switch" ), "the patch panel is solved although S3 went the slow way" );
    RiC5RecordSolved ( "sinkhole_switch", "", false, false );
    NEED ( RiC5IsSolved ( "sinkhole_switch" ) && RiStoryFlag ( "c5.solved.sinkhole_switch" ), "solving the patch panel did not reach the story" );
    NEED ( Accepted ( "sinkhole", "s6" ) && HasFile ( "Meridian Telecom Subscriber Database", "Director export history" ), "S6 was not set up" );
    Computer *cdr = RiCondFindComputer ( "Meridian Telecom Call Records" );
    NEED ( cdr && cdr->recordbank.records.Size () > 10, "the call records are empty before the archive burns" );
    NEED ( DeleteFile ( sw, "CDR archive 1" ) && DeleteFile ( sw, "CDR archive 2" ), "S6: archives missing" );
    RiStoryUpdateNow ();
    NEED ( Accepted ( "sinkhole", "s6" ), "S6 completed with one archive left" );
    NEED ( DeleteFile ( sw, "CDR archive 3" ), "S6: archive 3 missing" );
    RiStoryUpdateNow ();
    NEED ( Done ( "sinkhole", "s6" ) && RiStoryFlag ( "b3.lattice.burned_archive" ), "S6 did not complete on the burned archive" );
    NEED ( cdr->recordbank.records.Size () == 0, "burning the archive left the call records (Device Tracker) intact" );

    NEED ( Beat ( "sinkhole", "epilogue" ), g_error );
    NEED ( RiStoryFlag ( "b3.ending.sinkhole" ) && RiStoryFlag ( "b3.postgame" ) && HasMail ( "Silence on the line" ), "no Sinkhole ending" );
    NEED ( RiStatGet ( "b3.ending.sinkhole" ) == 1 && RiStatGet ( "b3.lattice.burned_archive" ) == 1, "ending stats missing" );
    NEED ( game->GameSpeed () != GAMESPEED_GAMEOVER, "the Sinkhole ending ended the game" );
    return true;
}

// ---- Echoes --------------------------------------------------------------------------------

bool Echoes ()
{
    RiStoryStart ( "echoes" );
    NEED ( Beat ( "echoes", "residue" ), g_error );
    const char *res [] = { "r1.ip", "r2.ip", "r3.ip" };
    NEED ( Accepted ( "echoes", "e1" ) && HasMission ( "Echoes: clear the Revelation residue" ), "E1 was not given" );
    NEED ( Var ( "echoes", "r1.ip" ) != Var ( "echoes", "r2.ip" ) && Var ( "echoes", "r2.ip" ) != Var ( "echoes", "r3.ip" ) && Var ( "echoes", "r1.ip" ) != Var ( "echoes", "r3.ip" ), "E1: the three systems are not distinct" );
    for ( int i = 0; i < 3; ++i ) {
        NEED ( Accepted ( "echoes", "e1" ), "E1 completed early" );
        NEED ( DeleteFile ( Var ( "echoes", res [i] ), "Revelation" ), "E1: a system has no residue" );
        RiStoryUpdateNow ();
    }
    NEED ( Done ( "echoes", "e1" ), "E1 did not complete" );

    NEED ( Beat ( "echoes", "ledger" ), g_error );
    std::string casefile = "IBI case " + RiStoryCast ( "echoes", "arc_cfo" );
    NEED ( Accepted ( "echoes", "e2" ) && HasFile ( "IBI Case Files Database", casefile.c_str () ), "E2: no case file" );
    NEED ( Placed ( "echoes", "echoes_ledger_maze" ) && Gated ( "IBI Case Files Database" ), "E2: the case archive maze was not placed" );
    // The slow way: three lockouts, then the same file on the records annex.
    NEED ( !RiCondFindComputer ( "IBI Records Annex" ), "E2: the annex exists before the player failed" );
    FailPuzzle ( "echoes_ledger_maze", "IBI Case Files Database" );
    NEED ( RiStoryFlag ( "c5.fallback.echoes_ledger_maze" ) && HasMail ( "The ledger: another way" ), "E2: three failures did not offer the annex" );
    NEED ( RiCondFindComputer ( "IBI Records Annex" ) && HasFile ( Var ( "echoes", "annex.ip" ), casefile.c_str () ), "E2: no case file on the annex" );
    NEED ( P ()->HasLink ( (char *) Var ( "echoes", "annex.ip" ).c_str () ) && Accepted ( "echoes", "e2" ), "E2: no link to the annex, or done on failures alone" );
    Mail ( "internal@Arunmor.net", "attached", casefile.c_str () );
    NEED ( Done ( "echoes", "e2" ), "E2 did not complete on the mailed case file" );
    NEED ( !Gated ( "IBI Case Files Database" ) && !RiC5IsSolved ( "echoes_ledger_maze" ), "E2: the unsolved archive still stands in front of the evidence store" );

    NEED ( Beat ( "echoes", "leak" ), g_error );
    NEED ( Accepted ( "echoes", "e3" ), "E3 was not given" );
    RiJson tap; std::string e;
    RiJsonParse ( "{ \"tap_on\": \"Night Owl Exchange\" }", tap, e );
    NEED ( !RiCondCheck ( tap, 0, "b3 smoke" ), "tap_on is true without a tap" );
    Computer *owl = RiCondFindComputer ( "Night Owl Exchange" );
    NEED ( owl && RiTapInstall ( owl->ip, 1.0f, 1, 3 ) == RI_TAPINSTALL_OK && RiCondCheck ( tap, 0, "b3 smoke" ), "E3: the tap could not be installed" );
    NEED ( Beat ( "echoes", "capture" ), g_error );
    NEED ( HasMail ( "FAITH-SRC" ), "E3: no capture mail" );
    Mail ( "internal@Arunmor.net", "attached", "FAITH-SRC buyer list" );
    NEED ( RiStoryFlag ( "b3.echoes.loyal" ) && Done ( "echoes", "e3" ) && RiStoryFlag ( "b3.echoes.leak_closed" ), "E3 did not complete on the list sent to Arunmor" );

    NEED ( Beat ( "echoes", "inquiry" ), g_error );
    NEED ( Accepted ( "echoes", "e4" ), "E4 was not given" );
    std::string mole = RiStoryCast ( "echoes", "mole" );
    NEED ( Placed ( "echoes", "echoes_inquiry" ) && !mole.empty () && !RiStoryCast ( "echoes", "bystander" ).empty (), "E4: the forensics puzzle was not placed" );
    NEED ( Gated ( "IBI Case Files Database" ), "E4: the timeline does not gate the evidence store" );
    Mail ( "internal@Arunmor.net", ( "The leak was " + mole + "." ).c_str (), NULL );
    NEED ( Accepted ( "echoes", "e4" ) && !RiStoryFlag ( "b3.echoes.named_mole" ), "E4 took a mailed name although the timeline was never tried" );
    RiC5RecordSolved ( "echoes_inquiry", mole.c_str (), true, false );
    NEED ( Var ( "echoes", "c5.answer.echoes_inquiry" ) == mole, "E4: the story did not learn who was named" );
    NEED ( Done ( "echoes", "e4" ) && RiStoryFlag ( "b3.echoes.named_mole" ) && !RiStoryFlag ( "b3.echoes.framed_rival" ), "E4 did not complete on the right name" );

    NEED ( Beat ( "echoes", "last_cell" ), g_error );
    const char *cells [] = { "c1.ip", "c2.ip", "c3.ip" };
    // No slower path here: a failed breach is forgotten one game hour after the first failure.
    FailPuzzle ( "echoes_lastcell", Var ( "echoes", "c1.ip" ) );
    NEED ( RiC5Failures ( "echoes_lastcell" ) == 3 && !RiC5FallbackOffered ( "echoes_lastcell" ) && !RiStoryFlag ( "c5.fallback.echoes_lastcell" ), "E5 offers a fallback" );
    NEED ( !Var ( "echoes", "c5.reset_at.echoes_lastcell" ).empty (), "E5: a failure did not start the reset clock" );
    W ()->date.AdvanceMinute ( 59 );
    RiStoryUpdateNow ();
    NEED ( RiC5Failures ( "echoes_lastcell" ) == 3, "E5 reset before the hour was over" );
    W ()->date.AdvanceMinute ( 2 );
    RiStoryUpdateNow ();
    NEED ( RiC5Failures ( "echoes_lastcell" ) == 0 && Var ( "echoes", "c5.reset_at.echoes_lastcell" ).empty (), "E5 did not reset an hour after failing" );
    NEED ( Placed ( "echoes", "echoes_lastcell" ) && Gated ( Var ( "echoes", "c1.ip" ) ), "E5: the reset took the breach away" );
    for ( int i = 0; i < 3; ++i ) {
        NEED ( Accepted ( "echoes", "e5" ), "E5 is not open" );
        NEED ( DeleteFile ( Var ( "echoes", cells [i] ), "Andromeda core" ), "E5: a cell server has no core file" );
        RiStoryUpdateNow ();
    }
    NEED ( Placed ( "echoes", "echoes_lastcell" ) && Accepted ( "echoes", "e5" ), "E5 completed without the breach" );
    RiC5RecordSolved ( "echoes_lastcell", "", false, false );
    NEED ( Done ( "echoes", "e5" ), "E5 did not complete" );
    NEED ( Beat ( "echoes", "epilogue" ), g_error );
    NEED ( RiStoryFlag ( "b3.ending.echoes" ) && HasMail ( "Thank you" ), "no Echoes ending" );
    NEED ( RiStatGet ( "b3.endings_both" ) == 1, "finishing both storylines was not recorded" );
    // Shell companies behind story servers must never be offered as employers by the mission generator.
    const char *shells [] = { "Kite Data Services", "Tern Logistics", "Osprey Freight", "Lattice Collective" };
    for ( int i = 0; i < 4; ++i ) {
        Company *c = W ()->GetCompany ( (char *) shells [i] );
        NEED ( c && c->TYPE == COMPANYTYPE_UNKNOWN, std::string ( "story company is not a shell: " ) + shells [i] );
    }
    return true;
}

bool AfterLoad ( std::string &error )
{
    g_error.clear ();
    bool ok = RiStoryFlag ( "b3.ending.sinkhole" ) && RiStoryFlag ( "b3.ending.echoes" ) && RiStoryFlag ( "b3.lattice.joined" ) && RiStoryFlag ( "b3.lattice.informant" )
           && RiStoryFlag ( "c5.solved.sinkhole_carrier" ) && RiStoryFlag ( "c5.fallback.sinkhole_switch" ) && RiC5IsSolved ( "echoes_lastcell" ) && RiC5AnswerCorrect ( "echoes_inquiry" )
           && Done ( "sinkhole", "s6" ) && Done ( "echoes", "e5" ) && RiStoryBeatDone ( "echoes", "epilogue" )
           && RiCorrespKnown ( "lattice.wren" ) && RiCorrespKnown ( "lattice.mole" )
           && RiCondFindComputer ( "Meridian Switching Centre" ) && RiCondFindComputer ( "Lattice Sinkhole" ) && RiCondFindComputer ( "Osprey Freight Booking System" )
           && RiStoryCast ( "sinkhole", "mole" ) != "" && RiStoryBlocksVanillaOffers () && RiStoryContainsOutbreak ();
    if ( ok && RiStoryDelayApplied () != 5 ) { ok = false; error = "the applied story delay was not saved"; }
    else if ( !ok ) error = "story state was lost";
    SetDelay ( 0 );             // leave the option as shipped for the next run
    return ok;
}

int Stage ( int stage, std::string &shot, std::string &error )
{
    g_error.clear ();
    bool ok = false;
    LocalInterface *li = game->GetInterface ()->GetLocalInterface ();
    switch ( stage ) {
        case 0: ok = SinkholeInvite ();  shot = "b3-wren-ringing.bmp"; break;
        case 1: ok = SinkholeJoin ();    break;
        case 2: ok = SinkholeMiddle ();  shot = "b3-mole-ringing.bmp"; break;
        case 3: ok = SinkholeMole ();    shot = "b3-carrier.bmp"; break;
        case 4: ok = SinkholeEnd ();     break;
        case 5: ok = Echoes ();
                if ( li->InScreen () == SCREEN_RI_CORRESP_PHONE ) li->RunScreen ( SCREEN_NONE );
                break;
    }
    if ( !ok ) { error = g_error.empty () ? "unexpected stage" : g_error; return -1; }
    RiSmokeLog ( "b3: stage %d passed", stage );
    return stage == 5 ? 0 : 500;
}

const RiSmokeMode kMode = { "b3", Stage, AfterLoad };
RI_REGISTER_SMOKE_MODE ( kMode );

} // namespace

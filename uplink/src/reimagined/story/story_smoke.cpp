// ReImagined (F-COND / F-MAIL / F-BEATS): smoke mode "story".
//
//   uplink --smoketest=story
//
// Runs a small built-in storyline in the real game: a beat sends a mail, gives a
// mission and rings the phone; the call is answered and a choice is made through the
// real buttons; the player mails a file to the contact, which completes the mission
// and triggers the next beat. The state must then survive the real save / load.
// The storyline exists only in this mode, so it never appears in a player's game.

#include <string.h>

#include <string>

#include "eclipse.h"

#include "app/app.h"
#include "game/game.h"
#include "game/data/data.h"
#include "world/world.h"
#include "world/player.h"
#include "world/message.h"
#include "world/company/mission.h"
#include "world/computer/databank.h"
#include "interface/interface.h"
#include "interface/localinterface/localinterface.h"

#include "reimagined/cond/cond.h"
#include "reimagined/corresp/corresp.h"
#include "reimagined/corresp/corresp_ids.h"
#include "reimagined/corresp/phonecall.h"
#include "reimagined/data/rijson.h"
#include "reimagined/smoketest/smoketest.h"
#include "reimagined/story/story.h"
#include "reimagined/story/story_game.h"

namespace {

const char *kContacts =
"{ \"contacts\": ["
"   { \"id\": \"smoke.kestrel\", \"name\": \"Kestrel\", \"address\": \"kestrel@smoketest.net\","
"     \"default_reply\": { \"subject\": \"Busy\", \"body\": \"Not now, {player}.\" },"
"     \"expects\": [ { \"id\": \"word\", \"when\": { \"body_contains\": \"heron\" }, \"do\": [ { \"set_flag\": \"smoke.word\" } ] } ] } ],"
"  \"dialogues\": ["
"   { \"id\": \"smoke.hello\", \"contact\": \"smoke.kestrel\", \"lines\": ["
"      { \"id\": \"a\", \"say\": \"This is Kestrel. Is this line working, {player}?\", \"choices\": ["
"          { \"text\": \"Loud and clear.\", \"end\": true, \"actions\": [ { \"set_flag\": \"smoke.agreed\" } ] },"
"          { \"text\": \"Wrong number.\", \"end\": true, \"actions\": [ { \"set_flag\": \"smoke.refused\" } ] } ] } ] } ],"
"  \"mails\": [ { \"id\": \"smoke.brief\", \"from\": \"smoke.kestrel\", \"subject\": \"Smoke test briefing\","
"                \"body\": [ \"Hello {player}.\", \"Send me the file called Smoke token.\" ] } ] }";

const char *kStory =
"{ \"storyline\": { \"id\": \"smoke\", \"act\": 190, \"start\": \"manual\","
"   \"missions\": ["
"     { \"id\": \"token\", \"title\": \"Smoke test: send the token\", \"employer\": \"Smoke Test\", \"contact\": \"smoke.kestrel\", \"payment\": 4000,"
"       \"details\": \"Send the token file.\", \"full_details\": \"Mail the file called Smoke token to Kestrel.\","
"       \"reply\": { \"to\": \"smoke.kestrel\", \"attachment_title\": \"Smoke token\" },"
"       \"on_done\": [ { \"set_flag\": \"smoke.done\" } ] } ],"
"   \"beats\": ["
"     { \"id\": \"intro\", \"do\": [ { \"mail\": \"smoke.brief\" }, { \"mission\": \"token\" }, { \"call\": { \"dialogue\": \"smoke.hello\" } } ] },"
"     { \"id\": \"after\", \"after\": { \"mission\": \"token\" }, \"when\": { \"all\": [ { \"flag\": \"smoke.agreed\" }, { \"mission\": \"token\" } ] },"
"       \"do\": [ { \"set_flag\": \"smoke.after\" }, { \"money\": 1 } ] } ] } }";

bool Fail ( std::string &error, const char *what ) { error = what; return false; }

bool Click ( const char *name )
{
    Button *b = EclGetButton ( (char *) name );
    if ( !b || !b->HasMouseUpFunction () ) return false;
    b->MouseUp ();
    return true;
}

bool PlayerHasMissionTitled ( const char *title )
{
    Player *p = game->GetWorld ()->GetPlayer ();
    for ( int i = 0; i < p->missions.Size (); ++i )
        if ( p->missions.ValidIndex ( i ) && strcmp ( p->missions.GetData ( i )->description, title ) == 0 ) return true;
    return false;
}

bool PlayerHasMailTitled ( const char *subject )
{
    Player *p = game->GetWorld ()->GetPlayer ();
    for ( int i = 0; i < p->messages.Size (); ++i )
        if ( p->messages.ValidIndex ( i ) && p->messages.GetData ( i )->GetSubject () && strcmp ( p->messages.GetData ( i )->GetSubject (), subject ) == 0 ) return true;
    return false;
}

void SendPlayerMail ( const char *to, const char *subject, const char *body, const char *attachment )
{
    Message *msg = new Message ();
    msg->SetTo ( (char *) to );
    msg->SetFrom ( (char *) "PLAYER" );
    msg->SetSubject ( (char *) subject );
    msg->SetBody ( (char *) body );
    if ( attachment ) {
        Data *data = new Data ();
        data->SetTitle ( (char *) attachment );
        data->SetDetails ( DATATYPE_DATA, 1, 0, 0 );
        msg->AttachData ( data );
    }
    msg->Send ();
}

bool StateAfter ( std::string &error )
{
    if ( !RiStoryStarted ( "smoke" ) )                                       return Fail ( error, "storyline is not started" );
    if ( !RiStoryBeatDone ( "smoke", "intro" ) )                             return Fail ( error, "beat intro is not done" );
    if ( !RiStoryBeatDone ( "smoke", "after" ) )                             return Fail ( error, "beat after is not done" );
    if ( RiStoryMissionState ( "smoke", "token" ) != RI_STORY_MISSION_DONE ) return Fail ( error, "mission token is not done" );
    if ( !RiStoryFlag ( "smoke.agreed" ) || !RiStoryFlag ( "smoke.done" ) || !RiStoryFlag ( "smoke.after" ) || !RiStoryFlag ( "smoke.word" ) )
                                                                             return Fail ( error, "a story flag is missing" );
    if ( RiStoryFlag ( "smoke.refused" ) )                                   return Fail ( error, "the wrong call choice was recorded" );
    if ( !RiCorrespKnown ( "smoke.kestrel" ) )                               return Fail ( error, "the contact is no longer known" );
    if ( PlayerHasMissionTitled ( "Smoke test: send the token" ) )           return Fail ( error, "the finished mission is still in the list" );
    if ( RiCorrespPendingMails () != 1 )                                     return Fail ( error, "the queued reply is gone" );
    RiJson cond; std::string e;
    RiJsonParse ( "{ \"all\": [ { \"mission\": \"smoke.token\" }, { \"mail_received\": { \"subject_contains\": \"Smoke test briefing\" } } ] }", cond, e );
    if ( !RiCondCheck ( cond, 0, "story smoke" ) )                           return Fail ( error, "the condition over the finished story is false" );
    return true;
}

int g_balanceBefore = 0;

int Stage ( int stage, std::string &shot, std::string &error )
{
    Player *player = game->GetWorld ()->GetPlayer ();
    LocalInterface *li = game->GetInterface ()->GetLocalInterface ();

    switch ( stage ) {

        case 0: {
            RiJson j; std::string e;
            if ( !RiJsonParse ( kContacts, j, e ) || RiCorrespAddFromJson ( j, "story_smoke.cpp", "smoke" ) != 3 ) { error = "contacts did not load: " + e; return -1; }
            if ( !RiJsonParse ( kStory, j, e ) || !RiStoryAddFromJson ( j, "story_smoke.cpp", e ) ) { error = "storyline did not load: " + e; return -1; }
            if ( RiStoryValidate ( *RiStoryFind ( "smoke" ) ) != 0 || RiCorrespValidate () != 0 ) { error = "the smoke storyline has data problems"; return -1; }
            if ( RiStoryStarted ( "smoke" ) ) { error = "a manual storyline started by itself"; return -1; }

            g_balanceBefore = player->GetBalance ();
            RiStoryStart ( "smoke" );
            RiStoryUpdateNow ();

            if ( !RiStoryBeatDone ( "smoke", "intro" ) )                     { error = "beat intro did not run"; return -1; }
            if ( !PlayerHasMailTitled ( "Smoke test briefing" ) )            { error = "the briefing mail is not in the inbox"; return -1; }
            if ( !PlayerHasMissionTitled ( "Smoke test: send the token" ) )  { error = "the mission was not given"; return -1; }
            if ( RiStoryMissionState ( "smoke", "token" ) != RI_STORY_MISSION_ACCEPTED ) { error = "the mission is not accepted"; return -1; }
            if ( li->InScreen () != SCREEN_RI_CORRESP_PHONE || !EclGetButton ( (char *) "ri_corresp_answer" ) ) { error = "the phone is not ringing"; return -1; }
            if ( RiStoryBeatDone ( "smoke", "after" ) )                      { error = "beat after ran before its mission"; return -1; }
            shot = "story-ringing.bmp";
            return 600;
        }

        case 1:
            if ( !Click ( "ri_corresp_answer" ) )                 { error = "no Answer button"; return -1; }
            if ( !RiCallActive () || !EclGetButton ( (char *) "ri_corresp_choice 1" ) ) { error = "the call did not start with two choices"; return -1; }
            shot = "story-call.bmp";
            return 600;

        case 2:
            if ( !Click ( "ri_corresp_choice 0" ) )               { error = "no choice button"; return -1; }
            if ( RiCallActive () )                                { error = "the call did not end"; return -1; }
            if ( !RiStoryFlag ( "smoke.agreed" ) )                { error = "the choice's action did not run"; return -1; }
            if ( !EclGetButton ( (char *) "ri_corresp_mail 0" ) ) { error = "the contact list does not show the contact"; return -1; }
            shot = "story-contacts.bmp";
            return 600;

        case 3: {
            // A mail the contact does not expect: the default reply. One it expects: its actions.
            SendPlayerMail ( "kestrel@smoketest.net", "Hello", "nothing useful", NULL );
            RiStoryUpdateNow ();
            // The default reply comes 20 game minutes later: it sits in the saved queue across the save / load.
            if ( RiCorrespPendingMails () != 1 || PlayerHasMailTitled ( "Busy" ) ) { error = "the default reply is not queued"; return -1; }
            SendPlayerMail ( "kestrel@smoketest.net", "Word", "the word is heron", NULL );
            if ( !RiStoryFlag ( "smoke.word" ) )                  { error = "the expected mail was not recognised"; return -1; }
            if ( RiStoryMissionState ( "smoke", "token" ) != RI_STORY_MISSION_ACCEPTED ) { error = "the mission ended on the wrong mail"; return -1; }

            SendPlayerMail ( "kestrel@smoketest.net", "Token", "attached", "Smoke token" );
            RiStoryUpdateNow ();
            if ( player->GetBalance () != g_balanceBefore + 4000 + 1 ) { error = "the payment or the money action is wrong"; return -1; }
            if ( li->InScreen () == SCREEN_RI_CORRESP_PHONE ) li->RunScreen ( SCREEN_NONE );
            return StateAfter ( error ) ? 0 : -1;
        }
    }
    error = "unexpected stage";
    return -1;
}

const RiSmokeMode kMode = { "story", Stage, StateAfter };
RI_REGISTER_SMOKE_MODE ( kMode );

} // namespace

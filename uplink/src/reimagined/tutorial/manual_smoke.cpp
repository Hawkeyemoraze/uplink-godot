// ReImagined (C6-b): smoke mode "manual".
//
//   uplink --smoketest=manual
//
// Opens the manual from its toolbar screen, checks that software topics are listed, reads one,
// switches category, opens a topic by id (as the software shop's Manual link does), and
// screenshots the reading page.

#include <string.h>

#include "eclipse.h"

#include "app/app.h"
#include "game/game.h"
#include "interface/interface.h"
#include "interface/localinterface/localinterface.h"

#include "reimagined/smoketest/smoketest.h"
#include "reimagined/stats/lifestats.h"
#include "reimagined/tutorial/manual_interface.h"
#include "reimagined/tutorial/tutorial_ids.h"

namespace {

bool Click ( const char *name )
{
    Button *b = EclGetButton ( (char *) name );
    if ( !b || !b->HasMouseUpFunction () ) return false;
    b->MouseUp ();
    return true;
}

int Stage ( int stage, std::string &shot, std::string &error )
{
    LocalInterface *li = game->GetInterface ()->GetLocalInterface ();
    if ( stage == 0 ) {
        li->RunScreen ( SCREEN_RI_C6_MANUAL );
        return 300;
    }
    if ( stage == 1 ) {
        if ( !EclGetButton ( (char *) "ri_c6_man_title" ) ) { error = "the manual screen did not open"; return -1; }
        if ( !EclGetButton ( (char *) "ri_c6_man_row 0" ) ) { error = "the manual lists no software"; return -1; }
        if ( !Click ( "ri_c6_man_row 0" ) ) { error = "a topic does not click"; return -1; }
        if ( !EclGetButton ( (char *) "ri_c6_man_back" ) || !EclGetButton ( (char *) "ri_c6_man_row 0" ) ) { error = "reading a topic shows no text"; return -1; }
        if ( RiStatGet ( "c6.manual_opened" ) < 1 ) { error = "opening a topic was not counted"; return -1; }
        if ( !Click ( "ri_c6_man_back" ) || EclGetButton ( (char *) "ri_c6_man_back" ) ) { error = "Back did not return to the list"; return -1; }
        if ( !Click ( "ri_c6_man_cat" ) || !EclGetButton ( (char *) "ri_c6_man_row 0" ) ) { error = "the hardware category is empty"; return -1; }
        if ( !RiManualOpenTopic ( "sw.Password_Breaker" ) || !EclGetButton ( (char *) "ri_c6_man_back" ) ) { error = "opening a topic by id failed"; return -1; }
        if ( RiManualOpenTopic ( "sw.Nothing_Like_This" ) ) { error = "an unknown topic claims to exist"; return -1; }
        if ( EclGetButton ( (char *) "ri_c6_man_back" ) ) { error = "an unknown topic did not fall back to the list"; return -1; }
        RiManualOpenTopic ( "sys.trace" );
        shot = "manual.bmp";
        return 300;
    }
    li->RunScreen ( SCREEN_NONE );
    return 0;
}

const RiSmokeMode kMode = { "manual", Stage, NULL, NULL };
RI_REGISTER_SMOKE_MODE ( kMode );

} // namespace

// ReImagined (A10): Statistics and Achievements screen. See stats_interface.h.

#include "stdafx.h"

#include <GL/gl.h>
#include <GL/glu.h>

#include <string>
#include <vector>

#include "eclipse.h"

#include "app/app.h"
#include "app/globals.h"
#include "app/miscutils.h"
#include "app/opengl_interface.h"

#include "game/game.h"
#include "options/options.h"
#include "interface/interface.h"
#include "interface/localinterface/localinterface.h"

#include "reimagined/core/hudbuttons.h"
#include "reimagined/core/screenregistry.h"
#include "reimagined/localization/localization.h"
#include "reimagined/stats/lifestats.h"
#include "reimagined/achievements/achievements.h"
#include "reimagined/achievements/achievements_game.h"
#include "reimagined/achievements/achievements_ids.h"
#include "reimagined/achievements/statsrows.h"
#include "reimagined/achievements/stats_interface.h"

#define ROW_H 17

static int  g_page = 0;                 // 0 stats, 1 achievements
static int  g_top = 0;
static int  g_rows = 8;
static int  g_x0, g_y0, g_w, g_h;

static void Rebuild ();

static void RemoveRows ()
{
    for ( int i = 0; i < 64; ++i ) {
        char n [32];
        UplinkSnprintf ( n, sizeof ( n ), "ri_a10_label %d", i ); EclRemoveButton ( n );
        UplinkSnprintf ( n, sizeof ( n ), "ri_a10_value %d", i ); EclRemoveButton ( n );
    }
}

static void TitleClick ( Button * ) { game->GetInterface ()->GetLocalInterface ()->RunScreen ( SCREEN_NONE ); }

static void PageClick ( Button * )
{
    g_page = 1 - g_page;
    g_top = 0;
    Rebuild ();
}

static void ScrollClick ( Button *button )
{
    g_top += strcmp ( button->name, "ri_a10_up" ) == 0 ? -g_rows : g_rows;
    if ( g_top < 0 ) g_top = 0;
    Rebuild ();
}

static void Row ( int i, const char *label, const char *tip, const char *value )
{
    char l [32], v [32];
    UplinkSnprintf ( l, sizeof ( l ), "ri_a10_label %d", i );
    UplinkSnprintf ( v, sizeof ( v ), "ri_a10_value %d", i );
    int y = g_y0 + 44 + i * ROW_H;
    EclRegisterButton ( g_x0, y, g_w - 74, 15, (char *) label, (char *) tip, l );
    EclRegisterButtonCallbacks ( l, textbutton_draw, NULL, NULL, button_highlight );
    EclRegisterButton ( g_x0 + g_w - 70, y, 70, 15, (char *) value, (char *) tip, v );
    EclRegisterButtonCallbacks ( v, textbutton_draw, NULL, NULL, button_highlight );
}

static void SetCaption ( const char *name, const char *text )
{
    if ( EclGetButton ( (char *) name ) ) EclGetButton ( (char *) name )->SetCaption ( (char *) text );
}

static void Rebuild ()
{
    RemoveRows ();
    RiAchievementsCheck ( true );

    char status [128];
    if ( g_page == 0 ) {
        SetCaption ( "ri_a10_page", UT ( "reimagined.a10.page_stats", "Statistics (click for achievements)" ) );
        std::vector<RiStatRow> rows;
        RiStatsBuildRows ( RiStatsAll (), false, rows );
        if ( g_top >= (int) rows.size () ) g_top = 0;
        for ( int i = 0; i < g_rows && g_top + i < (int) rows.size (); ++i ) {
            const RiStatRow &r = rows [g_top + i];
            std::string label = r.label;
            const char *known = 0;
            // friendly labels are translated by key; unknown keys show as they are
            for ( std::map<std::string, long long>::const_iterator it = RiStatsAll ().begin (); it != RiStatsAll ().end (); ++it )
                if ( RiStatsKnownLabel ( it->first.c_str () ) && label == RiStatsKnownLabel ( it->first.c_str () ) ) {
                    known = UT ( ( "reimagined.a10.stat." + it->first ).c_str (), label.c_str () );
                    break;
                }
            Row ( i, known ? known : label.c_str (), UT ( "reimagined.a10.stat_tip", "Lifetime total over all your agents" ), r.value.c_str () );
        }
        UtFormat ( status, sizeof ( status ), UT ( "reimagined.a10.stat_count", "{1} counters. These never reset." ), UtArg ( (int) rows.size () ) );
    }
    else {
        SetCaption ( "ri_a10_page", UT ( "reimagined.a10.page_ach", "Achievements (click for statistics)" ) );
        int n = RiAchCount ();
        if ( g_top >= n ) g_top = 0;
        for ( int i = 0; i < g_rows && g_top + i < n; ++i ) {
            const RiAchDef *d = RiAchAt ( g_top + i );
            bool got = RiAchUnlocked ( d->id.c_str () );
            // ReImagined (A10): titles and descriptions are translatable per achievement id
            std::string label = std::string ( got ? "[x] " : "[ ] " ) + UT ( ( "reimagined.a10.ach." + d->id + ".title" ).c_str (), d->title.c_str () );
            Row ( i, label.c_str (), UT ( ( "reimagined.a10.ach." + d->id + ".desc" ).c_str (), d->description.c_str () ), got ? UT ( "reimagined.a10.unlocked", "unlocked" ) : UT ( "reimagined.a10.locked", "locked" ) );
        }
        UtFormat ( status, sizeof ( status ), UT ( "reimagined.a10.ach_count", "{1} of {2} unlocked" ), UtArg ( RiAchUnlockedCount () ), UtArg ( n ) );
    }
    SetCaption ( "ri_a10_status", status );
}

RiStatsInterface::RiStatsInterface () {}
RiStatsInterface::~RiStatsInterface () {}

void RiStatsInterface::Create ()
{
    if ( IsVisible () ) return;

    int screenw = app->GetOptions ()->GetOptionValue ( "graphics_screenwidth" );
    int screenh = app->GetOptions ()->GetOptionValue ( "graphics_screenheight" );
    int paneltop = (int) ( 100.0 * ( ( screenw * PANELSIZE ) / 188.0 ) + 30 );
    int panelwidth = (int) ( screenw * PANELSIZE );

    g_h = screenh - paneltop - 70;
    g_x0 = screenw - panelwidth;
    g_y0 = paneltop + 3;
    g_w = panelwidth - 7;
    g_rows = ( g_h - 44 - 26 ) / ROW_H;
    if ( g_rows < 3 ) g_rows = 3;
    if ( g_rows > 40 ) g_rows = 40;
    g_top = 0;

    LocalInterfaceScreen::CreateHeight ( g_h );

    EclRegisterButton ( g_x0, g_y0, g_w, 15, UT ( "reimagined.a10.title", "STATISTICS" ), UT ( "reimagined.a10.title_tip", "Close the statistics" ), "ri_a10_title" );
    EclRegisterButtonCallback ( "ri_a10_title", TitleClick );

    EclRegisterButton ( g_x0, g_y0 + 20, g_w - 56, 15, "", UT ( "reimagined.a10.page_tip", "Switch between statistics and achievements" ), "ri_a10_page" );
    EclRegisterButtonCallbacks ( "ri_a10_page", textbutton_draw, PageClick, button_click, button_highlight );
    EclRegisterButton ( g_x0 + g_w - 52, g_y0 + 20, 24, 15, "^", UT ( "reimagined.a10.up", "Earlier rows" ), "ri_a10_up" );
    EclRegisterButtonCallbacks ( "ri_a10_up", textbutton_draw, ScrollClick, button_click, button_highlight );
    EclRegisterButton ( g_x0 + g_w - 26, g_y0 + 20, 24, 15, "v", UT ( "reimagined.a10.down", "Later rows" ), "ri_a10_down" );
    EclRegisterButtonCallbacks ( "ri_a10_down", textbutton_draw, ScrollClick, button_click, button_highlight );

    EclRegisterButton ( g_x0, g_y0 + g_h - 22, g_w, 15, "", "", "ri_a10_status" );
    EclRegisterButtonCallbacks ( "ri_a10_status", textbutton_draw, NULL, NULL, NULL );

    Rebuild ();
}

void RiStatsInterface::Remove ()
{
    if ( !IsVisible () ) return;
    RemoveRows ();
    const char *names [] = { "ri_a10_title", "ri_a10_page", "ri_a10_up", "ri_a10_down", "ri_a10_status", NULL };
    for ( int i = 0; names [i]; ++i ) EclRemoveButton ( (char *) names [i] );
    LocalInterfaceScreen::Remove ();
}

void RiStatsInterface::Update () {}

bool RiStatsInterface::IsVisible ()
{
    return EclGetButton ( "ri_a10_title" ) != NULL;
}

int RiStatsInterface::ScreenID ()
{
    return SCREEN_RI_STATS;
}

RI_REGISTER_LOCAL_SCREEN ( SCREEN_RI_STATS, RiStatsInterface );

// The toolbar button. Its "visible" callback runs every frame while the HUD is shown,
// so it also drives the (throttled) achievement check.
static bool Stats_Visible ()
{
    RiAchievementsCheck ( false );
    return true;
}

static const RiHudButton kStatsButton = {
    "ri_a10_stats", "Stats", "Lifetime statistics and achievements",
    NULL, NULL, NULL, SCREEN_RI_STATS, NULL, Stats_Visible, 40
};
RI_REGISTER_HUD_BUTTON ( kStatsButton );

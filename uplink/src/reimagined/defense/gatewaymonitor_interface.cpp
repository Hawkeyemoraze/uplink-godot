// ReImagined (C1): Gateway Monitor screen and the HUD attack alert. See gatewaymonitor_interface.h.

#include "stdafx.h"

#include <GL/gl.h>
#include <GL/glu.h>

#include <stdio.h>
#include <string.h>

#include <string>
#include <vector>

#include "eclipse.h"

#include "app/app.h"
#include "app/globals.h"
#include "app/miscutils.h"
#include "app/opengl_interface.h"

#include "game/game.h"
#include "game/data/data.h"
#include "options/options.h"
#include "interface/interface.h"
#include "interface/localinterface/localinterface.h"
#include "interface/localinterface/hud_interface.h"
#include "world/world.h"
#include "world/player.h"

#include "reimagined/core/hooks.h"
#include "reimagined/core/hudbuttons.h"
#include "reimagined/core/screenregistry.h"
#include "reimagined/heat/heat.h"
#include "reimagined/heat/heat_game.h"
#include "reimagined/localization/localization.h"
#include "reimagined/defense/defense_ids.h"
#include "reimagined/defense/defense_game.h"
#include "reimagined/defense/gatewaymonitor_interface.h"

#define ROW_H       17
#define MAX_ROWS    40
#define ACT_W       62

#define PAGE_STATUS 0
#define PAGE_HARDEN 1
#define PAGE_RIVALS 2

#define ACT_NONE    0
#define ACT_REPAIR  1
#define ACT_BUY     2
#define ACT_REPORT  3

namespace {

struct Row
{
    std::string text, tip, action;
    int         kind, index;
    std::string name;           // hardware name for ACT_BUY
    Row () : kind ( ACT_NONE ), index ( -1 ) {}
};

int  g_page = PAGE_STATUS;
int  g_x0, g_y0, g_w, g_h, g_rows = 8;
std::vector<Row> g_shown;
std::string g_signature;
std::string g_message;

std::string F ( const char *tmpl, const char *a1 = NULL, const char *a2 = NULL, const char *a3 = NULL )
{
    char buffer [512];
    UtFormat ( buffer, sizeof ( buffer ), tmpl, a1, a2, a3 );
    return buffer;
}

std::string TimeOf ( long long minute )
{
    char t [16];
    UplinkSnprintf ( t, sizeof ( t ), "%02d:%02d", (int) ( ( minute / 60 ) % 24 ), (int) ( minute % 60 ) );
    return t;
}

const char *LevelWord ( int level )
{
    switch ( level ) {
        case RI_THREATLEVEL_RUMOURS:    return UT ( "reimagined.c1.threat_rumours", "rumours" );
        case RI_THREATLEVEL_INTEREST:   return UT ( "reimagined.c1.threat_interest", "interest" );
        case RI_THREATLEVEL_HOSTILE:    return UT ( "reimagined.c1.threat_hostile", "active hostility" );
        default:                        return UT ( "reimagined.c1.threat_quiet", "quiet" );
    }
}

std::string StatusLine ()
{
    const RiDefState &st = RiDefStateGet ();
    const RiThreat &t = st.threat;
    long long now = RiDefenseNow ();

    if ( t.active && t.stage == RI_STAGE_STRIKE && t.strike == RI_STRIKE_INTRUSION )
        return F ( UT ( "reimagined.c1.intrusion_bar", "INTRUSION by {1}: {2}%" ), RiDefenseAttackerLabel ().c_str (), UtArg ( (int) ( t.progress * 100.0 ) ) );
    if ( t.active && t.stage == RI_STAGE_STRIKE && t.strike == RI_STRIKE_BACKTRACE )
        return F ( UT ( "reimagined.c1.status_backtrace", "BACKTRACE by {1}: {2} node(s) passed" ), RiDefenseAttackerLabel ().c_str (), UtArg ( (int) t.progress ) );
    if ( st.floodUntil >= 0 ) {
        long long left = st.floodUntil - now;
        return F ( UT ( "reimagined.c1.status_flood", "FLOOD: bandwidth at {1}%, about {2}h left" ),
                   UtArg ( (int) ( RiDefenseBandwidthFactor () * 100.0 + 0.5 ) ), UtArg ( (int) ( ( left + 59 ) / 60 ) ) );
    }
    if ( t.active && t.stage == RI_STAGE_RECON )
        return F ( UT ( "reimagined.c1.status_recon", "Warning signs: {1}. Source: {2}" ), UtArg ( RiDefSignCount ( t.signs ) ), RiDefenseAttackerLabel ().c_str () );
    if ( st.framePlantedAt >= 0 )
        return UT ( "reimagined.c1.status_frame", "A planted record under your name is at the GCD" );
    if ( st.bountyUntil >= 0 )
        return F ( UT ( "reimagined.c1.status_bounty", "Bounty on your handle from {1}" ), RiHeatName ( st.bountyBy.c_str () ).c_str () );
    return UT ( "reimagined.c1.status_none", "No attack in progress" );
}

void BuildRows ( std::vector<Row> &rows )
{
    const RiDefState &st = RiDefStateGet ();

    if ( g_page == PAGE_STATUS ) {
        for ( size_t i = 0; i < st.damage.size (); ++i ) {
            const RiDefDamage &d = st.damage [i];
            Row r;
            r.index = (int) i;
            int cost = RiDefenseRepairCost ( (int) i );
            if ( d.type == RI_DAMAGE_CORRUPTED ) {
                r.text = F ( UT ( "reimagined.c1.corrupted", "CORRUPTED: {1}" ), d.file.title.c_str () );
                if ( d.repairDoneAt >= 0 )
                    r.text = F ( UT ( "reimagined.c1.repairing", "Repairing: {1}" ), d.file.title.c_str () );
                else {
                    r.kind = ACT_REPAIR;
                    r.action = cost > 0 ? F ( UT ( "reimagined.c1.repair_cost", "Fix {1}c" ), UtArg ( cost ) ) : std::string ( UT ( "reimagined.c1.repair", "Repair" ) );
                    r.tip = UT ( "reimagined.c1.repair_tip", "Repair this program so it runs again" );
                }
            }
            else {
                r.text = F ( UT ( "reimagined.c1.lost", "LOST: {1}" ), d.file.title.c_str () );
                if ( cost >= 0 ) {
                    r.kind = ACT_REPAIR;
                    r.action = UT ( "reimagined.c1.restore", "Restore" );
                    r.tip = UT ( "reimagined.c1.restore_tip", "Restore this file from the Backup Array" );
                }
            }
            rows.push_back ( r );
        }
        for ( int i = (int) st.log.size () - 1; i >= 0; --i ) {
            Row r;
            r.text = TimeOf ( st.log [i].minute ) + "  " + RiDefenseLogText ( st.log [i] );
            r.tip = r.text;
            rows.push_back ( r );
        }
        if ( rows.empty () ) {
            Row r;
            r.text = UT ( "reimagined.c1.log_empty", "Nothing has happened to your gateway yet." );
            rows.push_back ( r );
        }
    }
    else if ( g_page == PAGE_HARDEN ) {
        int n = RiGameDataHardwareCount ();
        const ComputerUpgrade *table = RiGameDataHardware ();
        for ( int i = 0; i < n; ++i ) {
            if ( table [i].TYPE != RI_HW_TYPE_DEFENSE ) continue;
            Row r;
            r.name = table [i].name;
            r.tip = table [i].description ? table [i].description : "";
            if ( RiDefenseOwnsHardware ( table [i].name ) )
                r.text = F ( UT ( "reimagined.c1.hw_installed", "{1} (installed)" ), table [i].name );
            else {
                r.text = table [i].name;
                r.kind = ACT_BUY;
                r.action = F ( UT ( "reimagined.c1.hw_buy", "{1}c" ), UtArg ( table [i].cost ) );
            }
            rows.push_back ( r );
        }
    }
    else {
        for ( size_t i = 0; i < st.rivals.size (); ++i ) {
            const RiRival &rv = st.rivals [i];
            // An attacker who has not been traced yet stays anonymous until the threat is over.
            if ( st.threat.active && st.threat.attacker == rv.key && st.threat.traceLevel < 2 ) continue;
            Row r;
            r.index = (int) i;
            if ( rv.jailed )            r.text = F ( UT ( "reimagined.c1.rival_jailed", "{1}: in jail" ), rv.alias.c_str () );
            else if ( rv.feudOver )     r.text = F ( UT ( "reimagined.c1.rival_over", "{1}: gave up" ), rv.alias.c_str () );
            else if ( !rv.ip.empty () ) r.text = F ( UT ( "reimagined.c1.rival_known", "{1}: gateway at {2}" ), rv.alias.c_str (), rv.ip.c_str () );
            else                        r.text = F ( UT ( "reimagined.c1.rival_unknown", "{1}: gateway unknown" ), rv.alias.c_str () );
            if ( !rv.jailed && RiDefenseHasCaseNotes ( (int) i ) ) {
                r.kind = ACT_REPORT;
                r.action = UT ( "reimagined.c1.report", "Report" );
                r.tip = UT ( "reimagined.c1.report_tip", "Hand their case notes to the authorities" );
            }
            else if ( !rv.jailed && !rv.feudOver )
                r.tip = UT ( "reimagined.c1.rival_tip", "Find their gateway with Counter Trace V3. Delete their tools to end it, or copy their case notes and report them" );
            rows.push_back ( r );
        }
        if ( rows.empty () ) {
            Row r;
            r.text = UT ( "reimagined.c1.rivals_empty", "No rival has come after you yet." );
            rows.push_back ( r );
        }
    }
    if ( (int) rows.size () > g_rows ) rows.resize ( g_rows );
}

void SetCaption ( const char *name, const std::string &text )
{
    Button *b = EclGetButton ( (char *) name );
    if ( b && ( !b->caption || text != b->caption ) ) b->SetCaption ( (char *) text.c_str () );
}

void RemoveRows ()
{
    for ( int i = 0; i < MAX_ROWS; ++i ) {
        char n [32];
        UplinkSnprintf ( n, sizeof ( n ), "ri_c1_row %d", i );  EclRemoveButton ( n );
        UplinkSnprintf ( n, sizeof ( n ), "ri_c1_act %d", i );  EclRemoveButton ( n );
    }
}

void Refresh ( bool force );

void ActionClick ( Button *button )
{
    int i = -1;
    if ( sscanf ( button->name, "ri_c1_act %d", &i ) != 1 || i < 0 || i >= (int) g_shown.size () ) return;
    const Row row = g_shown [i];
    std::string why;
    bool ok = false;
    if ( row.kind == ACT_REPAIR )       ok = RiDefenseRepair ( row.index, &why );
    else if ( row.kind == ACT_BUY )     ok = RiDefenseBuyHardware ( row.name.c_str (), &why );
    else if ( row.kind == ACT_REPORT )  ok = RiDefenseReportRival ( row.index, &why );
    g_message = ok ? std::string ( UT ( "reimagined.c1.done", "Done." ) ) : why;
    Refresh ( true );
}

void Refresh ( bool force )
{
    if ( !EclGetButton ( "ri_c1_title" ) ) return;

    SetCaption ( "ri_c1_threat", F ( UT ( "reimagined.c1.threat_line", "Threat: {1}" ), LevelWord ( RiDefenseThreatLevel () ) ) );
    SetCaption ( "ri_c1_status", StatusLine () );
    SetCaption ( "ri_c1_message", g_message );

    std::vector<Row> rows;
    BuildRows ( rows );
    std::string signature;
    for ( size_t i = 0; i < rows.size (); ++i ) signature += rows [i].text + "|" + rows [i].action + "\n";
    if ( !force && signature == g_signature ) return;
    g_signature = signature;
    g_shown = rows;

    RemoveRows ();
    int y = g_y0 + 82;
    for ( size_t i = 0; i < rows.size (); ++i ) {
        char n [32];
        bool act = rows [i].kind != ACT_NONE;
        UplinkSnprintf ( n, sizeof ( n ), "ri_c1_row %d", (int) i );
        EclRegisterButton ( g_x0, y + (int) i * ROW_H, act ? g_w - ACT_W - 3 : g_w, 15, (char *) rows [i].text.c_str (), (char *) rows [i].tip.c_str (), n );
        EclRegisterButtonCallbacks ( n, textbutton_draw, NULL, NULL, NULL );
        if ( act ) {
            UplinkSnprintf ( n, sizeof ( n ), "ri_c1_act %d", (int) i );
            EclRegisterButton ( g_x0 + g_w - ACT_W, y + (int) i * ROW_H, ACT_W, 15, (char *) rows [i].action.c_str (), (char *) rows [i].tip.c_str (), n );
            EclRegisterButtonCallbacks ( n, textbutton_draw, ActionClick, button_click, button_highlight );
        }
    }
}

void TitleClick ( Button * ) { game->GetInterface ()->GetLocalInterface ()->RunScreen ( SCREEN_NONE ); }

void PageClick ( Button *button )
{
    int page = 0;
    if ( sscanf ( button->name, "ri_c1_page %d", &page ) != 1 ) return;
    g_page = page;
    g_message.clear ();
    Refresh ( true );
}

void DisconnectClick ( Button * )
{
    std::string why;
    bool ok = RiDefenseDisconnectIntruder ( &why );
    g_message = ok ? std::string ( UT ( "reimagined.c1.disconnected", "Intruder disconnected." ) ) : why;
    Refresh ( true );
}

}

void GatewayMonitorInterface::Create ()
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
    g_rows = ( g_h - 82 - 22 ) / ROW_H;
    if ( g_rows < 3 ) g_rows = 3;
    if ( g_rows > MAX_ROWS ) g_rows = MAX_ROWS;

    LocalInterfaceScreen::CreateHeight ( g_h );

    EclRegisterButton ( g_x0, g_y0, g_w, 15, UT ( "reimagined.c1.monitor_title", "GATEWAY MONITOR" ), UT ( "reimagined.c1.monitor_title_tip", "Close the Gateway Monitor" ), "ri_c1_title" );
    EclRegisterButtonCallback ( "ri_c1_title", TitleClick );

    EclRegisterButton ( g_x0, g_y0 + 20, g_w, 15, "", UT ( "reimagined.c1.threat_tip", "How much attention you have drawn" ), "ri_c1_threat" );
    EclRegisterButtonCallbacks ( "ri_c1_threat", textbutton_draw, NULL, NULL, NULL );

    EclRegisterButton ( g_x0, g_y0 + 37, g_w - 98, 15, "", "", "ri_c1_status" );
    EclRegisterButtonCallbacks ( "ri_c1_status", textbutton_draw, NULL, NULL, NULL );
    EclRegisterButton ( g_x0 + g_w - 95, g_y0 + 37, 95, 15, UT ( "reimagined.c1.disconnect_intruder", "Disconnect" ),
                        UT ( "reimagined.c1.disconnect_intruder_tip", "Throw the intruder out of your gateway (needs a Gateway Firewall)" ), "ri_c1_disconnect" );
    EclRegisterButtonCallbacks ( "ri_c1_disconnect", textbutton_draw, DisconnectClick, button_click, button_highlight );

    int bw = ( g_w - 6 ) / 3;
    EclRegisterButton ( g_x0, g_y0 + 59, bw, 15, UT ( "reimagined.c1.page_status", "Status" ), UT ( "reimagined.c1.page_status_tip", "Damage and the event log" ), "ri_c1_page 0" );
    EclRegisterButton ( g_x0 + bw + 3, g_y0 + 59, bw, 15, UT ( "reimagined.c1.page_harden", "Harden" ), UT ( "reimagined.c1.page_harden_tip", "Buy hardening for your gateway" ), "ri_c1_page 1" );
    EclRegisterButton ( g_x0 + 2 * ( bw + 3 ), g_y0 + 59, bw, 15, UT ( "reimagined.c1.page_rivals", "Rivals" ), UT ( "reimagined.c1.page_rivals_tip", "The agents who have come after you" ), "ri_c1_page 2" );
    for ( int i = 0; i < 3; ++i ) {
        char n [32];
        UplinkSnprintf ( n, sizeof ( n ), "ri_c1_page %d", i );
        EclRegisterButtonCallback ( n, PageClick );
    }

    EclRegisterButton ( g_x0, g_y0 + g_h - 20, g_w, 15, "", "", "ri_c1_message" );
    EclRegisterButtonCallbacks ( "ri_c1_message", textbutton_draw, NULL, NULL, NULL );

    g_message.clear ();
    Refresh ( true );
}

void GatewayMonitorInterface::Remove ()
{
    if ( !IsVisible () ) return;
    RemoveRows ();
    const char *names [] = { "ri_c1_title", "ri_c1_threat", "ri_c1_status", "ri_c1_disconnect",
                             "ri_c1_page 0", "ri_c1_page 1", "ri_c1_page 2", "ri_c1_message", NULL };
    for ( int i = 0; names [i]; ++i ) EclRemoveButton ( (char *) names [i] );
    g_signature.clear ();
    g_shown.clear ();
    LocalInterfaceScreen::Remove ();
}

void GatewayMonitorInterface::Update ()
{
    Refresh ( false );
}

bool GatewayMonitorInterface::IsVisible ()
{
    return EclGetButton ( "ri_c1_title" ) != NULL;
}

int GatewayMonitorInterface::ScreenID ()
{
    return SCREEN_RI_C1_MONITOR;
}

RI_REGISTER_LOCAL_SCREEN ( SCREEN_RI_C1_MONITOR, GatewayMonitorInterface );

static const RiHudButton kMonitorButton = {
    "ri_c1_monitor", "Def", "Gateway Monitor: threats, damage and hardening",
    NULL, NULL, NULL, SCREEN_RI_C1_MONITOR, NULL, RiDefenseMonitorUnlocked, 45
};
RI_REGISTER_HUD_BUTTON ( kMonitorButton );

// ---- HUD alert: flashes while someone is tracing or inside the gateway ----------------

static void AlertDraw ( Button *button, bool highlighted, bool clicked )
{
    bool on = ( (long long) ( EclGetAccurateTime () / 500.0 ) ) % 2 == 0;
    glBegin ( GL_QUADS );
        if ( on ) glColor4f ( 0.8f, 0.1f, 0.1f, 1.0f ); else glColor4f ( 0.3f, 0.0f, 0.0f, 1.0f );
        glVertex2i ( button->x, button->y );
        glVertex2i ( button->x + button->width, button->y );
        glVertex2i ( button->x + button->width, button->y + button->height );
        glVertex2i ( button->x, button->y + button->height );
    glEnd ();
    text_draw ( button, highlighted, clicked );
    if ( highlighted || clicked ) { glColor4f ( 1.0f, 1.0f, 1.0f, 1.0f ); border_draw ( button ); }
}

static void AlertClick ( Button * )
{
    LocalInterface *li = game->GetInterface ()->GetLocalInterface ();
    if ( li->InScreen () != SCREEN_RI_C1_MONITOR ) li->RunScreen ( SCREEN_RI_C1_MONITOR );
}

static void Alert_Tick ()
{
    bool want = game && game->IsRunning () && game->GetInterface () && game->GetInterface ()->GetLocalInterface () &&
                game->GetInterface ()->GetLocalInterface ()->GetHUD ()->IsVisible () && RiDefenseInboundTrace ();
    Button *b = EclGetButton ( "ri_c1_alert" );
    if ( want && !b ) {
        int screenw = app->GetOptions ()->GetOptionValue ( "graphics_screenwidth" );
        EclRegisterButton ( screenw / 2 - 110, 40, 220, 15, "", UT ( "reimagined.c1.alert_tip", "Open the Gateway Monitor" ), "ri_c1_alert" );
        EclRegisterButtonCallbacks ( "ri_c1_alert", AlertDraw, AlertClick, button_click, button_highlight );
        b = EclGetButton ( "ri_c1_alert" );
    }
    else if ( !want && b ) {
        EclRemoveButton ( "ri_c1_alert" );
        return;
    }
    if ( !b ) return;
    const char *text = RiDefenseUnderAttack () ? UT ( "reimagined.c1.alert_attack", "GATEWAY UNDER ATTACK" )
                                               : UT ( "reimagined.c1.alert_inbound", "INBOUND TRACE DETECTED" );
    if ( !b->caption || strcmp ( b->caption, text ) != 0 ) b->SetCaption ( (char *) text );
    EclDirtyButton ( "ri_c1_alert" );
}
RI_REGISTER_TICK ( Alert_Tick );

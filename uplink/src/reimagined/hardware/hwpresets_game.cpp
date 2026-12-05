// ReImagined (HW): CPU presets, game side: the store's save block, applying a preset to the
// running tasks (and again whenever a task starts or stops), and the panel behind the "CPU"
// toolbar button. Rules: hwpresets.h / hwpresets.cpp (pure).

#include "stdafx.h"

#include <GL/gl.h>
#include <GL/glu.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <algorithm>
#include <string>
#include <vector>

#include "eclipse.h"
#include "vanbakel.h"
#include "taskwrapper.h"

#include "app/app.h"
#include "app/globals.h"
#include "app/opengl.h"
#include "app/miscutils.h"
#include "app/opengl_interface.h"
#include "game/game.h"
#include "options/options.h"
#include "world/world.h"
#include "world/player.h"
#include "world/computer/gateway.h"

#include "reimagined/core/hooks.h"
#include "reimagined/core/hudbuttons.h"
#include "reimagined/core/saveext.h"
#include "reimagined/hardware/hwpresets.h"
#include "reimagined/localization/localization.h"
#include "reimagined/taskmanager/taskmodel.h"
#include "reimagined/ui/themedraw.h"     // ReImagined (GW-7): glass panels

#include "mmgr.h"

namespace {

RiCpuPresetStore g_store;
std::vector<int> g_seen;            // pids the active preset was last applied to
bool             g_open = false;
std::string      g_status;

void Presets_Reset () { g_store.Clear (); g_seen.clear (); }
void Presets_Save ( FILE *file ) { g_store.Save ( file ); }
bool Presets_Load ( FILE *file, int /*version*/ ) { g_seen.clear (); return g_store.Load ( file ); }

RI_REGISTER_SAVE_EXTENSION ( "HW.presets", 1, Presets_Save, Presets_Load, Presets_Reset );

bool GameReady ()
{
    return game && game->GetWorld () && game->GetWorld ()->GetPlayer ();
}

std::vector<RiCpuTaskView> Tasks ()
{
    std::vector<RiCpuTaskView> out;
    int n = SvbNumTasks ();
    for ( int i = 0; i < n; ++i ) {
        TaskWrapper *tw = SvbGetTaskWrapperAtIndex ( i );
        if ( !tw || !tw->name ) continue;
        RiCpuTaskView v;
        v.pid = tw->pid;
        v.tool = tw->name;
        v.share = SvbGetShare ( tw->pid );
        out.push_back ( v );
    }
    return out;
}

std::vector<int> Pids ( const std::vector<RiCpuTaskView> &tasks )
{
    std::vector<int> p;
    for ( size_t i = 0; i < tasks.size (); ++i ) p.push_back ( tasks[i].pid );
    std::sort ( p.begin (), p.end () );
    return p;
}

void ApplyActive ()
{
    std::vector<RiCpuTaskView> tasks = Tasks ();
    g_seen = Pids ( tasks );
    if ( g_store.active < 0 || g_store.active >= (int) g_store.list.size () ) return;
    std::vector<RiCpuTaskOrder> plan = RiCpuPresetPlan ( g_store.list [g_store.active], tasks );
    for ( size_t i = 0; i < plan.size (); ++i ) {
        if ( plan[i].clear ) SvbClearLimits ( plan[i].pid );
        else SvbHoldShare ( plan[i].pid, plan[i].hold );
    }
}

void ReleaseAll ()
{
    std::vector<RiCpuTaskView> tasks = Tasks ();
    for ( size_t i = 0; i < tasks.size (); ++i ) SvbClearLimits ( tasks[i].pid );
    g_seen.clear ();
}

void PanelRefresh ();

// The active preset follows the task list: a tool that starts or stops changes the split.
void Presets_Tick ()
{
    if ( !GameReady () ) return;
    if ( g_store.active < 0 ) return;
    if ( !RiHwPresetsAllowed () ) return;
    if ( Pids ( Tasks () ) != g_seen ) ApplyActive ();
}

RI_REGISTER_TICK ( Presets_Tick );

// ---- panel ---------------------------------------------------------------------------

#define PANEL_W 470
#define PANEL_H 250
#define NAME_BOX "ri_hw_ps_name"

void PanelDraw ( Button *button, bool, bool )
{
    bool glassPanel = RiGlassPanelBox ( button->x, button->y, button->width, button->height );   // ReImagined (GW-7)
    if ( !glassPanel ) {

    glBegin ( GL_QUADS );
        SetColour ( "PanelBackgroundA" );  glVertex2i ( button->x, button->y + button->height );
        SetColour ( "PanelBackgroundB" );  glVertex2i ( button->x, button->y );
        SetColour ( "PanelBackgroundA" );  glVertex2i ( button->x + button->width, button->y );
        SetColour ( "PanelBackgroundB" );  glVertex2i ( button->x + button->width, button->y + button->height );
    glEnd ();

    }
    SetColour ( "PanelBorder" );
    if ( !glassPanel ) border_draw ( button );   // ReImagined (GW-7)
}

int ScreenW () { return app->GetOptions ()->GetOptionValue ( "graphics_screenwidth" ); }
int ScreenH () { return app->GetOptions ()->GetOptionValue ( "graphics_screenheight" ); }

void Text ( int x, int y, int w, int h, const char *caption, const char *name )
{
    EclRegisterButton ( x, y, w, h, (char *) caption, (char *) "", (char *) name );
    EclRegisterButtonCallbacks ( (char *) name, textbutton_draw, NULL, NULL, NULL );
}

void Push ( int x, int y, int w, int h, const char *caption, const char *tip, const char *name, void (*click) ( Button * ) )
{
    EclRegisterButton ( x, y, w, h, (char *) caption, (char *) tip, (char *) name );
    EclRegisterButtonCallbacks ( (char *) name, textbutton_draw, click, button_click, button_highlight );
}

void RowName ( char *buf, size_t size, const char *what, int i ) { snprintf ( buf, size, "ri_hw_ps_%s %d", what, i ); }

void PanelClose ()
{
    static const char *names [] = { "ri_hw_ps_bg", "ri_hw_ps_title", "ri_hw_ps_close", "ri_hw_ps_namelabel", NAME_BOX,
                                    "ri_hw_ps_save", "ri_hw_ps_off", "ri_hw_ps_status", NULL };
    for ( int i = 0; names [i]; ++i ) EclRemoveButton ( (char *) names [i] );
    for ( int i = 0; i < RI_CPU_PRESET_MAX; ++i ) {
        char n [48];
        RowName ( n, sizeof ( n ), "row", i ); EclRemoveButton ( n );
        RowName ( n, sizeof ( n ), "sum", i ); EclRemoveButton ( n );
        RowName ( n, sizeof ( n ), "del", i ); EclRemoveButton ( n );
    }
    g_open = false;
}

void CloseClick ( Button * ) { PanelClose (); }

int RowOf ( Button *button )
{
    int i = -1;
    const char *sp = button && button->name ? strrchr ( button->name, ' ' ) : NULL;
    if ( sp ) i = atoi ( sp + 1 );
    return i;
}

void ApplyClick ( Button *button )
{
    int i = RowOf ( button );
    if ( i < 0 || i >= (int) g_store.list.size () ) return;
    std::string error;
    char buf [256];
    if ( RiHwPresetApply ( g_store.list [i].name, &error ) ) {
        UtFormat ( buf, sizeof ( buf ), UT ( "reimagined.hw.preset_applied", "Preset {1} is active." ), g_store.list [i].name.c_str () );
        g_status = buf;
    }
    else g_status = error;
    PanelRefresh ();
}

void DeleteClick ( Button *button )
{
    int i = RowOf ( button );
    if ( i < 0 || i >= (int) g_store.list.size () ) return;
    char buf [256];
    UtFormat ( buf, sizeof ( buf ), UT ( "reimagined.hw.preset_deleted", "Preset {1} deleted." ), g_store.list [i].name.c_str () );
    RiHwPresetDelete ( g_store.list [i].name );
    g_status = buf;
    PanelRefresh ();
}

void SaveClick ( Button * )
{
    Button *box = EclGetButton ( (char *) NAME_BOX );
    std::string typed = ( box && box->caption ) ? box->caption : "";
    std::string error;
    char buf [256];
    if ( RiHwPresetSave ( typed, &error ) ) {
        UtFormat ( buf, sizeof ( buf ), UT ( "reimagined.hw.preset_saved", "Saved the current split as {1}." ), RiCpuPresetCleanName ( typed ).c_str () );
        g_status = buf;
        EclRegisterCaptionChange ( (char *) NAME_BOX, (char *) g_store.FreeName ().c_str () );
    }
    else g_status = error;
    PanelRefresh ();
}

void OffClick ( Button * )
{
    RiHwPresetOff ();
    g_status = UT ( "reimagined.hw.preset_off", "No preset: the Task Manager splits the CPU." );
    PanelRefresh ();
}

void PanelRefresh ()
{
    if ( !g_open ) return;
    const int x = ScreenW () / 2 - PANEL_W / 2, y = ScreenH () / 2 - PANEL_H / 2;
    for ( int i = 0; i < RI_CPU_PRESET_MAX; ++i ) {
        char row [48], sum [48], del [48];
        RowName ( row, sizeof ( row ), "row", i );
        RowName ( sum, sizeof ( sum ), "sum", i );
        RowName ( del, sizeof ( del ), "del", i );
        EclRemoveButton ( row ); EclRemoveButton ( sum ); EclRemoveButton ( del );
        int ry = y + 36 + i * 22;
        if ( i >= (int) g_store.list.size () ) {
            if ( i == (int) g_store.list.size () && i == 0 )
                Text ( x + 12, ry, PANEL_W - 24, 18, UT ( "reimagined.hw.preset_none", "No presets yet. Set the CPU bar the way you like it, then save it below." ), sum );
            continue;
        }
        const RiCpuPreset &p = g_store.list [i];
        std::string caption = ( i == g_store.active ? "> " : "" ) + p.name;
        Push ( x + 12, ry, 130, 18, caption.c_str (), UT ( "reimagined.hw.preset_apply_tip", "Switch the CPU to this preset" ), row, ApplyClick );
        Text ( x + 148, ry, PANEL_W - 148 - 40, 18, RiCpuPresetSummary ( p, 3 ).c_str (), sum );
        Push ( x + PANEL_W - 34, ry, 22, 18, "X", UT ( "reimagined.hw.preset_delete_tip", "Delete this preset" ), del, DeleteClick );
    }
    EclRegisterCaptionChange ( (char *) "ri_hw_ps_status", (char *) g_status.c_str () );
}

void PanelOpen ()
{
    if ( EclGetButton ( (char *) "ri_hw_ps_bg" ) ) { PanelClose (); return; }
    g_open = true;
    g_status = g_store.active >= 0 ? "" : UT ( "reimagined.hw.preset_hint", "A preset holds each tool at its share. Tools it does not name share the rest." );
    const int x = ScreenW () / 2 - PANEL_W / 2, y = ScreenH () / 2 - PANEL_H / 2;
    EclRegisterButton ( x, y, PANEL_W, PANEL_H, (char *) "", (char *) "", (char *) "ri_hw_ps_bg" );
    EclRegisterButtonCallbacks ( (char *) "ri_hw_ps_bg", PanelDraw, NULL, NULL, NULL );
    Text ( x + 8, y + 6, PANEL_W - 50, 20, UT ( "reimagined.hw.preset_title", "CPU presets" ), "ri_hw_ps_title" );
    Push ( x + PANEL_W - 28, y + 6, 20, 16, "X", UT ( "reimagined.hw.preset_close", "Close" ), "ri_hw_ps_close", CloseClick );

    int by = y + 36 + RI_CPU_PRESET_MAX * 22 + 10;
    Text ( x + 12, by, 45, 18, UT ( "reimagined.hw.preset_name", "Name" ), "ri_hw_ps_namelabel" );
    EclRegisterButton ( x + 60, by, 130, 18, (char *) g_store.FreeName ().c_str (), UT ( "reimagined.hw.preset_name_tip", "Type a name for the preset" ), (char *) NAME_BOX );
    EclRegisterButtonCallbacks ( (char *) NAME_BOX, textbutton_draw, NULL, button_click, button_highlight );
    EclMakeButtonEditable ( (char *) NAME_BOX );
    Push ( x + 200, by, 160, 18, UT ( "reimagined.hw.preset_save", "Save current split" ), UT ( "reimagined.hw.preset_save_tip", "Remember how the CPU is shared between the running programs" ), "ri_hw_ps_save", SaveClick );
    Push ( x + PANEL_W - 92, by, 80, 18, UT ( "reimagined.hw.preset_off_button", "Preset off" ), UT ( "reimagined.hw.preset_off_tip", "Let the Task Manager split the CPU again" ), "ri_hw_ps_off", OffClick );
    Text ( x + 12, by + 28, PANEL_W - 24, 30, "", "ri_hw_ps_status" );
    PanelRefresh ();
}

void HudClick ( Button * ) { PanelOpen (); }
bool HudVisible () { return RiHwPresetsAllowed (); }

const RiHudButton kPresetButton = {
    "ri_hw_presets", "CPU", "CPU presets: switch how the processor is shared in one click",
    NULL, NULL, NULL,
    0, HudClick, HudVisible, 58
};
RI_REGISTER_HUD_BUTTON ( kPresetButton );

}   // namespace

// ---- public ---------------------------------------------------------------------------

const RiCpuPresetStore &RiHwPresets () { return g_store; }

bool RiHwPresetsAllowed ()
{
    if ( !GameReady () ) return false;
    return RiTaskTierInfo ( game->GetWorld ()->GetPlayer ()->gateway.GetTaskManagerTier () ).limitcontrols;
}

bool RiHwPresetSave ( const std::string &name, std::string *error )
{
    if ( !RiHwPresetsAllowed () ) {
        if ( error ) *error = UT ( "reimagined.hw.preset_need_scheduler", "CPU presets need a Task Manager Scheduler." );
        return false;
    }
    std::string clean = RiCpuPresetCleanName ( name );
    if ( clean.empty () ) {
        if ( error ) *error = UT ( "reimagined.hw.preset_bad_name", "Type a name first: letters, digits, - and _." );
        return false;
    }
    std::vector<RiCpuTaskView> tasks = Tasks ();
    if ( tasks.empty () ) {
        if ( error ) *error = UT ( "reimagined.hw.preset_no_tasks", "Nothing is running. Start the programs and set their shares first." );
        return false;
    }
    std::string activename = g_store.active >= 0 ? g_store.list [g_store.active].name : "";
    if ( !g_store.Put ( RiCpuPresetCapture ( clean, tasks ), NULL ) ) {
        if ( error ) {
            char buf [160];
            UtFormat ( buf, sizeof ( buf ), UT ( "reimagined.hw.preset_full", "All {1} preset slots are in use. Delete one first." ), UtArg ( RI_CPU_PRESET_MAX ) );
            *error = buf;
        }
        return false;
    }
    g_store.active = activename.empty () ? -1 : g_store.Find ( activename );
    return true;
}

bool RiHwPresetApply ( const std::string &name, std::string *error )
{
    if ( !RiHwPresetsAllowed () ) {
        if ( error ) *error = UT ( "reimagined.hw.preset_need_scheduler", "CPU presets need a Task Manager Scheduler." );
        return false;
    }
    int i = g_store.Find ( name );
    if ( i < 0 ) {
        if ( error ) {
            char buf [160];
            UtFormat ( buf, sizeof ( buf ), UT ( "reimagined.hw.preset_unknown", "There is no preset called {1}." ), name.c_str () );
            *error = buf;
        }
        return false;
    }
    g_store.active = i;
    ApplyActive ();
    if ( g_open ) PanelRefresh ();
    return true;
}

bool RiHwPresetDelete ( const std::string &name )
{
    int i = g_store.Find ( name );
    if ( i < 0 ) return false;
    bool wasactive = ( i == g_store.active );
    g_store.Remove ( i );
    if ( wasactive ) ReleaseAll ();
    return true;
}

void RiHwPresetOff ()
{
    if ( g_store.active < 0 ) return;
    g_store.active = -1;
    if ( GameReady () ) ReleaseAll ();
    if ( g_open ) PanelRefresh ();
}

void RiHwPresetPanelToggle () { PanelOpen (); }

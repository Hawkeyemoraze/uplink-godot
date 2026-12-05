// ReImagined (HW): modern hardware, game side. See hwgame.h and hwmodel.h.

#include <stdio.h>
#include <string.h>
#include <math.h>

#include <algorithm>
#include <string>
#include <vector>

#include "eclipse.h"
#include "vanbakel.h"
#include "taskwrapper.h"

#include "app/app.h"
#include "app/globals.h"
#include "app/miscutils.h"

#include "game/game.h"
#include "game/data/data.h"

#include "world/world.h"
#include "world/player.h"
#include "world/message.h"
#include "world/company/companyuplink.h"
#include "world/company/sale.h"
#include "world/computer/gateway.h"
#include "world/computer/databank.h"
#include "world/computer/gatewaydef.h"

#include "interface/interface.h"
#include "interface/localinterface/localinterface.h"
#include "interface/localinterface/memory_interface.h"

#include "reimagined/core/saveext.h"
#include "reimagined/data/gamedata.h"
#include "reimagined/data/rijson.h"
#include "reimagined/hardware/hwgame.h"
#include "reimagined/hardware/hwmodel.h"
#include "reimagined/localization/localization.h"

namespace {

RiHwModel g_model;
bool      g_loaded = false;
double    g_carry = 0.0;             // fractional CPU ticks carried to the next cycle
bool      g_arrange = false;         // auto-arrange files; saved in "HW.state" (on for new agents)

void State_Reset () { g_arrange = false; }

void State_Save ( FILE *file )
{
    int v = g_arrange ? 1 : 0;
    fwrite ( &v, sizeof ( v ), 1, file );
}

bool State_Load ( FILE *file, int /*version*/ )
{
    int v = 0;
    if ( fread ( &v, sizeof ( v ), 1, file ) != 1 ) return false;
    g_arrange = ( v != 0 );
    return true;
}

RI_REGISTER_SAVE_EXTENSION ( "HW.state", 1, State_Save, State_Load, State_Reset );

void HardwareFileFn ( const RiJson &root, const std::string &source, int /*layer*/, void *context )
{
    std::vector<std::string> &w = *(std::vector<std::string> *) context;
    g_model.AddHardwareFile ( root, source, w );
}

void ModelFileFn ( const RiJson &root, const std::string &source, int /*layer*/, void *context )
{
    std::vector<std::string> &w = *(std::vector<std::string> *) context;
    g_model.AddModelFile ( root, source, w );
}

bool GameReady ()
{
    return game && game->GetWorld () && game->GetWorld ()->GetPlayer ();
}

Gateway &TheGateway () { return game->GetWorld ()->GetPlayer ()->gateway; }

std::vector<std::string> Installed ( Gateway &g )
{
    std::vector<std::string> v;
    for ( int i = 0; i < g.hardware.Size (); ++i )
        if ( g.hardware.ValidIndex ( i ) && g.hardware.GetData ( i ) ) v.push_back ( g.hardware.GetData ( i ) );
    return v;
}

void SetInstalled ( Gateway &g, const std::vector<std::string> &names )
{
    for ( int i = 0; i < g.hardware.Size (); ++i )
        if ( g.hardware.ValidIndex ( i ) ) delete [] g.hardware.GetData ( i );
    g.hardware.Empty ();
    for ( size_t i = 0; i < names.size (); ++i ) {
        char *copy = new char [names[i].size () + 1];
        memcpy ( copy, names[i].c_str (), names[i].size () + 1 );
        g.hardware.PutData ( copy );
    }
}

std::string GatewayName ( Gateway &g ) { return g.curgatewaydef ? g.curgatewaydef->name : ""; }

const RiHwPlatform &PlayerPlatform ()
{
    return RiHw ().PlatformFor ( GatewayName ( TheGateway () ) );
}

void SendMail ( const char *subject, const std::string &body )
{
    Message *msg = new Message ();
    msg->SetTo ( "PLAYER" );
    msg->SetFrom ( "Uplink Corporation" );
    msg->SetSubject ( (char *) subject );
    msg->SetBody ( (char *) body.c_str () );
    msg->Send ();
}

std::string List ( const std::vector<std::string> &v )
{
    std::string s;
    for ( size_t i = 0; i < v.size (); ++i ) s += "    " + v[i] + "\n";
    return s;
}

// Applies RiHwFixGateway to the player's gateway. 'why' picks the mail.
enum FixWhy { FIX_SILENT, FIX_MIGRATION, FIX_EXCHANGE };

void FixPlayerGateway ( FixWhy why )
{
    if ( !GameReady () ) return;
    Gateway &g = TheGateway ();
    if ( !g.curgatewaydef ) return;
    RiHwFixResult r = RiHwFixGateway ( RiHw (), Installed ( g ), GatewayName ( g ), g.curgatewaydef->maxcpus, g.curgatewaydef->cost );
    if ( !r.changed ) return;
    SetInstalled ( g, r.installed );

    bool legacy = false;
    for ( size_t i = 0; i < r.removed.size (); ++i ) {
        const RiHwPart *p = RiHw ().FindPart ( r.removed[i] );
        if ( p && p->legacy ) legacy = true;
    }

    if ( why == FIX_SILENT && !legacy ) return;
    if ( why == FIX_SILENT || why == FIX_MIGRATION ) {
        std::string body = UT ( "reimagined.hw.mail_migrated_body",
            "Uplink Corporation has refitted your gateway with current hardware. "
            "Your old processors have been replaced with modern equivalents of similar total power, "
            "and the gateway has been fitted with RAM.\n\n" );
        if ( !r.removed.empty () ) body += std::string ( UT ( "reimagined.hw.mail_removed", "Removed:\n" ) ) + List ( r.removed ) + "\n";
        if ( !r.added.empty () )   body += std::string ( UT ( "reimagined.hw.mail_fitted", "Fitted:\n" ) ) + List ( r.added ) + "\n";
        body += UT ( "reimagined.hw.mail_migrated_tail",
            "Processors now have cores: each program can only use so many of them, so a chip with many cores "
            "runs more programs at full speed at once. Graphics cards speed up password and encryption cracking. "
            "RAM decides how many programs you can run. All three are on sale at the Uplink hardware market." );
        SendMail ( UT ( "reimagined.hw.mail_migrated_subject", "Gateway hardware refit" ), body );
    }
    else {
        std::string body = UT ( "reimagined.hw.mail_exchange_body",
            "Some of your hardware does not fit your new gateway's platform (processor socket, RAM type or "
            "graphics slots).\n\n" );
        if ( !r.removed.empty () ) body += std::string ( UT ( "reimagined.hw.mail_removed", "Removed:\n" ) ) + List ( r.removed ) + "\n";
        if ( !r.added.empty () )   body += std::string ( UT ( "reimagined.hw.mail_fitted_free", "Fitted free of charge so that your gateway runs:\n" ) ) + List ( r.added );
        SendMail ( UT ( "reimagined.hw.mail_exchange_subject", "Hardware and your new gateway" ), body );
    }
}

// Rebuilds Uplink's hardware market from the data when it differs (legacy rows dropped,
// new parts added, prices changed). Pending install events own copies of their sale.
void ResyncShop ()
{
    if ( !GameReady () ) return;
    CompanyUplink *cu = (CompanyUplink *) game->GetWorld ()->GetCompany ( "Uplink" );
    if ( !cu ) return;

    struct Want { std::string title; int type; std::vector<int> idx; };
    std::vector<Want> want;
    for ( int ih = 0; ih < NUM_STARTINGHARDWAREUPGRADES; ++ih ) {
        const ComputerUpgrade &u = HARDWARE_UPGRADES [ih];
        const RiHwPart *p = RiHw ().FindPart ( u.name );
        if ( p && p->legacy ) continue;
        if ( !want.empty () && want.back ().title == u.name ) { want.back ().idx.push_back ( ih ); continue; }
        Want w; w.title = u.name; w.type = u.TYPE; w.idx.push_back ( ih );
        want.push_back ( w );
    }

    bool same = cu->hw_sales.Size () == (int) want.size ();
    for ( int i = 0; same && i < cu->hw_sales.Size (); ++i ) {
        Sale *s = cu->hw_sales.GetData ( i );
        if ( !s || want[i].title != s->title || s->swhwTYPE != want[i].type ) { same = false; break; }
        for ( size_t k = 0; k < want[i].idx.size (); ++k ) {
            SaleVersion *sv = s->GetVersion ( (int) k + 1 );
            const ComputerUpgrade &u = HARDWARE_UPGRADES [want[i].idx[k]];
            if ( !sv || sv->cost != u.cost || sv->data != u.data ) { same = false; break; }
        }
    }
    if ( same ) return;

    for ( int i = 0; i < cu->hw_sales.Size (); ++i ) if ( cu->hw_sales.ValidIndex ( i ) ) delete cu->hw_sales.GetData ( i );
    cu->hw_sales.Empty ();

    // Same construction as WorldGenerator::GenerateCompanyUplink
    for ( size_t i = 0; i < want.size (); ++i ) {
        Sale *sale = new Sale ();
        sale->SetTitle   ( (char *) want[i].title.c_str () );
        sale->SetSaleTYPE ( SALETYPE_HARDWARE );
        sale->SetSwhwTYPE ( want[i].type );
        sale->AddVersion ( (char *) " ", -1, -1, -1 );
        for ( size_t k = 0; k < want[i].idx.size (); ++k ) {
            const ComputerUpgrade &u = HARDWARE_UPGRADES [want[i].idx[k]];
            sale->AddVersion ( u.description, u.cost, u.size, u.data );
        }
        cu->CreateHWSale ( sale );
    }
}

void Refund ( int cost )
{
    if ( cost > 0 ) game->GetWorld ()->GetPlayer ()->ChangeBalance ( cost, (char *) "Refund from Uplink Corporation" );
}

}   // namespace

// ---- public ---------------------------------------------------------------------

const RiHwModel &RiHw ()
{
    if ( !g_loaded ) {
        g_loaded = true;
        g_model.Clear ();
        std::vector<std::string> warnings;
        RiForEachDataFile ( "data/hardware/", HardwareFileFn, &warnings );
        RiForEachDataFile ( "data/hwmodel/", ModelFileFn, &warnings );
        for ( size_t i = 0; i < warnings.size (); ++i ) printf ( "DATA : %s\n", warnings[i].c_str () );
    }
    return g_model;
}

RiHwRig RiHwPlayerRig ()
{
    if ( !GameReady () ) return RiHwRig ();
    return RiHw ().Rig ( Installed ( TheGateway () ) );
}

int RiHwTaskCycle ( int cyclespersecond )
{
    if ( cyclespersecond < 1 ) cyclespersecond = 1;
    if ( !GameReady () ) return 0;

    const RiHwModel &m = RiHw ();
    RiHwRig rig = m.Rig ( Installed ( TheGateway () ) );

    int n = SvbNumTasks ();
    std::vector<std::string> names;
    std::vector<int> pids;
    for ( int i = 0; i < n; ++i ) {
        TaskWrapper *tw = SvbGetTaskWrapperAtIndex ( i );
        if ( !tw ) continue;
        names.push_back ( tw->name ? tw->name : "" );
        pids.push_back ( tw->pid );
    }

    std::vector<double> gpu = RiHwGpuSplit ( m, rig, names );
    bool changed = false;
    for ( size_t i = 0; i < pids.size (); ++i ) {
        double ceiling = rig.cputotal > 0 ? m.ToolCap ( rig, names[i] ) / rig.cputotal : 1.0;
        if ( SvbSetHardwareLimits ( pids[i], ceiling, gpu[i] / cyclespersecond ) ) changed = true;
    }
    if ( changed ) SvbApplyLimits ();

    double ticks = rig.cputotal / cyclespersecond + g_carry;
    int whole = (int) floor ( ticks );
    g_carry = ticks - whole;
    return whole;
}

int RiHwProgramBonus ()
{
    return RiHwPlayerRig ().rambonus;
}

bool RiHwCanBuy ( const Sale *sale, std::string *reason )
{
    if ( !sale || !GameReady () ) return true;
    const RiHwPart *p = RiHw ().FindPart ( sale->title );
    if ( !p || p->kind == RI_HW_OTHER ) return true;

    std::string why;
    if ( p->legacy ) {
        if ( reason ) *reason = UT ( "reimagined.hw.buy_discontinued", "This item has been discontinued." );
        return false;
    }
    if ( !RiHw ().Fits ( *p, PlayerPlatform (), &why ) ) {
        if ( reason ) {
            char buf[256];
            UtFormat ( buf, sizeof ( buf ), UT ( "reimagined.hw.buy_incompatible", "This part does not fit your gateway: {1}." ), why.c_str () );
            *reason = buf;
        }
        return false;
    }
    if ( p->kind == RI_HW_RAM ) {
        std::vector<std::string> inst = Installed ( TheGateway () );
        if ( !RiHw ().AddRam ( inst, *p, PlayerPlatform (), NULL, &why ) ) {
            if ( reason ) {
                char buf[256];
                UtFormat ( buf, sizeof ( buf ), UT ( "reimagined.hw.buy_ram_refused", "This stick cannot be fitted: {1}." ), why.c_str () );
                *reason = buf;
            }
            return false;
        }
    }
    if ( p->kind == RI_HW_STORAGE && p->value / 10.0 <= RiHwStorageFactor () ) {
        if ( reason ) *reason = UT ( "reimagined.hw.buy_drive_slower", "Your gateway already has a drive this fast or faster." );
        return false;
    }
    if ( p->kind == RI_HW_GPU ) {
        Gateway &g = TheGateway ();
        int slots = RiHw ().GpuSlots ( PlayerPlatform (), g.curgatewaydef ? g.curgatewaydef->maxcpus : 1 );
        std::vector<std::string> inst = Installed ( g );
        int used = 0, weakest = -1;
        for ( size_t i = 0; i < inst.size (); ++i ) {
            const RiHwPart *q = RiHw ().FindPart ( inst[i] );
            if ( q && q->kind == RI_HW_GPU ) { ++used; if ( weakest < 0 || q->value < weakest ) weakest = q->value; }
        }
        if ( used >= slots && p->value <= weakest ) {
            if ( reason ) *reason = UT ( "reimagined.hw.buy_gpu_full", "Your graphics slots are full of cards at least this fast." );
            return false;
        }
    }
    return true;
}

bool RiHwInstall ( const Sale *csale, int cost, bool &success, char *failure, size_t failuresize )
{
    if ( !csale || !GameReady () ) return false;
    const RiHwPart *p = RiHw ().FindPart ( csale->title );
    if ( !p || p->kind == RI_HW_OTHER ) return false;

    std::string why;
    if ( !RiHwCanBuy ( csale, &why ) ) {
        success = false;
        snprintf ( failure, failuresize, "%s", why.c_str () );      // not UplinkStrncpy: that aborts on long text
        Refund ( cost );
        return true;
    }

    if ( p->kind == RI_HW_CPU ) return false;          // the original GiveCPU fits it (replacing the slowest when full)

    Gateway &g = TheGateway ();
    std::vector<std::string> inst = Installed ( g );

    if ( p->kind == RI_HW_STORAGE ) {       // one drive: the new one replaces the old (files are kept)
        std::vector<std::string> keep;
        for ( size_t i = 0; i < inst.size (); ++i ) {
            const RiHwPart *q = RiHw ().FindPart ( inst[i] );
            if ( !q || q->kind != RI_HW_STORAGE ) keep.push_back ( inst[i] );
        }
        keep.push_back ( p->name );
        SetInstalled ( g, keep );
    }
    else if ( p->kind == RI_HW_RAM ) {
        std::vector<std::string> removed;
        RiHw ().AddRam ( inst, *p, PlayerPlatform (), &removed, NULL );      // checked by RiHwCanBuy above
        SetInstalled ( g, inst );
        if ( !removed.empty () )
            SendMail ( UT ( "reimagined.hw.mail_ram_subject", "RAM sticks removed" ),
                       std::string ( UT ( "reimagined.hw.mail_ram_body", "To fit your new RAM, the engineer removed these sticks from your gateway:\n\n" ) ) + List ( removed ) );
    }
    else {      // GPU: take a free slot, or replace the weakest card
        int slots = RiHw ().GpuSlots ( PlayerPlatform (), g.curgatewaydef ? g.curgatewaydef->maxcpus : 1 );
        int used = 0, weakest = -1, weakestval = 0;
        for ( size_t i = 0; i < inst.size (); ++i ) {
            const RiHwPart *q = RiHw ().FindPart ( inst[i] );
            if ( q && q->kind == RI_HW_GPU ) {
                ++used;
                if ( weakest < 0 || q->value < weakestval ) { weakest = (int) i; weakestval = q->value; }
            }
        }
        if ( used >= slots && weakest >= 0 ) inst.erase ( inst.begin () + weakest );
        inst.push_back ( p->name );
        SetInstalled ( g, inst );
    }

    success = true;
    return true;
}

// ---- storage and bandwidth ---------------------------------------------------------

double RiHwStorageFactor ()
{
    return RiHwPlayerRig ().storage;
}

int RiHwCopyTicks ( int baseticks, bool remote )
{
    if ( !GameReady () ) return baseticks;
    return RiHw ().CopyTicks ( baseticks, TheGateway ().GetBandwidth (), RiHwStorageFactor (), remote );
}

int RiHwLocalTicks ( int baseticks, DataBank *bank )
{
    if ( !GameReady () || bank != &TheGateway ().databank ) return baseticks;
    return RiHw ().LocalTicks ( baseticks, RiHwStorageFactor () );
}

double RiHwFloodFactor ()
{
    if ( !GameReady () ) return 1.0;
    double f = 0.75 + 0.05 * TheGateway ().GetBandwidth ();
    return f < 0.8 ? 0.8 : f > 1.25 ? 1.25 : f;
}

bool RiHwAutoArrange () { return g_arrange; }
void RiHwSetAutoArrange ( bool on ) { g_arrange = on; }

// Memory indexes held by running file tools would go stale if the banks moved under them.
static int FileToolsRunning ()
{
    return SvbCountTasks ( "File_Copier" ) + SvbCountTasks ( "File_Deleter" ) + SvbCountTasks ( "Decrypter" ) + SvbCountTasks ( "Defrag" );
}

static void RefreshMemoryScreen ()
{
    if ( game->GetInterface ()->GetLocalInterface ()->InScreen () != SCREEN_MEMORY ) return;
    MemoryInterface *mi = (MemoryInterface *) game->GetInterface ()->GetLocalInterface ()->GetInterfaceScreen ();
    if ( mi ) { mi->SpecialHighlight ( -1 ); mi->ForceUpdateAll (); }
}

int RiHwFindPlacement ( DataBank *bank, Data *file )
{
    if ( !bank || !file ) return -1;
    int index = bank->FindValidPlacement ( file );
    if ( index != -1 || !g_arrange || !GameReady () || bank != &TheGateway ().databank ) return index;
    if ( FileToolsRunning () > 1 ) return -1;              // the caller is one of them
    if ( bank->Compact () < file->size ) return -1;        // closed up, still no room
    RefreshMemoryScreen ();
    return bank->FindValidPlacement ( file );
}

void RiHwAfterLocalDelete ( DataBank *bank )
{
    if ( !g_arrange || !GameReady () || bank != &TheGateway ().databank ) return;
    if ( FileToolsRunning () > 1 ) return;
    bank->Compact ();
    RefreshMemoryScreen ();
}

static const char *ARRANGE_BUTTON = "ri_hw_arrange";

static char *ArrangeCaption ()
{
    return g_arrange ? UT ( "reimagined.hw.arrange_on", "Auto-arrange: ON" ) : UT ( "reimagined.hw.arrange_off", "Auto-arrange: OFF" );
}

static void ArrangeClick ( Button *button )
{
    g_arrange = !g_arrange;
    if ( button ) button->SetCaption ( ArrangeCaption () );
    if ( g_arrange && GameReady () && FileToolsRunning () == 0 ) {      // switching it on tidies up straight away
        TheGateway ().databank.Compact ();
        RefreshMemoryScreen ();
    }
}

void RiHwCreateArrangeButton ( int x, int y, int w, int h )
{
    EclRegisterButton ( x, y, w, h, ArrangeCaption (),
                        UT ( "reimagined.hw.arrange_tip", "When on, files close up gaps by themselves: no need to defrag" ), (char *) ARRANGE_BUTTON );
    EclRegisterButtonCallback ( (char *) ARRANGE_BUTTON, ArrangeClick );
}

void RiHwRemoveArrangeButton ()
{
    EclRemoveButton ( (char *) ARRANGE_BUTTON );
}

void RiHwOnGatewayChanged ( Gateway *gateway )
{
    if ( !GameReady () || gateway != &TheGateway () ) return;
    FixPlayerGateway ( FIX_EXCHANGE );
}

void RiHwOnGameLoaded ()
{
    g_carry = 0.0;
    FixPlayerGateway ( FIX_MIGRATION );
    ResyncShop ();
}

void RiHwOnNewGame ()
{
    g_carry = 0.0;
    g_arrange = true;                      // new agents arrange files automatically (old saves keep it off)
    FixPlayerGateway ( FIX_SILENT );       // the starting CPU is modern: this only fits the starter RAM
    ResyncShop ();
}

std::string RiHwCpuLine ()
{
    RiHwRig rig = RiHwPlayerRig ();
    char buf[128];
    UtFormat ( buf, sizeof ( buf ), UT ( "reimagined.hw.cpu_line", "CPU rating: {1} ({2}C / {3}T)" ),
               UtArg ( (int) ( rig.cputotal + 0.5 ) ), UtArg ( rig.cores ), UtArg ( rig.threads ) );
    return buf;
}

// "2 x Name" lines for a sorted-and-counted list of part names
static std::string Grouped ( std::vector<std::string> names )
{
    std::string out;
    std::sort ( names.begin (), names.end () );
    for ( size_t i = 0; i < names.size (); ) {
        size_t j = i;
        while ( j < names.size () && names[j] == names[i] ) ++j;
        if ( j - i > 1 ) { char n[16]; snprintf ( n, sizeof ( n ), "%d x ", (int) ( j - i ) ); out += n; }
        out += names[i] + "\n";
        i = j;
    }
    return out;
}

std::string RiHwPartsText ()
{
    if ( !GameReady () ) return "";
    std::vector<std::string> inst = Installed ( TheGateway () );
    std::vector<std::string> cpus, gpus, sticks;
    for ( size_t i = 0; i < inst.size (); ++i ) {
        const RiHwPart *p = RiHw ().FindPart ( inst[i] );
        if ( !p ) continue;
        if ( p->kind == RI_HW_CPU ) cpus.push_back ( inst[i] );
        else if ( p->kind == RI_HW_GPU ) gpus.push_back ( inst[i] );
        else if ( p->kind == RI_HW_RAM ) sticks.push_back ( inst[i] );
    }
    RiHwRig rig = RiHw ().Rig ( inst );
    char buf[128];

    // Kept short: the panel also has to hold the devices list.
    std::string s = Grouped ( cpus );
    if ( gpus.empty () ) s += std::string ( UT ( "reimagined.hw.parts_no_gpu", "No graphics card" ) ) + "\n";
    else {
        UtFormat ( buf, sizeof ( buf ), UT ( "reimagined.hw.parts_cracking", "Cracking power: {1}" ), UtArg ( (int) rig.gputotal ) );
        s += Grouped ( gpus ) + buf + "\n";
    }
    char bonus[16];
    snprintf ( bonus, sizeof ( bonus ), "%+d", rig.rambonus );
    UtFormat ( buf, sizeof ( buf ), UT ( "reimagined.hw.parts_ram", "RAM: {1} GB, {2} of {3} slots, programs {4}" ),
               UtArg ( rig.ramgb ), UtArg ( rig.ramsticks ), UtArg ( PlayerPlatform ().ramslots ), bonus );
    s += Grouped ( sticks ) + buf + "\n";
    std::string drive = UT ( "reimagined.hw.parts_hdd", "Hard disk" );
    for ( size_t i = 0; i < inst.size (); ++i ) {
        const RiHwPart *p = RiHw ().FindPart ( inst[i] );
        if ( p && p->kind == RI_HW_STORAGE && p->value / 10.0 >= rig.storage ) drive = inst[i];
    }
    s += drive + "\n\n";
    return s;
}

std::string RiHwPlatformText ( const char *gatewayname, int maxcpus )
{
    const RiHwPlatform &p = RiHw ().PlatformFor ( gatewayname ? gatewayname : "" );
    std::string sockets;
    for ( size_t i = 0; i < p.sockets.size (); ++i ) sockets += ( i ? " " : "" ) + p.sockets[i];
    char gen[16];
    if ( p.ramgen > 0 ) snprintf ( gen, sizeof ( gen ), "DDR%d", p.ramgen );
    else snprintf ( gen, sizeof ( gen ), "any" );
    char buf[256];
    UtFormat ( buf, sizeof ( buf ), UT ( "reimagined.hw.platform_line", "Sockets: {1}\nRAM: {2}, {3} slots\nGraphics slots: {4}" ),
               sockets.c_str (), gen, UtArg ( p.ramslots ), UtArg ( RiHw ().GpuSlots ( p, maxcpus ) ) );
    return buf;
}

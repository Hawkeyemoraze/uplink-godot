// ReImagined (HW): modern hardware model, see hwmodel.h

#include "reimagined/hardware/hwmodel.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#include <algorithm>
#include <functional>

#include "reimagined/data/rijson.h"

namespace {

std::string Squash ( const std::string &s )
{
    std::string out;
    for ( size_t i = 0; i < s.size (); ++i ) {
        char c = s[i];
        if ( c == ' ' || c == '\t' || c == '\r' || c == '\n' ) continue;
        if ( c >= 'A' && c <= 'Z' ) c = (char) ( c - 'A' + 'a' );
        out += c;
    }
    return out;
}

double Num ( const RiJson &o, const char *key, double def )
{
    const RiJson *v = o.Get ( key );
    return ( v && v->IsNumber () ) ? v->number : def;
}

std::string Where ( const std::string &source, int line )
{
    char buf[32];
    snprintf ( buf, sizeof ( buf ), ":%d", line );
    return source + buf;
}

bool HasSocket ( const RiHwPlatform &p, const std::string &s )
{
    return std::find ( p.sockets.begin (), p.sockets.end (), s ) != p.sockets.end ();
}

bool HasGen ( const RiHwPlatform &p, int gen )
{
    return p.ramgen <= 0 || p.ramgen == gen;
}

}   // namespace

void RiHwModel::Clear ()
{
    rules = RiHwRules ();
    classes.clear ();
    tools.clear ();
    platforms.clear ();
    parts.clear ();
}

// ---- loading ----------------------------------------------------------------

void RiHwModel::AddHardwareFile ( const RiJson &root, const std::string &source, std::vector<std::string> &warnings )
{
    const RiJson *list = root.Get ( "hardware" );
    if ( !list || !list->IsArray () ) return;

    for ( size_t i = 0; i < list->items.size (); ++i ) {
        const RiJson &e = list->items[i];
        if ( !e.IsObject () ) continue;
        std::string name = e.GetString ( "name", "" );
        if ( name.empty () ) continue;

        int idx = -1;
        for ( size_t k = 0; k < parts.size (); ++k ) if ( parts[k].name == name ) { idx = (int) k; break; }

        if ( e.GetBool ( "remove", false ) ) {
            if ( idx >= 0 ) parts.erase ( parts.begin () + idx );
            continue;
        }

        RiHwPart p;
        if ( idx >= 0 ) p = parts[idx];
        p.name = name;

        const RiJson *t = e.Get ( "type" );
        if ( t && t->IsString () ) {
            p.kind = t->string == "cpu" ? RI_HW_CPU : t->string == "gpu" ? RI_HW_GPU : t->string == "ram" ? RI_HW_RAM : t->string == "storage" ? RI_HW_STORAGE
                   : t->string == "cooling" ? RI_HW_COOLING : t->string == "power" ? RI_HW_PSU : RI_HW_OTHER;
        }
        else if ( t && t->IsNumber () ) {
            int n = (int) t->number;
            p.kind = n == RI_HW_TYPE_CPU ? RI_HW_CPU : n == RI_HW_TYPE_GPU ? RI_HW_GPU : n == RI_HW_TYPE_RAM ? RI_HW_RAM : n == RI_HW_TYPE_STORAGE ? RI_HW_STORAGE
                   : n == RI_HW_TYPE_COOLING ? RI_HW_COOLING : n == RI_HW_TYPE_PSU ? RI_HW_PSU : RI_HW_OTHER;
        }
        if ( e.Has ( "value" ) ) p.value = (int) Num ( e, "value", p.value );
        if ( e.Has ( "cost" ) )  p.cost  = (int) Num ( e, "cost", p.cost );
        if ( e.Has ( "legacy" ) ) p.legacy = e.GetBool ( "legacy", false );

        const RiJson *s = e.Get ( "spec" );
        if ( s && s->IsObject () ) {
            if ( s->Has ( "socket" ) )  p.socket  = s->GetString ( "socket", "" );
            p.cores   = (int) Num ( *s, "cores", p.cores );
            p.threads = (int) Num ( *s, "threads", p.threads );
            p.ghz     = Num ( *s, "ghz", p.ghz );
            p.ipc     = Num ( *s, "ipc", p.ipc );
            p.vram    = (int) Num ( *s, "vram", p.vram );
            p.gen     = (int) Num ( *s, "gen", p.gen );
            p.mts     = (int) Num ( *s, "mts", p.mts );
            p.watts   = (int) Num ( *s, "watts", p.watts );
            p.upkeep  = (int) Num ( *s, "upkeep", p.upkeep );
        }

        // A CPU row without a spec (an older mod) is a generic chip: its value is its rating,
        // it counts as four cores and fits every socket.
        if ( p.kind == RI_HW_CPU && p.cores > 0 && ( p.ghz <= 0 || p.ipc <= 0 || p.socket.empty () ) ) {
            warnings.push_back ( Where ( source, e.line ) + ": CPU \"" + name + "\" has cores but no ghz, ipc or socket; using its value as the rating" );
            p.cores = p.threads = 0;
        }
        if ( p.kind == RI_HW_CPU && p.threads < p.cores ) p.threads = p.cores;
        if ( p.kind == RI_HW_RAM && ( p.gen <= 0 || p.mts <= 0 || p.value <= 0 ) ) {
            warnings.push_back ( Where ( source, e.line ) + ": RAM \"" + name + "\" needs value (GB) and spec gen, mts; ignored" );
            if ( idx >= 0 ) parts.erase ( parts.begin () + idx );
            continue;
        }

        if ( idx >= 0 ) parts[idx] = p;
        else parts.push_back ( p );
    }
}

void RiHwModel::AddModelFile ( const RiJson &root, const std::string &source, std::vector<std::string> &warnings )
{
    const RiJson *r = root.Get ( "rules" );
    if ( r && r->IsObject () ) {
        rules.corerate            = Num ( *r, "core_rate_per_ghz", rules.corerate );
        rules.smt                 = Num ( *r, "smt_value", rules.smt );
        rules.rambasemts          = Num ( *r, "ram_base_mts", rules.rambasemts );
        rules.ramexp              = Num ( *r, "ram_speed_exponent", rules.ramexp );
        rules.rambasegb           = Num ( *r, "ram_base_gb", rules.rambasegb );
        rules.ramslotsperdoubling = Num ( *r, "ram_slots_per_doubling", rules.ramslotsperdoubling );
        rules.ramminbonus         = (int) Num ( *r, "ram_min_bonus", rules.ramminbonus );
        if ( r->Has ( "default_class" ) ) rules.defaultclass = r->GetString ( "default_class", "light" );
        if ( rules.corerate <= 0 ) rules.corerate = 4.4118;
        if ( rules.rambasemts <= 0 ) rules.rambasemts = 1333;
        if ( rules.rambasegb <= 0 ) rules.rambasegb = 8;
        rules.copynet = Num ( *r, "copy_network_share", rules.copynet );
        if ( rules.copynet < 0 ) rules.copynet = 0;
        if ( rules.copynet > 1 ) rules.copynet = 1;
        rules.basewatts     = Num ( *r, "base_watts", rules.basewatts );
        rules.idleshare     = Num ( *r, "idle_share", rules.idleshare );
        rules.stockcooling  = Num ( *r, "stock_cooling_watts", rules.stockcooling );
        rules.stockpsu      = Num ( *r, "stock_psu_watts", rules.stockpsu );
        rules.kwhcost       = Num ( *r, "credits_per_kwh", rules.kwhcost );
        rules.freekwh       = Num ( *r, "free_kwh_per_day", rules.freekwh );
        rules.throttlemin   = Num ( *r, "throttle_min", rules.throttlemin );
        rules.throttledelay = Num ( *r, "throttle_delay_seconds", rules.throttledelay );
        if ( rules.idleshare < 0 ) rules.idleshare = 0;
        if ( rules.idleshare > 1 ) rules.idleshare = 1;
        if ( rules.throttlemin < 0.05 ) rules.throttlemin = 0.05;
        if ( rules.throttlemin > 1 ) rules.throttlemin = 1;
    }

    const RiJson *c = root.Get ( "classes" );
    if ( c && c->IsArray () ) {
        for ( size_t i = 0; i < c->items.size (); ++i ) {
            const RiJson &e = c->items[i];
            std::string name = e.GetString ( "name", "" );
            int slots = e.GetInt ( "slots", 0 );
            if ( name.empty () || slots <= 0 ) { warnings.push_back ( Where ( source, e.line ) + ": a class needs a name and slots > 0" ); continue; }
            classes[name] = slots;
        }
    }

    const RiJson *t = root.Get ( "tools" );
    if ( t && t->IsArray () ) {
        for ( size_t i = 0; i < t->items.size (); ++i ) {
            const RiJson &e = t->items[i];
            std::string name = e.GetString ( "name", "" );
            if ( name.empty () ) continue;
            if ( e.GetBool ( "remove", false ) ) { tools.erase ( name ); continue; }
            RiHwTool tool = tools.count ( name ) ? tools[name] : RiHwTool ();
            if ( e.Has ( "class" ) ) tool.cls = e.GetString ( "class", "" );
            if ( e.Has ( "gpu" ) )   tool.gpu = e.GetBool ( "gpu", false );
            tools[name] = tool;
        }
    }

    const RiJson *p = root.Get ( "platforms" );
    if ( p && p->IsArray () ) {
        for ( size_t i = 0; i < p->items.size (); ++i ) {
            const RiJson &e = p->items[i];
            std::string name = e.GetString ( "name", "" );
            if ( name.empty () ) continue;
            int idx = -1;
            for ( size_t k = 0; k < platforms.size (); ++k ) if ( Squash ( platforms[k].name ) == Squash ( name ) ) { idx = (int) k; break; }
            if ( e.GetBool ( "remove", false ) ) { if ( idx >= 0 ) platforms.erase ( platforms.begin () + idx ); continue; }
            RiHwPlatform pl;
            if ( idx >= 0 ) pl = platforms[idx];
            pl.name = name;
            const RiJson *s = e.Get ( "sockets" );
            if ( s && s->IsArray () ) {
                pl.sockets.clear ();
                for ( size_t k = 0; k < s->items.size (); ++k ) if ( s->items[k].IsString () ) pl.sockets.push_back ( s->items[k].string );
            }
            pl.ramgen   = e.GetInt ( "ram_gen", pl.ramgen );
            pl.ramslots = e.GetInt ( "ram_slots", pl.ramslots );
            if ( pl.ramslots < 1 ) pl.ramslots = 1;
            pl.gpuslots = e.GetInt ( "gpu_slots", pl.gpuslots );
            if ( idx >= 0 ) platforms[idx] = pl;
            else platforms.push_back ( pl );
        }
    }
}

const RiHwPart *RiHwModel::FindPart ( const std::string &name ) const
{
    for ( size_t i = 0; i < parts.size (); ++i ) if ( parts[i].name == name ) return &parts[i];
    return NULL;
}

const RiHwPlatform &RiHwModel::PlatformFor ( const std::string &gatewayname ) const
{
    std::string key = Squash ( gatewayname );
    const RiHwPlatform *def = NULL;
    for ( size_t i = 0; i < platforms.size (); ++i ) {
        if ( Squash ( platforms[i].name ) == key ) return platforms[i];
        if ( platforms[i].name == "default" ) def = &platforms[i];
    }
    if ( def ) return *def;
    static RiHwPlatform open;           // nothing loaded: accept everything
    if ( open.sockets.empty () ) {
        open.name = "default";
        const char *all[] = { "KS1", "H11", "KS4", "H14", "KS5", "H17", "KX4", "KX5", "HS3", NULL };
        for ( int i = 0; all[i]; ++i ) open.sockets.push_back ( all[i] );
        open.ramgen = 0;
        open.ramslots = 8;
    }
    return open;
}

// ---- arithmetic ---------------------------------------------------------------

double RiHwModel::CoreRate ( const RiHwPart &cpu ) const
{
    if ( cpu.legacy || cpu.cores <= 0 ) return cpu.value / 4.0;
    return cpu.ghz * cpu.ipc * rules.corerate;
}

double RiHwModel::CpuTotal ( const RiHwPart &cpu ) const
{
    if ( cpu.legacy || cpu.cores <= 0 ) return cpu.value;
    return CoreRate ( cpu ) * ( cpu.cores + rules.smt * ( cpu.threads - cpu.cores ) );
}

double RiHwModel::RamFactor ( int mts ) const
{
    if ( mts <= 0 ) return 1.0;
    return pow ( mts / rules.rambasemts, rules.ramexp );
}

int RiHwModel::RamBonus ( int gb ) const
{
    if ( gb <= 0 ) return 0;
    double b = rules.ramslotsperdoubling * ( log ( gb / rules.rambasegb ) / log ( 2.0 ) );
    int bonus = (int) floor ( b + 1e-9 );
    if ( bonus < rules.ramminbonus ) bonus = rules.ramminbonus;
    return bonus;
}

RiHwRig RiHwModel::Rig ( const std::vector<std::string> &installed ) const
{
    RiHwRig rig;
    double raw = 0.0;

    for ( size_t i = 0; i < installed.size (); ++i ) {
        const RiHwPart *p = FindPart ( installed[i] );
        if ( !p ) continue;
        if ( p->kind == RI_HW_CPU ) {
            double core = CoreRate ( *p );
            int cores = ( p->legacy || p->cores <= 0 ) ? 4 : p->cores;
            int threads = ( p->legacy || p->threads < cores ) ? cores : p->threads;
            for ( int k = 0; k < cores; ++k ) rig.slots.push_back ( core );
            for ( int k = cores; k < threads; ++k ) rig.slots.push_back ( core * rules.smt );
            raw += CpuTotal ( *p );
            rig.cores += cores;
            rig.threads += threads;
            rig.cpuwatts += p->watts;
        }
        else if ( p->kind == RI_HW_GPU ) {
            rig.gputotal += p->value;
            rig.gpuwatts += p->watts;
        }
        else if ( p->kind == RI_HW_COOLING ) {
            if ( p->value > rig.cooling ) { rig.cooling = p->value; rig.upkeep = p->upkeep; }
        }
        else if ( p->kind == RI_HW_PSU ) {
            if ( p->value > rig.psu ) rig.psu = p->value;
        }
        else if ( p->kind == RI_HW_STORAGE ) {
            if ( p->value / 10.0 > rig.storage ) rig.storage = p->value / 10.0;
        }
        else if ( p->kind == RI_HW_RAM ) {
            rig.ramgb += p->value;
            ++rig.ramsticks;
            if ( rig.rammts == 0 || p->mts < rig.rammts ) rig.rammts = p->mts;
        }
    }

    if ( rig.cooling < rules.stockcooling ) { rig.cooling = rules.stockcooling; rig.upkeep = 0; }
    if ( rig.psu < rules.stockpsu ) rig.psu = rules.stockpsu;
    rig.ramfactor = RamFactor ( rig.rammts );
    rig.rambonus = RamBonus ( rig.ramgb );
    rig.cputotal = raw * rig.ramfactor;
    for ( size_t k = 0; k < rig.slots.size (); ++k ) rig.slots[k] *= rig.ramfactor;
    std::sort ( rig.slots.begin (), rig.slots.end (), std::greater<double> () );
    return rig;
}

int RiHwModel::ToolSlots ( const std::string &tool ) const
{
    std::map<std::string, RiHwTool>::const_iterator t = tools.find ( tool );
    std::string cls = ( t != tools.end () && !t->second.cls.empty () ) ? t->second.cls : rules.defaultclass;
    std::map<std::string, int>::const_iterator c = classes.find ( cls );
    if ( c != classes.end () ) return c->second;
    c = classes.find ( rules.defaultclass );
    return c != classes.end () ? c->second : 16;
}

bool RiHwModel::ToolUsesGpu ( const std::string &tool ) const
{
    std::map<std::string, RiHwTool>::const_iterator t = tools.find ( tool );
    return t != tools.end () && t->second.gpu;
}

double RiHwModel::ToolCap ( const RiHwRig &rig, const std::string &tool ) const
{
    int n = ToolSlots ( tool );
    double sum = 0.0;
    for ( int i = 0; i < n && i < (int) rig.slots.size (); ++i ) sum += rig.slots[i];
    return sum;
}

std::vector<double> RiHwGpuSplit ( const RiHwModel &m, const RiHwRig &rig, const std::vector<std::string> &tools )
{
    std::vector<double> out ( tools.size (), 0.0 );
    int k = 0;
    for ( size_t i = 0; i < tools.size (); ++i ) if ( m.ToolUsesGpu ( tools[i] ) ) ++k;
    if ( k == 0 || rig.gputotal <= 0 ) return out;
    for ( size_t i = 0; i < tools.size (); ++i ) if ( m.ToolUsesGpu ( tools[i] ) ) out[i] = rig.gputotal / k;
    return out;
}

int RiHwModel::CopyTicks ( int baseticks, int bandwidth, double storage, bool remote ) const
{
    if ( bandwidth < 1 ) bandwidth = 1;
    if ( storage < 0.1 ) storage = 0.1;
    double t = remote ? baseticks * ( rules.copynet / bandwidth + ( 1.0 - rules.copynet ) / storage )
                      : baseticks / storage;
    int ticks = (int) ( t + 0.5 );
    return ticks < 1 ? 1 : ticks;
}

int RiHwModel::LocalTicks ( int baseticks, double storage ) const
{
    if ( storage < 0.1 ) storage = 0.1;
    int ticks = (int) ( baseticks / storage + 0.5 );
    return ticks < 1 ? 1 : ticks;
}

// ---- power and heat ------------------------------------------------------------------

double RiHwModel::Draw ( const RiHwRig &rig, double cpuload, double gpuload ) const
{
    if ( cpuload < 0 ) cpuload = 0;
    if ( cpuload > 1 ) cpuload = 1;
    if ( gpuload < 0 ) gpuload = 0;
    if ( gpuload > 1 ) gpuload = 1;
    double busy = 1.0 - rules.idleshare;
    return rules.basewatts + rig.cpuwatts * ( rules.idleshare + busy * cpuload )
                           + rig.gpuwatts * ( rules.idleshare + busy * gpuload );
}

double RiHwModel::Throttle ( const RiHwRig &rig, double draw ) const
{
    if ( draw <= rig.cooling || draw <= 0 ) return 1.0;
    double f = rig.cooling / draw;
    return f < rules.throttlemin ? rules.throttlemin : f;
}

int RiHwModel::Bill ( const RiHwRig &rig, double wh, double days ) const
{
    if ( days < 0 ) days = 0;
    double kwh = wh / 1000.0 - rules.freekwh * days;
    if ( kwh < 0 ) kwh = 0;
    double c = kwh * rules.kwhcost + rig.upkeep * days;
    return c < 0 ? 0 : (int) ( c + 0.5 );
}

std::vector<std::string> RiHwModel::AfterInstall ( const std::vector<std::string> &installed, const RiHwPart &part,
                                                   const RiHwPlatform &p, int maxcpus ) const
{
    std::vector<std::string> out = installed;
    if ( part.kind == RI_HW_CPU || part.kind == RI_HW_GPU ) {
        int slots = part.kind == RI_HW_CPU ? ( maxcpus < 1 ? 1 : maxcpus ) : GpuSlots ( p, maxcpus );
        int used = 0, weakest = -1, weakestval = 0;
        for ( size_t i = 0; i < out.size (); ++i ) {
            const RiHwPart *q = FindPart ( out[i] );
            if ( !q || q->kind != part.kind ) continue;
            ++used;
            if ( weakest < 0 || q->value < weakestval ) { weakest = (int) i; weakestval = q->value; }
        }
        if ( used >= slots && weakest >= 0 ) out.erase ( out.begin () + weakest );
    }
    else if ( part.kind == RI_HW_STORAGE || part.kind == RI_HW_COOLING || part.kind == RI_HW_PSU ) {
        for ( size_t i = out.size (); i-- > 0; ) {
            const RiHwPart *q = FindPart ( out[i] );
            if ( q && q->kind == part.kind ) out.erase ( out.begin () + i );
        }
    }
    out.push_back ( part.name );
    return out;
}

bool RiHwModel::PowerFit ( std::vector<std::string> &installed, bool cooling,
                           std::vector<std::string> *added, std::vector<std::string> *removed ) const
{
    bool changed = false;
    for ( int pass = 0; pass < ( cooling ? 2 : 1 ); ++pass ) {
        RiHwPartKind kind = pass == 0 ? RI_HW_PSU : RI_HW_COOLING;
        RiHwRig rig = Rig ( installed );
        double need = FullDraw ( rig );
        if ( need <= ( pass == 0 ? rig.psu : rig.cooling ) ) continue;
        // the smallest that covers the draw, or failing that the biggest there is
        const RiHwPart *best = NULL;
        for ( size_t i = 0; i < parts.size (); ++i ) {
            const RiHwPart &c = parts[i];
            if ( c.kind != kind || c.legacy ) continue;
            if ( !best ) { best = &c; continue; }
            bool bestok = best->value >= need, cok = c.value >= need;
            if ( ( cok && ( !bestok || c.value < best->value ) ) || ( !cok && !bestok && c.value > best->value ) ) best = &c;
        }
        if ( !best || best->value <= ( pass == 0 ? rig.psu : rig.cooling ) ) continue;
        for ( size_t i = installed.size (); i-- > 0; ) {
            const RiHwPart *q = FindPart ( installed[i] );
            if ( q && q->kind == kind ) { if ( removed ) removed->push_back ( installed[i] ); installed.erase ( installed.begin () + i ); }
        }
        installed.push_back ( best->name );
        if ( added ) added->push_back ( best->name );
        changed = true;
    }
    return changed;
}

// ---- compatibility ----------------------------------------------------------------

bool RiHwModel::Fits ( const RiHwPart &part, const RiHwPlatform &p, std::string *reason ) const
{
    if ( part.kind == RI_HW_CPU ) {
        if ( part.legacy || part.cores <= 0 ) return true;         // generic chips fit anywhere
        if ( HasSocket ( p, part.socket ) ) return true;
        if ( reason ) {
            std::string list;
            for ( size_t i = 0; i < p.sockets.size (); ++i ) list += ( i ? ", " : "" ) + p.sockets[i];
            *reason = "needs socket " + part.socket + "; this gateway takes " + list;
        }
        return false;
    }
    if ( part.kind == RI_HW_RAM ) {
        if ( !HasGen ( p, part.gen ) ) {
            if ( reason ) { char b[64]; snprintf ( b, sizeof ( b ), "this gateway takes DDR%d only", p.ramgen ); *reason = b; }
            return false;
        }
        return true;
    }
    return true;
}

int RiHwModel::GpuSlots ( const RiHwPlatform &p, int maxcpus ) const
{
    if ( p.gpuslots > 0 ) return p.gpuslots;
    int n = maxcpus / 2;
    return n < 1 ? 1 : n;
}

const RiHwPart *RiHwModel::LegacyReplacement ( int legacyghz, const RiHwPlatform &p ) const
{
    const RiHwPart *best = NULL;
    double bestd = 0;
    for ( size_t i = 0; i < parts.size (); ++i ) {
        const RiHwPart &c = parts[i];
        if ( c.kind != RI_HW_CPU || c.legacy || !Fits ( c, p, NULL ) ) continue;
        double d = fabs ( CpuTotal ( c ) - legacyghz );
        if ( !best || d < bestd - 1e-9 || ( fabs ( d - bestd ) < 1e-9 && c.cost < best->cost ) ) { best = &c; bestd = d; }
    }
    return best;
}

const RiHwPart *RiHwModel::DefaultRam ( const RiHwPlatform &p, int gatewaycost ) const
{
    // The biggest stick costing at most 4% of the gateway (cheapest on a tie), or the cheapest.
    const RiHwPart *best = NULL, *cheapest = NULL;
    for ( size_t i = 0; i < parts.size (); ++i ) {
        const RiHwPart &r = parts[i];
        if ( r.kind != RI_HW_RAM || r.legacy || !Fits ( r, p, NULL ) ) continue;
        if ( !cheapest || r.cost < cheapest->cost ) cheapest = &r;
        if ( r.cost * 25 <= gatewaycost && ( !best || r.value > best->value || ( r.value == best->value && r.cost < best->cost ) ) ) best = &r;
    }
    return best ? best : cheapest;
}

bool RiHwModel::AddRam ( std::vector<std::string> &installed, const RiHwPart &stick, const RiHwPlatform &p,
                         std::vector<std::string> *removed, std::string *reason ) const
{
    if ( stick.kind != RI_HW_RAM ) return false;
    if ( !Fits ( stick, p, reason ) ) return false;

    std::vector<size_t> sticks;
    bool match = true;
    for ( size_t i = 0; i < installed.size (); ++i ) {
        const RiHwPart *q = FindPart ( installed[i] );
        if ( !q || q->kind != RI_HW_RAM ) continue;
        sticks.push_back ( i );
        if ( q->gen != stick.gen || q->mts != stick.mts ) match = false;
    }

    if ( !match ) {
        // Another speed: the whole set goes (highest index first so the others stay valid)
        for ( size_t k = sticks.size (); k-- > 0; ) {
            if ( removed ) removed->push_back ( installed[sticks[k]] );
            installed.erase ( installed.begin () + sticks[k] );
        }
    }
    else if ( (int) sticks.size () >= p.ramslots ) {
        size_t w = sticks[0];
        for ( size_t k = 1; k < sticks.size (); ++k )
            if ( FindPart ( installed[sticks[k]] )->value < FindPart ( installed[w] )->value ) w = sticks[k];
        if ( FindPart ( installed[w] )->value >= stick.value ) {
            if ( reason ) *reason = "every RAM slot already holds a stick at least this big";
            return false;
        }
        if ( removed ) removed->push_back ( installed[w] );
        installed.erase ( installed.begin () + w );
    }
    installed.push_back ( stick.name );
    return true;
}

const RiHwPart *RiHwModel::CheapestCpu ( const RiHwPlatform &p ) const
{
    const RiHwPart *best = NULL;
    for ( size_t i = 0; i < parts.size (); ++i ) {
        const RiHwPart &c = parts[i];
        if ( c.kind != RI_HW_CPU || c.legacy || !Fits ( c, p, NULL ) ) continue;
        if ( !best || c.cost < best->cost ) best = &c;
    }
    return best;
}

// ---- fixing a gateway -------------------------------------------------------------

RiHwFixResult RiHwFixGateway ( const RiHwModel &m, const std::vector<std::string> &installed,
                               const std::string &gatewayname, int maxcpus, int gatewaycost )
{
    RiHwFixResult r;
    const RiHwPlatform &plat = m.PlatformFor ( gatewayname );
    if ( maxcpus < 1 ) maxcpus = 1;

    std::vector<const RiHwPart *> cpus, gpus, rams;
    std::vector<std::string> others;
    int legacycount = 0;
    double legacytotal = 0;

    for ( size_t i = 0; i < installed.size (); ++i ) {
        const RiHwPart *p = m.FindPart ( installed[i] );
        if ( !p || p->kind == RI_HW_OTHER ) { others.push_back ( installed[i] ); continue; }
        if ( p->kind == RI_HW_CPU && p->legacy ) {
            ++legacycount; legacytotal += p->value;
            r.removed.push_back ( p->name );
            continue;
        }
        std::string reason;
        if ( !m.Fits ( *p, plat, &reason ) ) { r.removed.push_back ( p->name ); continue; }
        if ( p->kind == RI_HW_CPU ) cpus.push_back ( p );
        else if ( p->kind == RI_HW_GPU ) gpus.push_back ( p );
        else if ( p->kind == RI_HW_RAM ) rams.push_back ( p );
        else others.push_back ( p->name );      // drives, coolers and power supplies fit every gateway
    }

    // Legacy CPUs: the closest modern chip, as many as keep the old total (at least one).
    if ( legacycount > 0 ) {
        const RiHwPart *rep = m.LegacyReplacement ( (int) ( legacytotal / legacycount + 0.5 ), plat );
        if ( rep ) {
            int n = (int) floor ( legacytotal / m.CpuTotal ( *rep ) + 0.5 );
            if ( n < 1 ) n = 1;
            if ( n > legacycount ) n = legacycount;
            for ( int k = 0; k < n; ++k ) { cpus.push_back ( rep ); r.added.push_back ( rep->name ); }
        }
    }

    // CPU slots: drop the weakest.
    while ( (int) cpus.size () > maxcpus ) {
        size_t w = 0;
        for ( size_t k = 1; k < cpus.size (); ++k ) if ( m.CpuTotal ( *cpus[k] ) < m.CpuTotal ( *cpus[w] ) ) w = k;
        r.removed.push_back ( cpus[w]->name );
        cpus.erase ( cpus.begin () + w );
    }
    if ( cpus.empty () ) {
        const RiHwPart *c = m.CheapestCpu ( plat );
        if ( c ) { cpus.push_back ( c ); r.added.push_back ( c->name ); }
    }

    // GPU slots: drop the weakest.
    int gslots = m.GpuSlots ( plat, maxcpus );
    while ( (int) gpus.size () > gslots ) {
        size_t w = 0;
        for ( size_t k = 1; k < gpus.size (); ++k ) if ( gpus[k]->value < gpus[w]->value ) w = k;
        r.removed.push_back ( gpus[w]->name );
        gpus.erase ( gpus.begin () + w );
    }

    // RAM: one speed only (keep the group with the most GB), then no more sticks than slots
    // (smallest go first), and if nothing is left fit default sticks.
    if ( !rams.empty () ) {
        int bestmts = 0, bestgb = -1;
        for ( size_t k = 0; k < rams.size (); ++k ) {
            int gb = 0;
            for ( size_t j = 0; j < rams.size (); ++j ) if ( rams[j]->mts == rams[k]->mts ) gb += rams[j]->value;
            if ( gb > bestgb || ( gb == bestgb && rams[k]->mts > bestmts ) ) { bestgb = gb; bestmts = rams[k]->mts; }
        }
        for ( size_t k = rams.size (); k-- > 0; )
            if ( rams[k]->mts != bestmts ) { r.removed.push_back ( rams[k]->name ); rams.erase ( rams.begin () + k ); }
    }
    while ( (int) rams.size () > plat.ramslots ) {
        size_t w = 0;
        for ( size_t k = 1; k < rams.size (); ++k ) if ( rams[k]->value < rams[w]->value ) w = k;
        r.removed.push_back ( rams[w]->name );
        rams.erase ( rams.begin () + w );
    }
    if ( rams.empty () ) {
        const RiHwPart *k = m.DefaultRam ( plat, gatewaycost );
        int n = plat.ramslots >= 2 ? 2 : 1;
        for ( int j = 0; k && j < n; ++j ) { rams.push_back ( k ); r.added.push_back ( k->name ); }
    }

    // Rebuild in a stable order: CPUs, GPUs, RAM, then everything else as it was.
    for ( size_t k = 0; k < cpus.size (); ++k ) r.installed.push_back ( cpus[k]->name );
    for ( size_t k = 0; k < gpus.size (); ++k ) r.installed.push_back ( gpus[k]->name );
    for ( size_t k = 0; k < rams.size (); ++k ) r.installed.push_back ( rams[k]->name );
    for ( size_t k = 0; k < others.size (); ++k ) r.installed.push_back ( others[k] );

    // "changed" means the set of parts differs (order alone does not count).
    std::vector<std::string> a = installed, b = r.installed;
    std::sort ( a.begin (), a.end () );
    std::sort ( b.begin (), b.end () );
    r.changed = ( a != b );
    if ( !r.changed ) { r.installed = installed; r.removed.clear (); r.added.clear (); }
    return r;
}

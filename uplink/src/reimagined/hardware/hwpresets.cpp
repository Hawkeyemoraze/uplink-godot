// ReImagined (HW): CPU preset store - pure (see hwpresets.h). Game side: hwpresets_game.cpp.

#include "reimagined/hardware/hwpresets.h"

#include <stdlib.h>

#include <algorithm>

#include "reimagined/core/saveio.h"

namespace {

double Clamp01 ( double v ) { return v < 0 ? 0 : v > 1 ? 1 : v; }

bool BiggerShare ( const RiCpuPresetEntry &a, const RiCpuPresetEntry &b )
{
    if ( a.share != b.share ) return a.share > b.share;
    return a.tool < b.tool;
}

}   // namespace

const RiCpuPresetEntry *RiCpuPreset::Find ( const std::string &tool ) const
{
    for ( size_t i = 0; i < entries.size (); ++i ) if ( entries[i].tool == tool ) return &entries[i];
    return NULL;
}

std::string RiCpuPresetCleanName ( const std::string &typed )
{
    std::string out;
    for ( size_t i = 0; i < typed.size () && out.size () < RI_CPU_PRESET_NAMELEN; ++i ) {
        char c = typed[i];
        if ( c >= 'A' && c <= 'Z' ) c = (char) ( c - 'A' + 'a' );
        if ( c == ' ' ) c = '-';
        if ( ( c >= 'a' && c <= 'z' ) || ( c >= '0' && c <= '9' ) || c == '_' || c == '-' ) {
            if ( c == '-' && ( out.empty () || out[out.size () - 1] == '-' ) ) continue;      // no leading or doubled '-'
            out += c;
        }
    }
    while ( !out.empty () && out[out.size () - 1] == '-' ) out.erase ( out.size () - 1 );
    return out;
}

std::string RiCpuPresetSummary ( const RiCpuPreset &p, int maxtools )
{
    std::vector<RiCpuPresetEntry> e = p.entries;
    std::sort ( e.begin (), e.end (), BiggerShare );
    std::string out;
    for ( size_t i = 0; i < e.size (); ++i ) {
        if ( (int) i >= maxtools ) { out += ", ..."; break; }
        std::string tool = e[i].tool;
        std::replace ( tool.begin (), tool.end (), '_', ' ' );
        char pct[16];
        snprintf ( pct, sizeof ( pct ), " %d%%", (int) ( e[i].share * 100 + 0.5 ) );
        if ( i ) out += ", ";
        out += tool + pct;
    }
    return out;
}

void RiCpuPresetStore::Clear ()
{
    list.clear ();
    active = -1;
}

int RiCpuPresetStore::Find ( const std::string &name ) const
{
    std::string n = RiCpuPresetCleanName ( name );
    if ( n.empty () ) return -1;
    for ( size_t i = 0; i < list.size (); ++i ) if ( list[i].name == n ) return (int) i;
    if ( n.size () == 1 && n[0] >= '1' && n[0] <= '9' ) {
        int k = n[0] - '1';
        if ( k < (int) list.size () ) return k;
    }
    return -1;
}

bool RiCpuPresetStore::Put ( const RiCpuPreset &p, std::string *error )
{
    RiCpuPreset q = p;
    q.name = RiCpuPresetCleanName ( p.name );
    if ( q.name.empty () ) { if ( error ) *error = "the name needs letters or digits"; return false; }
    if ( q.entries.empty () ) { if ( error ) *error = "no programs are running"; return false; }
    for ( size_t i = 0; i < list.size (); ++i )
        if ( list[i].name == q.name ) { list[i] = q; return true; }
    if ( (int) list.size () >= RI_CPU_PRESET_MAX ) { if ( error ) *error = "all preset slots are in use"; return false; }
    list.push_back ( q );
    return true;
}

bool RiCpuPresetStore::Remove ( int index )
{
    if ( index < 0 || index >= (int) list.size () ) return false;
    list.erase ( list.begin () + index );
    if ( active == index ) active = -1;
    else if ( active > index ) --active;
    return true;
}

std::string RiCpuPresetStore::FreeName () const
{
    for ( int k = 1; k <= RI_CPU_PRESET_MAX + 1; ++k ) {
        char buf[24];
        snprintf ( buf, sizeof ( buf ), "preset-%d", k );
        bool taken = false;
        for ( size_t i = 0; i < list.size (); ++i ) if ( list[i].name == buf ) taken = true;
        if ( !taken ) return buf;
    }
    return "preset";
}

void RiCpuPresetStore::Save ( FILE *file ) const
{
    RiWriteInt ( file, (int32_t) list.size () );
    for ( size_t i = 0; i < list.size (); ++i ) {
        RiWriteStr ( file, list[i].name );
        RiWriteInt ( file, (int32_t) list[i].entries.size () );
        for ( size_t k = 0; k < list[i].entries.size (); ++k ) {
            const RiCpuPresetEntry &e = list[i].entries[k];
            RiWriteStr ( file, e.tool );
            RiWriteInt ( file, (int32_t) ( e.share * 1000000 + 0.5 ) );         // parts per million
        }
    }
    RiWriteInt ( file, active );
}

bool RiCpuPresetStore::Load ( FILE *file )
{
    Clear ();
    int32_t n = 0;
    if ( !RiReadCount ( file, n, 64 ) ) return false;
    for ( int32_t i = 0; i < n; ++i ) {
        RiCpuPreset p;
        int32_t m = 0;
        if ( !RiReadStr ( file, p.name, 256 ) || !RiReadCount ( file, m, 256 ) ) { Clear (); return false; }
        for ( int32_t k = 0; k < m; ++k ) {
            RiCpuPresetEntry e;
            int32_t s = 0;
            if ( !RiReadStr ( file, e.tool, 256 ) || !RiReadInt ( file, s ) ) { Clear (); return false; }
            e.share = Clamp01 ( s / 1000000.0 );
            if ( !e.tool.empty () ) p.entries.push_back ( e );
        }
        p.name = RiCpuPresetCleanName ( p.name );
        if ( !p.name.empty () && !p.entries.empty () && (int) list.size () < RI_CPU_PRESET_MAX ) list.push_back ( p );
    }
    int32_t a = -1;
    if ( !RiReadInt ( file, a ) ) { Clear (); return false; }
    active = ( a >= 0 && a < (int) list.size () ) ? a : -1;
    return true;
}

RiCpuPreset RiCpuPresetCapture ( const std::string &name, const std::vector<RiCpuTaskView> &tasks )
{
    RiCpuPreset p;
    p.name = name;
    for ( size_t i = 0; i < tasks.size (); ++i ) {
        const RiCpuTaskView &t = tasks[i];
        if ( t.tool.empty () ) continue;
        RiCpuPresetEntry *e = NULL;
        for ( size_t k = 0; k < p.entries.size (); ++k ) if ( p.entries[k].tool == t.tool ) e = &p.entries[k];
        if ( !e ) {
            RiCpuPresetEntry n;
            n.tool = t.tool;
            p.entries.push_back ( n );
            e = &p.entries.back ();
        }
        e->share = Clamp01 ( e->share + ( t.share > 0 ? t.share : 0 ) );
    }
    return p;
}

std::vector<RiCpuTaskOrder> RiCpuPresetPlan ( const RiCpuPreset &p, const std::vector<RiCpuTaskView> &tasks )
{
    // The preset's share of the tools that are running, and how many other tasks there are
    double named = 0.0;
    int others = 0;
    std::vector<std::string> seen;
    for ( size_t i = 0; i < tasks.size (); ++i ) {
        const RiCpuPresetEntry *e = p.Find ( tasks[i].tool );
        if ( !e ) { ++others; continue; }
        if ( std::find ( seen.begin (), seen.end (), tasks[i].tool ) != seen.end () ) continue;
        seen.push_back ( tasks[i].tool );
        named += e->share;
    }

    double reserve = 0.0;
    if ( others > 0 ) {
        reserve = RI_CPU_PRESET_RESERVE * others;
        if ( reserve > 0.5 ) reserve = 0.5;
        if ( 1.0 - named > reserve ) reserve = 1.0 - named;
    }
    double scale = named > 0 ? ( 1.0 - reserve ) / named * 0.999999 : 0.0;       // just under, so rounding never starves a task

    std::vector<RiCpuTaskOrder> out;
    for ( size_t i = 0; i < tasks.size (); ++i ) {
        RiCpuTaskOrder o;
        o.pid = tasks[i].pid;
        const RiCpuPresetEntry *e = p.Find ( tasks[i].tool );
        if ( e && scale > 0 ) {
            int copies = 0;
            for ( size_t k = 0; k < tasks.size (); ++k ) if ( tasks[k].tool == tasks[i].tool ) ++copies;
            o.clear = false;
            o.hold = e->share * scale / copies;
        }
        out.push_back ( o );
    }
    return out;
}

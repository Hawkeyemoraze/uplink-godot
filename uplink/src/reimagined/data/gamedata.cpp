// ReImagined (D2-a): game content loaded from data files. See gamedata.h.

#include "stdafx.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <algorithm>
#include <string>
#include <vector>

#include "redshirt.h"

#include "app/miscutils.h"
#include "game/data/data.h"

#include "reimagined/data/rijson.h"
#include "reimagined/data/gamedata.h"

namespace {

// ---- working model ---------------------------------------------------------

struct UpgradeVersion
{
    int data;          // software version, hardware speed/capacity/...
    int cost;
    int size;
    std::string description;
};

struct UpgradeItem
{
    std::string name;
    int type;
    std::vector<UpgradeVersion> versions;
};

struct LocationItem
{
    std::string city;
    std::string country;
    int x, y, dx, dy;
};

struct UpgradeTable
{
    const char *kind;              // "software" / "hardware"
    bool software;
    std::vector<UpgradeItem> items;
};

// ---- final arrays (what the game reads) ------------------------------------

std::vector<ComputerUpgrade>         g_software;
std::vector<ComputerUpgrade>         g_hardware;
std::vector<PhysicalGatewayLocation> g_locations;
std::vector<PhysicalGatewayLocation> g_locationsDefcon;
std::vector<char *>                  g_strings;         // owned copies the arrays point at
std::vector<std::string>             g_warnings;

void Warn ( const std::string &source, int line, const std::string &msg )
{
    char buf[64];
    snprintf ( buf, sizeof(buf), ":%d", line );
    std::string w = source + ( line > 0 ? std::string ( buf ) : std::string () ) + ": " + msg;
    printf ( "DATA : %s\n", w.c_str () );
    g_warnings.push_back ( w );
}

char *Keep ( const std::string &s )
{
    char *c = new char [s.size () + 1];
    memcpy ( c, s.c_str (), s.size () + 1 );
    g_strings.push_back ( c );
    return c;
}

void FreeStrings ()
{
    for ( size_t i = 0; i < g_strings.size (); ++i ) delete [] g_strings[i];
    g_strings.clear ();
}

// ---- type names --------------------------------------------------------------

struct TypeName { const char *name; int value; };

const TypeName SOFTWARE_TYPES[] = {
    { "none", 0 }, { "fileutil", 1 }, { "hwdriver", 2 }, { "security", 3 }, { "cracker", 4 },
    { "bypasser", 5 }, { "lantool", 6 }, { "hudupgrade", 9 }, { "other", 10 }, { NULL, 0 }
};

const TypeName HARDWARE_TYPES[] = {        // GATEWAYUPGRADETYPE_* in world/computer/gateway.h
    { "cpu", 1 }, { "modem", 2 }, { "cooling", 3 }, { "memory", 4 }, { "security", 5 }, { "power", 6 }, { "taskmgr", 7 },
    { "defense", 8 },       // C1 gateway hardening, sold from the Gateway Monitor (reimagined/defense)
    { "gpu", 9 }, { "ram", 10 }, { "storage", 11 },      // HW: graphics cards, RAM sticks, drives (reimagined/hardware)
    { NULL, 0 }
};

bool ParseType ( const RiJson *v, bool software, int &out )
{
    if ( !v ) return false;
    if ( v->IsNumber () ) { out = (int) v->number; return true; }
    if ( !v->IsString () ) return false;
    const TypeName *t = software ? SOFTWARE_TYPES : HARDWARE_TYPES;
    for ( ; t->name; ++t )
        if ( v->string == t->name ) { out = t->value; return true; }
    return false;
}

// "description": "text with \n"  or  [ "line 1", "line 2" ]  (joined with \n)
bool ParseText ( const RiJson *v, std::string &out )
{
    if ( !v ) return false;
    if ( v->IsString () ) { out = RiUtf8ToLatin1 ( v->string ); return true; }
    if ( !v->IsArray () ) return false;
    out.clear ();
    for ( size_t i = 0; i < v->items.size (); ++i ) {
        if ( !v->items[i].IsString () ) return false;
        if ( i > 0 ) out += '\n';
        out += RiUtf8ToLatin1 ( v->items[i].string );
    }
    return true;
}

// Version number field: "version" (software), "value" (hardware) or "data" (either).
const RiJson *DataField ( const RiJson &o )
{
    const RiJson *v = o.Get ( "version" );
    if ( !v ) v = o.Get ( "value" );
    if ( !v ) v = o.Get ( "data" );
    return v;
}

bool GetIntField ( const RiJson &o, const char *key, int &out, const std::string &source, bool &bad )
{
    const RiJson *v = o.Get ( key );
    if ( !v ) return false;
    if ( !v->IsNumber () ) { Warn ( source, v->line, std::string ( "\"" ) + key + "\" must be a number" ); bad = true; return false; }
    out = (int) v->number;
    return true;
}

int FindItem ( const std::vector<UpgradeItem> &items, const std::string &name )
{
    for ( size_t i = 0; i < items.size (); ++i )
        if ( items[i].name == name ) return (int) i;
    return -1;
}

// Applies one version object (or a flat item) to 'item'.
void ApplyVersion ( UpgradeItem &item, const RiJson &vo, bool software, bool isnewitem, const std::string &source )
{
    const RiJson *dv = DataField ( vo );
    int data = software ? 1 : 0;
    if ( dv ) {
        if ( !dv->IsNumber () ) { Warn ( source, dv->line, "version/value must be a number" ); return; }
        data = (int) dv->number;
    }
    else if ( !isnewitem && item.versions.size () != 1 ) {
        Warn ( source, vo.line, "\"" + item.name + "\": say which version to change (\"version\" or \"value\")" );
        return;
    }
    else if ( !isnewitem ) {
        data = item.versions[0].data;
    }

    int idx = -1;
    for ( size_t i = 0; i < item.versions.size (); ++i )
        if ( item.versions[i].data == data ) { idx = (int) i; break; }

    if ( vo.GetBool ( "remove", false ) ) {
        if ( idx >= 0 ) item.versions.erase ( item.versions.begin () + idx );
        else Warn ( source, vo.line, "\"" + item.name + "\": no version to remove" );
        return;
    }

    bool bad = false;
    UpgradeVersion v;
    bool exists = idx >= 0;
    if ( exists ) v = item.versions[idx];
    else { v.data = data; v.cost = 0; v.size = software ? 1 : 0; }

    bool hascost = GetIntField ( vo, "cost", v.cost, source, bad );
    GetIntField ( vo, "size", v.size, source, bad );
    const RiJson *desc = vo.Get ( "description" );
    bool hasdesc = false;
    if ( desc ) {
        if ( ParseText ( desc, v.description ) ) hasdesc = true;
        else { Warn ( source, desc->line, "\"description\" must be a string or an array of strings" ); bad = true; }
    }
    if ( bad ) return;

    if ( !exists ) {
        if ( !hascost || !hasdesc ) {
            Warn ( source, vo.line, "\"" + item.name + "\": a new version needs \"cost\" and \"description\"" );
            return;
        }
        if ( v.cost < 0 || v.size < 0 ) { Warn ( source, vo.line, "\"" + item.name + "\": cost and size can't be negative" ); return; }
        // Keep versions sorted by number, like the shop expects.
        size_t pos = 0;
        while ( pos < item.versions.size () && item.versions[pos].data < v.data ) ++pos;
        item.versions.insert ( item.versions.begin () + pos, v );
    }
    else {
        item.versions[idx] = v;
    }
}

void ApplyUpgradeEntry ( UpgradeTable &table, const RiJson &e, const std::string &source )
{
    if ( !e.IsObject () ) { Warn ( source, e.line, "each entry must be an object" ); return; }
    const RiJson *namev = e.Get ( "name" );
    if ( !namev || !namev->IsString () || namev->string.empty () ) { Warn ( source, e.line, "entry needs a \"name\"" ); return; }
    std::string name = RiUtf8ToLatin1 ( namev->string );
    if ( name.size () >= 64 ) { Warn ( source, e.line, "\"" + name + "\": name is longer than 63 characters" ); return; }
    if ( table.software && name.find ( ' ' ) != std::string::npos )
        Warn ( source, e.line, "\"" + name + "\": software names are used as keys; spaces may confuse the task manager" );

    int idx = FindItem ( table.items, name );

    if ( e.GetBool ( "remove", false ) ) {
        if ( idx >= 0 ) table.items.erase ( table.items.begin () + idx );
        else Warn ( source, e.line, "\"" + name + "\": nothing to remove" );
        return;
    }

    bool isnew = idx < 0;
    UpgradeItem item;
    if ( isnew ) { item.name = name; item.type = table.software ? 10 : 0; }
    else item = table.items[idx];

    if ( !isnew && e.GetBool ( "replace", false ) ) item.versions.clear ();

    const RiJson *typev = e.Get ( "type" );
    if ( typev ) {
        if ( !ParseType ( typev, table.software, item.type ) ) {
            Warn ( source, typev->line, "\"" + name + "\": unknown type" );
            return;
        }
    }
    else if ( isnew ) {
        Warn ( source, e.line, "\"" + name + "\": a new item needs a \"type\"" );
        return;
    }

    const RiJson *versions = e.Get ( "versions" );
    if ( versions ) {
        if ( !versions->IsArray () ) { Warn ( source, versions->line, "\"versions\" must be an array" ); return; }
        for ( size_t i = 0; i < versions->items.size (); ++i ) {
            if ( !versions->items[i].IsObject () ) { Warn ( source, versions->items[i].line, "each version must be an object" ); continue; }
            ApplyVersion ( item, versions->items[i], table.software, isnew && item.versions.empty (), source );
        }
    }
    else if ( DataField ( e ) || e.Has ( "cost" ) || e.Has ( "size" ) || e.Has ( "description" ) ) {
        // Flat form: the entry itself is a single version.
        ApplyVersion ( item, e, table.software, isnew, source );
    }

    if ( item.versions.empty () ) {
        if ( isnew ) { Warn ( source, e.line, "\"" + name + "\": no usable versions, skipped" ); return; }
        table.items.erase ( table.items.begin () + idx );
        Warn ( source, e.line, "\"" + name + "\": all versions removed, item removed" );
        return;
    }

    if ( !isnew ) { table.items[idx] = item; return; }

    // New item: append, or place after another item.
    std::string after = e.GetString ( "after", "" );
    int pos = after.empty () ? -1 : FindItem ( table.items, RiUtf8ToLatin1 ( after ) );
    if ( !after.empty () && pos < 0 ) Warn ( source, e.line, "\"" + name + "\": \"after\" item \"" + after + "\" not found, appended at the end" );
    if ( pos < 0 ) table.items.push_back ( item );
    else table.items.insert ( table.items.begin () + pos + 1, item );
}

void UpgradeFileFn ( const RiJson &root, const std::string &source, int layer, void *context )
{
    UpgradeTable &table = *(UpgradeTable *) context;
    const RiJson *list = root.Get ( table.kind );
    if ( !list ) { Warn ( source, root.line, std::string ( "no \"" ) + table.kind + "\" list in this file" ); return; }
    if ( !list->IsArray () ) { Warn ( source, list->line, std::string ( "\"" ) + table.kind + "\" must be an array" ); return; }
    for ( size_t i = 0; i < list->items.size (); ++i )
        ApplyUpgradeEntry ( table, list->items[i], source );
}

void LocationFileFn ( const RiJson &root, const std::string &source, int layer, void *context )
{
    std::vector<LocationItem> &locs = *(std::vector<LocationItem> *) context;
    const RiJson *list = root.Get ( "locations" );
    if ( !list || !list->IsArray () ) { Warn ( source, root.line, "needs a \"locations\" array" ); return; }

    for ( size_t i = 0; i < list->items.size (); ++i ) {
        const RiJson &e = list->items[i];
        if ( !e.IsObject () ) { Warn ( source, e.line, "each location must be an object" ); continue; }
        std::string city = RiUtf8ToLatin1 ( e.GetString ( "city", "" ) );
        if ( city.empty () ) { Warn ( source, e.line, "location needs a \"city\"" ); continue; }

        int idx = -1;
        for ( size_t j = 0; j < locs.size (); ++j ) if ( locs[j].city == city ) { idx = (int) j; break; }

        if ( e.GetBool ( "remove", false ) ) {
            if ( idx >= 0 ) locs.erase ( locs.begin () + idx );
            else Warn ( source, e.line, "\"" + city + "\": nothing to remove" );
            continue;
        }

        LocationItem loc;
        bool isnew = idx < 0;
        if ( isnew ) { loc.city = city; loc.x = loc.y = loc.dx = loc.dy = -1; }
        else loc = locs[idx];

        bool bad = false;
        if ( e.Has ( "country" ) ) loc.country = RiUtf8ToLatin1 ( e.GetString ( "country", "" ) );
        bool hx = GetIntField ( e, "x", loc.x, source, bad );
        bool hy = GetIntField ( e, "y", loc.y, source, bad );
        bool hdx = GetIntField ( e, "defcon_x", loc.dx, source, bad );
        bool hdy = GetIntField ( e, "defcon_y", loc.dy, source, bad );
        if ( bad ) continue;
        if ( isnew && ( !hx || !hy ) ) { Warn ( source, e.line, "\"" + city + "\": a new location needs \"x\" and \"y\"" ); continue; }
        // The DEFCON-style map uses a slightly different projection; default to the normal spot.
        if ( isnew && !hdx ) loc.dx = loc.x;
        if ( isnew && !hdy ) loc.dy = loc.y;
        if ( loc.x < 0 || loc.y < 0 || loc.dx < 0 || loc.dy < 0 ) { Warn ( source, e.line, "\"" + city + "\": coordinates can't be negative" ); continue; }

        if ( isnew ) locs.push_back ( loc );
        else locs[idx] = loc;
    }
}

struct FileEntry
{
    std::string path;
    int layer;
};

bool FileOrder ( const FileEntry &a, const FileEntry &b )
{
    if ( a.layer != b.layer ) return a.layer < b.layer;
    return a.path < b.path;
}

bool EndsWith ( const std::string &s, const char *suffix )
{
    size_t n = strlen ( suffix );
    return s.size () >= n && s.compare ( s.size () - n, n, suffix ) == 0;
}

}   // namespace

// ---- public ------------------------------------------------------------------

std::string RiUtf8ToLatin1 ( const std::string &in )
{
    std::string out;
    out.reserve ( in.size () );
    size_t i = 0;
    while ( i < in.size () ) {
        unsigned char c = (unsigned char) in[i];
        if ( c < 0x80 ) { out += (char) c; ++i; continue; }
        int len = ( c & 0xE0 ) == 0xC0 ? 2 : ( c & 0xF0 ) == 0xE0 ? 3 : ( c & 0xF8 ) == 0xF0 ? 4 : 0;
        bool valid = len > 0 && i + len <= in.size ();
        unsigned long cp = 0;
        if ( valid ) {
            cp = c & ( 0x7F >> len );
            for ( int k = 1; k < len; ++k ) {
                unsigned char cc = (unsigned char) in[i + k];
                if ( ( cc & 0xC0 ) != 0x80 ) { valid = false; break; }
                cp = ( cp << 6 ) | ( cc & 0x3F );
            }
        }
        if ( !valid ) { out += (char) c; ++i; continue; }      // not UTF-8: keep the byte (Latin-1 input)
        out += cp <= 0xFF ? (char) cp : '?';
        i += len;
    }
    return out;
}

int RiForEachDataFile ( const char *directory, RiDataFileFn fn, void *context )
{
    std::vector<FileEntry> files;
    DArray <char *> *names = ListDirectory ( (char *) directory, (char *) ".json" );
    for ( int i = 0; i < names->Size (); ++i ) {
        if ( !names->ValidIndex ( i ) ) continue;
        std::string name = names->GetData ( i );
        delete [] names->GetData ( i );
        if ( !EndsWith ( name, ".json" ) ) continue;
        // Only direct children of 'directory'.
        if ( name.find ( '/', strlen ( directory ) ) != std::string::npos ) continue;
        FileEntry fe;
        fe.path = name;
        fe.layer = RsArchiveFileLayer ( (char *) name.c_str () );
        if ( fe.layer < 0 ) continue;
        files.push_back ( fe );
    }
    delete names;

    std::sort ( files.begin (), files.end (), FileOrder );

    int count = 0;
    for ( size_t i = 0; i < files.size (); ++i ) {
        std::string source = files[i].path;
        if ( files[i].layer > 0 ) source += std::string ( " [" ) + RsOverlayLabel ( files[i].layer ) + "]";

        char *disk = RsArchiveFileOpen ( (char *) files[i].path.c_str () );
        std::string text;
        bool read = disk && RiReadWholeFile ( disk, text );
        RsArchiveFileClose ( (char *) files[i].path.c_str (), NULL );
        if ( !read ) { Warn ( source, 0, "could not be read" ); continue; }

        RiJson root;
        std::string err;
        if ( !RiJsonParse ( text, root, err ) ) { Warn ( source, 0, err + " (file skipped)" ); continue; }
        if ( !root.IsObject () ) { Warn ( source, 0, "must be a JSON object (file skipped)" ); continue; }
        int format = root.GetInt ( "format", 1 );
        if ( format > 1 ) Warn ( source, 0, "uses a newer data format than this game knows; loading what it can" );

        fn ( root, source, files[i].layer, context );
        ++count;
    }
    return count;
}

bool RiGameDataLoad ( std::string &error )
{
    g_warnings.clear ();
    g_software.clear ();
    g_hardware.clear ();
    g_locations.clear ();
    g_locationsDefcon.clear ();
    FreeStrings ();

    UpgradeTable sw; sw.kind = "software"; sw.software = true;
    UpgradeTable hw; hw.kind = "hardware"; hw.software = false;
    std::vector<LocationItem> locs;

    RiForEachDataFile ( "data/software/", UpgradeFileFn, &sw );
    RiForEachDataFile ( "data/hardware/", UpgradeFileFn, &hw );
    RiForEachDataFile ( "data/gatewaylocations/", LocationFileFn, &locs );

    if ( sw.items.empty () ) { error = "No software found in data/software/*.json. Is the data folder next to the game installed?"; return false; }
    if ( hw.items.empty () ) { error = "No hardware found in data/hardware/*.json. Is the data folder next to the game installed?"; return false; }
    if ( locs.empty () )     { error = "No gateway locations found in data/gatewaylocations/*.json."; return false; }

    UpgradeTable *tables[2] = { &sw, &hw };
    std::vector<ComputerUpgrade> *outs[2] = { &g_software, &g_hardware };
    for ( int t = 0; t < 2; ++t ) {
        for ( size_t i = 0; i < tables[t]->items.size (); ++i ) {
            const UpgradeItem &item = tables[t]->items[i];
            char *name = Keep ( item.name );
            for ( size_t v = 0; v < item.versions.size (); ++v ) {
                ComputerUpgrade cu;
                cu.name        = name;
                cu.TYPE        = item.type;
                cu.cost        = item.versions[v].cost;
                cu.size        = item.versions[v].size;
                cu.data        = item.versions[v].data;
                cu.description = Keep ( item.versions[v].description );
                outs[t]->push_back ( cu );
            }
        }
    }

    for ( size_t i = 0; i < locs.size (); ++i ) {
        PhysicalGatewayLocation p;
        p.city    = Keep ( locs[i].city );
        p.country = Keep ( locs[i].country );
        p.x = locs[i].x;
        p.y = locs[i].y;
        g_locations.push_back ( p );
        p.x = locs[i].dx;
        p.y = locs[i].dy;
        g_locationsDefcon.push_back ( p );
    }

    // UPLINK_DUMP_GAMEDATA=<file> writes the merged tables as text, one row per
    // line (S/H = software/hardware: name|type|cost|size|data|description,
    // L/D = gateway location on the normal/DEFCON map). For checking mods and
    // for the parity test against the original compiled-in tables.
    const char *dumppath = getenv ( "UPLINK_DUMP_GAMEDATA" );
    if ( dumppath && *dumppath ) {
        FILE *f = fopen ( dumppath, "wb" );
        if ( f ) {
            for ( size_t i = 0; i < g_software.size (); ++i ) {
                const ComputerUpgrade &c = g_software[i];
                fprintf ( f, "S|%s|%d|%d|%d|%d|%s\n", c.name, c.TYPE, c.cost, c.size, c.data, c.description );
            }
            for ( size_t i = 0; i < g_hardware.size (); ++i ) {
                const ComputerUpgrade &c = g_hardware[i];
                fprintf ( f, "H|%s|%d|%d|%d|%d|%s\n", c.name, c.TYPE, c.cost, c.size, c.data, c.description );
            }
            for ( size_t i = 0; i < g_locations.size (); ++i ) {
                const PhysicalGatewayLocation &a = g_locations[i], &b = g_locationsDefcon[i];
                fprintf ( f, "L|%s|%s|%d|%d\nD|%s|%s|%d|%d\n", a.city, a.country, a.x, a.y, b.city, b.country, b.x, b.y );
            }
            fclose ( f );
            printf ( "DATA : wrote %s\n", dumppath );
        }
    }

    printf ( "DATA : loaded %d software rows, %d hardware rows, %d gateway locations (%d warning(s))\n",
             (int) g_software.size (), (int) g_hardware.size (), (int) g_locations.size (), (int) g_warnings.size () );
    return true;
}

int RiGameDataSoftwareCount ()                 { return (int) g_software.size (); }
const ComputerUpgrade *RiGameDataSoftware ()    { return g_software.empty () ? NULL : &g_software[0]; }
int RiGameDataHardwareCount ()                 { return (int) g_hardware.size (); }
const ComputerUpgrade *RiGameDataHardware ()    { return g_hardware.empty () ? NULL : &g_hardware[0]; }
int RiGameDataGatewayLocationCount ()          { return (int) g_locations.size (); }
const PhysicalGatewayLocation *RiGameDataGatewayLocations ()       { return g_locations.empty () ? NULL : &g_locations[0]; }
const PhysicalGatewayLocation *RiGameDataGatewayLocationsDefcon () { return g_locationsDefcon.empty () ? NULL : &g_locationsDefcon[0]; }
const std::vector<std::string> &RiGameDataWarnings ()             { return g_warnings; }

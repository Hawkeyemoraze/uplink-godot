// ReImagined: B2 Security v2 system definitions. See securitydefs.h.

#include <stdio.h>
#include <string.h>

#include "reimagined/data/rijson.h"
#include "reimagined/security/securitydefs.h"

// Same values as COMPUTER_TYPE_* in world/computer/computer.h (checked by a
// static_assert in securityv2.cpp, which can include the game headers).
#define T_PUBLICACCESS      1
#define T_INTERNALSERVICES  2
#define T_MAINFRAME         4
#define T_BANK              8
#define T_PERSONAL          16
#define T_VOICEPHONE        32
#define T_LAN               64

static std::vector<RiSecSystemDef> g_defs;

// ---- RiSecSystemDef ----------------------------------------------------------

int RiSecSystemDef::Param ( const char *key, int difficulty, int def ) const
{
    std::map< std::string, std::vector<double> >::const_iterator it = numbers.find ( key );
    if ( it == numbers.end () || it->second.empty () ) return def;
    int i = difficulty - 1;
    if ( i < 0 ) i = 0;
    if ( i >= (int) it->second.size () ) i = (int) it->second.size () - 1;
    return (int) it->second[i];
}

const std::vector<std::string> *RiSecSystemDef::List ( const char *key ) const
{
    std::map< std::string, std::vector<std::string> >::const_iterator it = lists.find ( key );
    return it == lists.end () ? NULL : &it->second;
}

bool RiSecSystemDef::AcceptsSoftware ( const char *softwarename ) const
{
    if ( !softwarename ) return false;
    for ( size_t i = 0; i < software.size (); ++i )
        if ( software[i] == softwarename ) return true;
    return false;
}

// ---- helpers -----------------------------------------------------------------

int RiSecComputerTypeFromName ( const std::string &n )
{
    if ( n == "public_access" )     return T_PUBLICACCESS;
    if ( n == "internal_services" ) return T_INTERNALSERVICES;
    if ( n == "mainframe" )         return T_MAINFRAME;
    if ( n == "bank" )              return T_BANK;
    if ( n == "personal" )          return T_PERSONAL;
    if ( n == "voice_phone" )       return T_VOICEPHONE;
    if ( n == "lan" )               return T_LAN;
    if ( n == "any" )               return T_PUBLICACCESS | T_INTERNALSERVICES | T_MAINFRAME | T_BANK |
                                           T_PERSONAL | T_VOICEPHONE | T_LAN;
    return 0;
}

static void Warn ( std::vector<std::string> &w, const std::string &source, int line, const std::string &msg )
{
    char buf [64];
    snprintf ( buf, sizeof ( buf ), " line %d: ", line );
    std::string s = source + buf + msg;
    printf ( "DATA : %s\n", s.c_str () );
    w.push_back ( s );
}

static bool ValidId ( const std::string &id )
{
    if ( id.empty () || id.size () > 63 ) return false;
    for ( size_t i = 0; i < id.size (); ++i ) {
        char c = id[i];
        if ( !( ( c >= 'a' && c <= 'z' ) || ( c >= '0' && c <= '9' ) || c == '_' || c == '-' || c == '.' ) ) return false;
    }
    return true;
}

// A string, or an array of strings (joined lines for text, kept as items for lists).
static bool ReadStrings ( const RiJson &v, std::vector<std::string> &out )
{
    out.clear ();
    if ( v.IsString () ) { out.push_back ( v.string ); return true; }
    if ( !v.IsArray () ) return false;
    for ( size_t i = 0; i < v.items.size (); ++i ) {
        if ( !v.items[i].IsString () ) return false;
        out.push_back ( v.items[i].string );
    }
    return true;
}

static bool ReadPlacement ( const RiJson &p, RiSecPlacement &out, std::string &err )
{
    if ( !p.IsObject () ) { err = "placement must be an object"; return false; }

    const RiJson *types = p.Get ( "computer_types" );
    std::vector<std::string> names;
    if ( !types || !ReadStrings ( *types, names ) || names.empty () ) { err = "placement needs \"computer_types\" (array of names)"; return false; }
    for ( size_t i = 0; i < names.size (); ++i ) {
        int t = RiSecComputerTypeFromName ( names[i] );
        if ( !t ) { err = "unknown computer type \"" + names[i] + "\""; return false; }
        out.computertypes |= t;
    }

    if ( const RiJson *c = p.Get ( "companies" ) )         if ( !ReadStrings ( *c, out.companies ) )        { err = "\"companies\" must be an array of strings"; return false; }
    if ( const RiJson *c = p.Get ( "exclude_companies" ) ) if ( !ReadStrings ( *c, out.excludecompanies ) ) { err = "\"exclude_companies\" must be an array of strings"; return false; }

    std::string mode = p.GetString ( "mode", "high_security" );
    if      ( mode == "high_security" ) out.mode = RI_SECV2_MODE_HIGHSECURITY;
    else if ( mode == "after_login" )   out.mode = RI_SECV2_MODE_AFTERLOGIN;
    else { err = "unknown placement mode \"" + mode + "\" (high_security, after_login)"; return false; }

    out.chance = p.GetInt ( "chance", 100 );
    if ( out.chance < 0 ) out.chance = 0;
    if ( out.chance > 100 ) out.chance = 100;

    const RiJson *d = p.Get ( "difficulty" );
    if ( d && d->IsNumber () ) out.difficultymin = out.difficultymax = (int) d->number;
    else if ( d && d->IsArray () && d->items.size () == 2 && d->items[0].IsNumber () && d->items[1].IsNumber () ) {
        out.difficultymin = (int) d->items[0].number;
        out.difficultymax = (int) d->items[1].number;
    }
    else if ( d ) { err = "\"difficulty\" must be a number or [min, max]"; return false; }
    if ( out.difficultymin < 1 ) out.difficultymin = 1;
    if ( out.difficultymax > RI_SECV2_MAX_DIFFICULTY ) out.difficultymax = RI_SECV2_MAX_DIFFICULTY;
    if ( out.difficultymin > RI_SECV2_MAX_DIFFICULTY ) out.difficultymin = RI_SECV2_MAX_DIFFICULTY;
    if ( out.difficultymax < out.difficultymin ) out.difficultymax = out.difficultymin;
    return true;
}

// Applies the fields present in 'e' onto 'def'. Returns false (with err) on a bad field.
static bool ApplyFields ( const RiJson &e, RiSecSystemDef &def, std::string &err )
{
    bool ok = true;
    if ( e.Has ( "kind" ) )  { def.kind  = e.GetString ( "kind", "", &ok );  if ( !ok ) { err = "\"kind\" must be a string"; return false; } }
    if ( e.Has ( "name" ) )  { def.name  = e.GetString ( "name", "", &ok );  if ( !ok ) { err = "\"name\" must be a string"; return false; } }
    if ( e.Has ( "title" ) ) { def.title = e.GetString ( "title", "", &ok ); if ( !ok ) { err = "\"title\" must be a string"; return false; } }
    if ( const RiJson *h = e.Get ( "help" ) )     if ( !ReadStrings ( *h, def.help ) )     { err = "\"help\" must be a string or an array of lines"; return false; }
    if ( const RiJson *s = e.Get ( "software" ) ) if ( !ReadStrings ( *s, def.software ) ) { err = "\"software\" must be a string or an array of names"; return false; }
    if ( e.Has ( "grant_level" ) ) def.grantlevel = e.GetInt ( "grant_level", def.grantlevel );
    if ( def.grantlevel < 1 ) def.grantlevel = 1;
    if ( def.grantlevel > 9 ) def.grantlevel = 9;

    if ( const RiJson *t = e.Get ( "trace" ) ) {
        if ( !t->IsObject () ) { err = "\"trace\" must be an object"; return false; }
        def.traceonopen    = t->GetBool ( "on_open", def.traceonopen );
        def.traceontool    = t->GetBool ( "on_tool", def.traceontool );
        def.lockoutseconds = t->GetInt  ( "lockout_seconds", def.lockoutseconds );
        def.toolticks      = t->GetInt  ( "tool_ticks", def.toolticks );
        if ( def.lockoutseconds < 0 ) def.lockoutseconds = 0;
        if ( def.toolticks < 1 ) def.toolticks = 1;
    }

    if ( const RiJson *p = e.Get ( "params" ) ) {
        if ( !p->IsObject () ) { err = "\"params\" must be an object"; return false; }
        for ( size_t i = 0; i < p->members.size (); ++i ) {
            const std::string &key = p->members[i].first;
            const RiJson &v = p->members[i].second;
            if ( v.IsNumber () ) { def.numbers[key] = std::vector<double> ( 1, v.number ); continue; }
            if ( v.IsArray () && !v.items.empty () && v.items[0].IsNumber () ) {
                std::vector<double> nums;
                for ( size_t k = 0; k < v.items.size (); ++k ) {
                    if ( !v.items[k].IsNumber () ) { err = "param \"" + key + "\" mixes numbers and other values"; return false; }
                    nums.push_back ( v.items[k].number );
                }
                def.numbers[key] = nums;
                continue;
            }
            std::vector<std::string> strs;
            if ( ReadStrings ( v, strs ) ) { def.lists[key] = strs; continue; }
            err = "param \"" + key + "\" must be a number, an array of numbers or an array of strings";
            return false;
        }
    }

    if ( const RiJson *pl = e.Get ( "placements" ) ) {
        if ( !pl->IsArray () ) { err = "\"placements\" must be an array"; return false; }
        std::vector<RiSecPlacement> list;
        for ( size_t i = 0; i < pl->items.size (); ++i ) {
            RiSecPlacement p;
            if ( !ReadPlacement ( pl->items[i], p, err ) ) return false;
            list.push_back ( p );
        }
        def.placements = list;      // a given list replaces the old one
    }
    return true;
}

// ---- public ------------------------------------------------------------------

void RiSecDefsClear ()
{
    g_defs.clear ();
}

void RiSecDefsApplyFile ( const RiJson &root, const std::string &source, std::vector<std::string> &warnings )
{
    const RiJson *systems = root.Get ( "systems" );
    if ( !systems ) return;
    if ( !systems->IsArray () ) { Warn ( warnings, source, systems->line, "\"systems\" must be an array" ); return; }

    for ( size_t i = 0; i < systems->items.size (); ++i ) {
        const RiJson &e = systems->items[i];
        if ( !e.IsObject () ) { Warn ( warnings, source, e.line, "system entry must be an object (skipped)" ); continue; }
        std::string id = e.GetString ( "id", "" );
        if ( !ValidId ( id ) ) { Warn ( warnings, source, e.line, "system needs an \"id\" of 1-63 characters a-z 0-9 _ - . (skipped)" ); continue; }

        int found = -1;
        for ( size_t k = 0; k < g_defs.size (); ++k ) if ( g_defs[k].id == id ) { found = (int) k; break; }

        if ( e.GetBool ( "remove", false ) ) {
            if ( found >= 0 ) g_defs.erase ( g_defs.begin () + found );
            continue;
        }

        RiSecSystemDef def;
        if ( found >= 0 && !e.GetBool ( "replace", false ) ) def = g_defs[found];
        def.id = id;

        std::string err;
        if ( !ApplyFields ( e, def, err ) ) { Warn ( warnings, source, e.line, "system \"" + id + "\": " + err + " (skipped)" ); continue; }
        if ( def.kind.empty () ) { Warn ( warnings, source, e.line, "system \"" + id + "\" has no \"kind\" (skipped)" ); continue; }
        if ( def.name.empty () ) def.name = id;
        if ( def.title.empty () ) def.title = def.name;

        if ( found >= 0 ) g_defs[found] = def;
        else              g_defs.push_back ( def );
    }
}

int RiSecDefCount ()
{
    return (int) g_defs.size ();
}

const RiSecSystemDef *RiSecDefAt ( int index )
{
    if ( index < 0 || index >= (int) g_defs.size () ) return NULL;
    return &g_defs[index];
}

const RiSecSystemDef *RiSecDefFind ( const char *id )
{
    if ( !id ) return NULL;
    for ( size_t i = 0; i < g_defs.size (); ++i )
        if ( g_defs[i].id == id ) return &g_defs[i];
    return NULL;
}

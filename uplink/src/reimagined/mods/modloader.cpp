// ReImagined (D2-a): mods/ folder convention and mounting. See modloader.h.

#ifdef WIN32
#include <io.h>
#include <sys/types.h>
#include <sys/stat.h>
#else
#include <dirent.h>
#include <sys/types.h>
#include <sys/stat.h>
#endif

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

#include <algorithm>
#include <string>
#include <vector>

#include "redshirt.h"
#include "bungle.h"

#include "reimagined/data/rijson.h"
#include "reimagined/mods/modloader.h"
#include "reimagined/platform/userpaths.h"

namespace {

std::vector<RiModInfo> g_found;
int g_mounted = 0;

#ifdef WIN32
const char SEP = '\\';
#else
const char SEP = '/';
#endif

std::string WithSep ( const std::string &dir )
{
    if ( dir.empty () ) return dir;
    char last = dir[dir.size () - 1];
    if ( last == '/' || last == '\\' ) return dir;
    return dir + SEP;
}

bool IsDir ( const std::string &path )
{
#ifdef WIN32
    std::string p = path;
    while ( p.size () > 3 && ( p[p.size () - 1] == '/' || p[p.size () - 1] == '\\' ) ) p.erase ( p.size () - 1 );
    struct _stat st;
    return _stat ( p.c_str (), &st ) == 0 && ( st.st_mode & _S_IFDIR );
#else
    struct stat st;
    return stat ( path.c_str (), &st ) == 0 && S_ISDIR ( st.st_mode );
#endif
}

bool EndsWithNoCase ( const std::string &s, const char *suffix )
{
    size_t n = strlen ( suffix );
    if ( s.size () < n ) return false;
    for ( size_t i = 0; i < n; ++i )
        if ( tolower ( (unsigned char) s[s.size () - n + i] ) != tolower ( (unsigned char) suffix[i] ) ) return false;
    return true;
}

// Names (not paths) of the entries in 'dir', sorted, without "." entries.
std::vector<std::string> ListEntries ( const std::string &dir )
{
    std::vector<std::string> names;
#ifdef WIN32
    std::string search = WithSep ( dir ) + "*";
    _finddata_t fd;
    intptr_t h = _findfirst ( search.c_str (), &fd );
    if ( h != -1 ) {
        do {
            if ( fd.name[0] == '.' ) continue;
            names.push_back ( fd.name );
        } while ( _findnext ( h, &fd ) == 0 );
        _findclose ( h );
    }
#else
    DIR *d = opendir ( dir.c_str () );
    if ( d ) {
        struct dirent *e;
        while ( ( e = readdir ( d ) ) != NULL ) {
            if ( e->d_name[0] == '.' ) continue;
            names.push_back ( e->d_name );
        }
        closedir ( d );
    }
#endif
    std::sort ( names.begin (), names.end () );
    return names;
}

void Problem ( const std::string &where, const std::string &msg )
{
    printf ( "MODS : %s: %s\n", where.c_str (), msg.c_str () );
}

// Parses a manifest. Returns false (with a message) if the mod can't be used.
bool ParseManifest ( const std::string &text, const std::string &where, RiModInfo &mod )
{
    RiJson root;
    std::string err;
    if ( !RiJsonParse ( text, root, err ) ) { Problem ( where, "mod.json: " + err ); return false; }
    if ( !root.IsObject () ) { Problem ( where, "mod.json must be a JSON object" ); return false; }

    bool ok = true;
    int format = root.GetInt ( "format", 1, &ok );
    if ( format > 1 ) Problem ( where, "mod.json uses a newer format than this game knows; loading it anyway" );

    mod.id          = root.GetString ( "id", "", &ok );
    mod.name        = root.GetString ( "name", mod.id.c_str (), &ok );
    mod.version     = root.GetString ( "version", "", &ok );
    mod.author      = root.GetString ( "author", "", &ok );
    mod.description = root.GetString ( "description", "", &ok );
    mod.enabled     = root.GetBool   ( "enabled", true, &ok );
    mod.priority    = root.GetInt    ( "priority", 0, &ok );
    if ( !ok ) Problem ( where, "mod.json has a field of the wrong type (ignored)" );

    if ( !RiModIdValid ( mod.id ) ) {
        Problem ( where, "mod.json needs an \"id\" of 1-64 characters from a-z 0-9 . _ -" );
        return false;
    }
    return true;
}

void ScanRoot ( const std::string &root, const char *rootlabel )
{
    if ( root.empty () || !IsDir ( root ) ) return;

    std::vector<std::string> names = ListEntries ( root );
    for ( size_t i = 0; i < names.size (); ++i ) {
        std::string full = WithSep ( root ) + names[i];
        RiModInfo mod;
        mod.archive = false;
        mod.enabled = true;
        mod.priority = 0;
        mod.layer = 0;
        std::string text;

        if ( IsDir ( full ) ) {
            mod.path = WithSep ( full );
            if ( !RiReadWholeFile ( ( mod.path + "mod.json" ).c_str (), text ) ) continue;     // not a mod folder
        }
        else if ( EndsWithNoCase ( names[i], ".zip" ) ) {
            mod.path = full;
            mod.archive = true;
            int size = 0;
            char *data = BglReadZipEntry ( full.c_str (), "mod.json", &size );
            if ( !data ) { Problem ( full, "no mod.json at the top level of the archive" ); continue; }
            text.assign ( data, size );
            delete [] data;
        }
        else continue;

        if ( !ParseManifest ( text, full, mod ) ) continue;

        // Same id seen before: the later place (user folder, then UPLINK_MODS_DIR) wins.
        for ( size_t j = 0; j < g_found.size (); ++j ) {
            if ( g_found[j].id == mod.id ) {
                printf ( "MODS : %s (%s) replaces %s\n", full.c_str (), rootlabel, g_found[j].path.c_str () );
                g_found.erase ( g_found.begin () + j );
                break;
            }
        }
        g_found.push_back ( mod );
    }
}

bool LoadOrder ( const RiModInfo &a, const RiModInfo &b )
{
    if ( a.priority != b.priority ) return a.priority < b.priority;
    return a.id < b.id;
}

}   // namespace

bool RiModIdValid ( const std::string &id )
{
    if ( id.empty () || id.size () > 64 ) return false;
    for ( size_t i = 0; i < id.size (); ++i ) {
        char c = id[i];
        if ( !( ( c >= 'a' && c <= 'z' ) || ( c >= '0' && c <= '9' ) || c == '.' || c == '_' || c == '-' ) ) return false;
    }
    return true;
}

int RiModsMountAll ( const char *apppath, const char *userpath )
{
    g_found.clear ();
    g_mounted = 0;

    const char *nomods = getenv ( "UPLINK_NO_MODS" );
    if ( nomods && *nomods && strcmp ( nomods, "0" ) != 0 ) {
        printf ( "MODS : UPLINK_NO_MODS is set, starting without mods\n" );
        return 0;
    }

    std::string approot  = apppath ? WithSep ( std::string ( apppath ) + "mods" ) : std::string ();
    std::string userroot = userpath && *userpath ? WithSep ( std::string ( userpath ) + "mods" ) : std::string ();

    // Make the user's mods folder so players can see where mods go.
    if ( !userroot.empty () && userroot != approot ) RiMakeDirectories ( userroot.c_str () );

    ScanRoot ( approot, "game folder" );
    if ( userroot != approot ) ScanRoot ( userroot, "user folder" );

    const char *extra = getenv ( "UPLINK_MODS_DIR" );
    if ( extra && *extra ) ScanRoot ( WithSep ( extra ), "UPLINK_MODS_DIR" );

    std::stable_sort ( g_found.begin (), g_found.end (), LoadOrder );

    for ( size_t i = 0; i < g_found.size (); ++i ) {
        RiModInfo &mod = g_found[i];
        if ( !mod.enabled ) {
            printf ( "MODS : %s %s is disabled in its mod.json\n", mod.id.c_str (), mod.version.c_str () );
            continue;
        }
        char label [192];
        snprintf ( label, sizeof(label), mod.version.empty () ? "mod %s" : "mod %s %s", mod.id.c_str (), mod.version.c_str () );
        mod.layer = RsMountOverlay ( mod.path.c_str (), label );
        if ( mod.layer > 0 ) ++g_mounted;
        else Problem ( mod.path, "could not be mounted" );
    }

    printf ( "MODS : %d mod(s) found, %d mounted\n", (int) g_found.size (), g_mounted );
    return g_mounted;
}

const std::vector<RiModInfo> &RiModsFound ()
{
    return g_found;
}

int RiModsMountedCount ()
{
    return g_mounted;
}

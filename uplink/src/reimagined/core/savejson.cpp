// ReImagined: JSON save blocks (see savejson.h).
#include <stdio.h>
#include <string.h>
#include <map>
#include <string>
#include <vector>

#include "reimagined/core/savejson.h"
#include "reimagined/core/saveext.h"
#include "reimagined/core/saveio.h"

namespace {

std::vector<RiJsonBlock> &Blocks ()
{
    static std::vector<RiJsonBlock> list;     // function-local: safe during static init
    return list;
}

std::map< std::string, std::map<int, RiJsonMigrationFn> > &Migrations ()
{
    static std::map< std::string, std::map<int, RiJsonMigrationFn> > m;
    return m;
}

RiJson s_kept = RiJson::Object ();             // blocks this build does not know, written back as read
RiJsonBlockStats s_stats = { 0, 0, 0, 0, 0 };

bool ValidTag ( const char *tag )
{
    if ( !tag || !*tag || strlen ( tag ) > 63 ) return false;
    for ( const char *c = tag; *c; ++c )
        if ( (unsigned char) *c < 0x21 || (unsigned char) *c > 0x7e || *c == '"' || *c == '\\' ) return false;
    return true;
}

void ResetBlock ( const RiJsonBlock &b ) { if ( b.reset ) b.reset (); }

}   // namespace

bool RiRegisterJsonBlock ( const RiJsonBlock &block )
{
    if ( !ValidTag ( block.tag ) || block.version < 1 || !block.save || !block.load ) {
        RiRegistryReportProblem ( "savejson", "invalid JSON block '%s'", block.tag ? block.tag : "(null)" );
        return false;
    }
    if ( RiFindJsonBlock ( block.tag ) ) {
        RiRegistryReportProblem ( "savejson", "duplicate JSON block tag '%s'", block.tag );
        return false;
    }
    Blocks ().push_back ( block );
    return true;
}

bool RiRegisterJsonMigration ( const char *tag, int fromVersion, RiJsonMigrationFn fn )
{
    if ( !ValidTag ( tag ) || fromVersion < 1 || !fn ) {
        RiRegistryReportProblem ( "savejson", "invalid migration for '%s' from v%d", tag ? tag : "(null)", fromVersion );
        return false;
    }
    std::map<int, RiJsonMigrationFn> &m = Migrations () [tag];
    if ( m.count ( fromVersion ) ) {
        RiRegistryReportProblem ( "savejson", "duplicate migration for '%s' from v%d", tag, fromVersion );
        return false;
    }
    m [fromVersion] = fn;
    return true;
}

int RiJsonBlockCount () { return (int) Blocks ().size (); }

const RiJsonBlock *RiGetJsonBlock ( int index )
{
    return index >= 0 && index < (int) Blocks ().size () ? &Blocks () [index] : NULL;
}

const RiJsonBlock *RiFindJsonBlock ( const char *tag )
{
    if ( !tag ) return NULL;
    for ( size_t i = 0; i < Blocks ().size (); ++i )
        if ( strcmp ( Blocks () [i].tag, tag ) == 0 ) return &Blocks () [i];
    return NULL;
}

void RiJsonBlocksResetAll ()
{
    s_kept = RiJson::Object ();
    for ( size_t i = 0; i < Blocks ().size (); ++i ) ResetBlock ( Blocks () [i] );
}

RiJson RiJsonBlocksSnapshot ()
{
    RiJson blocks = RiJson::Object ();
    for ( size_t i = 0; i < Blocks ().size (); ++i ) {
        const RiJsonBlock &b = Blocks () [i];
        blocks.Set ( b.tag, RiJson::Object ().Set ( "v", RiJson::Num ( b.version ) ).Set ( "data", b.save () ) );
    }
    for ( size_t i = 0; i < s_kept.members.size (); ++i )
        if ( !RiFindJsonBlock ( s_kept.members [i].first.c_str () ) )
            blocks.Set ( s_kept.members [i].first.c_str (), s_kept.members [i].second );
    return RiJson::Object ().Set ( "format", RiJson::Num ( 1 ) ).Set ( "blocks", blocks );
}

bool RiJsonBlocksLoad ( const std::string &payload )
{
    s_stats.loaded = s_stats.migrated = s_stats.unknown = s_stats.tooNew = s_stats.failed = 0;
    RiJsonBlocksResetAll ();

    RiJson root;
    std::string error;
    if ( !RiJsonParse ( payload, root, error ) || !root.IsObject () ) {
        printf ( "ReImagined: CORE.json is not valid JSON (%s); JSON blocks keep their defaults\n", error.c_str () );
        return false;
    }
    const RiJson *blocks = root.Get ( "blocks" );
    if ( !blocks || !blocks->IsObject () ) return false;

    for ( size_t i = 0; i < blocks->members.size (); ++i ) {
        const std::string &tag = blocks->members [i].first;
        const RiJson &entry = blocks->members [i].second;
        const RiJsonBlock *b = RiFindJsonBlock ( tag.c_str () );
        if ( !b ) { s_kept.Set ( tag.c_str (), entry ); ++s_stats.unknown; continue; }

        int v = entry.GetInt ( "v", 0 );
        const RiJson *dataPtr = entry.Get ( "data" );
        if ( v < 1 || !dataPtr ) { ++s_stats.failed; ResetBlock ( *b ); continue; }
        if ( v > b->version ) {
            printf ( "ReImagined: JSON block '%s' v%d is newer than this build (v%d); kept defaults\n", tag.c_str (), v, b->version );
            ++s_stats.tooNew;
            continue;
        }
        RiJson data = *dataPtr;
        bool ok = true, migrated = v < b->version;
        std::map<int, RiJsonMigrationFn> &m = Migrations () [tag];
        for ( ; ok && v < b->version; ++v ) {
            std::map<int, RiJsonMigrationFn>::iterator it = m.find ( v );
            ok = it != m.end () && it->second ( data );
            if ( !ok ) printf ( "ReImagined: JSON block '%s': no working migration from v%d; reset\n", tag.c_str (), v );
        }
        if ( ok ) ok = b->load ( data, b->version );
        if ( ok ) { ++s_stats.loaded; if ( migrated ) ++s_stats.migrated; }
        else      { ++s_stats.failed; ResetBlock ( *b ); }
    }
    return true;
}

const RiJsonBlockStats &RiJsonBlocksLastStats () { return s_stats; }


// ---- carried in the extension chunk -------------------------------------------------

static void CoreJson_Save ( FILE *file )
{
    RiWriteStr ( file, RiJsonWrite ( RiJsonBlocksSnapshot () ) );
}

static bool CoreJson_Load ( FILE *file, int )
{
    std::string payload;
    if ( !RiReadStr ( file, payload, RI_SAVEEXT_MAX_BLOCK ) ) return false;
    RiJsonBlocksLoad ( payload );
    return true;   // per-block problems never fail the chunk
}

static RiSaveExtRegistrar g_coreJsonReg ( "CORE.json", 1, CoreJson_Save, CoreJson_Load, RiJsonBlocksResetAll );

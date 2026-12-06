/*

  ReImagined: JSON save blocks (saves v2, phase 1 of docs/reimagined/GODOT.md)

  A feature keeps its saved state as a JSON value instead of a hand-written byte layout.
  Adding a field is just a new key: readers take a default when it is missing, so it needs
  no version bump and no new fixture. A version bump (with a migration) is only for a
  change that old data cannot express by defaults: a rename, a split, a new meaning.

      static RiJson Meta_Save ()                                { return RiJson::Object ().Set ( "n", RiJson::Num ( n ) ); }
      static bool   Meta_Load ( const RiJson &data, int )       { n = data.GetInt ( "n", 0 ); return true; }
      static void   Meta_Reset ()                               { n = 0; }
      RI_REGISTER_JSON_BLOCK ( "CORE.meta", 1, Meta_Save, Meta_Load, Meta_Reset );

  Migrations upgrade stored data one version at a time before load() sees it:

      static bool Meta_V1toV2 ( RiJson &data ) { ... rename keys ... return true; }
      RI_REGISTER_JSON_MIGRATION ( "CORE.meta", 1, Meta_V1toV2 );   // turns v1 data into v2

  Storage: all JSON blocks travel together in one extension block, "CORE.json"
  (saveext.h), whose payload is one length-prefixed UTF-8 string:

      {"format":1,"blocks":{"<tag>":{"v":<version>,"data":<value>}, ...}}

  Loading rules (same spirit as saveext.h)
    - Every block's reset() runs before a new game and before a load.
    - A block missing from the save keeps its defaults.
    - A stored version newer than the registered one is skipped (a newer build wrote it).
    - A stored version older than the registered one is migrated step by step; a missing
      step or a failing migration or load() resets just that block.
    - Blocks nobody registered are kept and written back unchanged, so a build that does
      not know a block does not destroy it.

  Tags: "<slot>.<name>", ASCII, unique, never renamed once shipped.

  */

#ifndef _included_reimagined_savejson_h
#define _included_reimagined_savejson_h

#include <string>

#include "reimagined/core/registrar.h"
#include "reimagined/data/rijson.h"


typedef RiJson (*RiJsonBlockSaveFn)    ();
typedef bool   (*RiJsonBlockLoadFn)    ( const RiJson &data, int version );
typedef void   (*RiJsonBlockResetFn)   ();
typedef bool   (*RiJsonMigrationFn)    ( RiJson &data );      // version N data -> version N+1 data

struct RiJsonBlock
{
    const char         *tag;
    int                 version;    // version written by this build, >= 1
    RiJsonBlockSaveFn   save;       // required
    RiJsonBlockLoadFn   load;       // required: gets data already migrated to 'version'
    RiJsonBlockResetFn  reset;      // optional
};

bool RiRegisterJsonBlock     ( const RiJsonBlock &block );
bool RiRegisterJsonMigration ( const char *tag, int fromVersion, RiJsonMigrationFn fn );

int                RiJsonBlockCount ();
const RiJsonBlock *RiGetJsonBlock   ( int index );
const RiJsonBlock *RiFindJsonBlock  ( const char *tag );

// The CORE.json payload for the current state: {"format":1,"blocks":{...}}.
RiJson RiJsonBlocksSnapshot ();
// Loads a payload as if read from a save (resets first). Returns false only when the text is
// not a JSON object of the expected shape; per-block problems are counted in the stats.
bool   RiJsonBlocksLoad ( const std::string &payload );
void   RiJsonBlocksResetAll ();

struct RiJsonBlockStats
{
    int loaded;     // handed to load()
    int migrated;   // of those, upgraded from an older version first
    int unknown;    // tag not registered (kept for the next save)
    int tooNew;     // stored version newer than registered (block keeps defaults)
    int failed;     // migration missing or failing, or load() returned false (block reset)
};
const RiJsonBlockStats &RiJsonBlocksLastStats ();

struct RiJsonBlockRegistrar
{
    RiJsonBlockRegistrar ( const char *tag, int version, RiJsonBlockSaveFn save, RiJsonBlockLoadFn load, RiJsonBlockResetFn reset = NULL )
    {
        RiJsonBlock b = { tag, version, save, load, reset };
        RiRegisterJsonBlock ( b );
    }
};
struct RiJsonMigrationRegistrar
{
    RiJsonMigrationRegistrar ( const char *tag, int fromVersion, RiJsonMigrationFn fn ) { RiRegisterJsonMigration ( tag, fromVersion, fn ); }
};

#define RI_REGISTER_JSON_BLOCK(tag, version, save, load, reset) \
    static RiJsonBlockRegistrar RI_UNIQUE_NAME(ri_jsonblock_) ( tag, version, save, load, reset )
#define RI_REGISTER_JSON_MIGRATION(tag, fromVersion, fn) \
    static RiJsonMigrationRegistrar RI_UNIQUE_NAME(ri_jsonmig_) ( tag, fromVersion, fn )

#endif

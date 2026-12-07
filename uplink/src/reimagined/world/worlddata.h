// ReImagined (D2-b): companies, servers, LANs and per-person records defined in data.
//
//   data/world/*.json        world-generation settings (number of random companies, people, ...)
//   data/companies/*.json    fixed companies, with the vanilla server set or a chosen one
//   data/servers/*.json      fixed servers: screens, accounts, files, logs, records,
//                            and records added for every person in the world
//   data/lans/*.json         LANs: a random cluster of a chosen difficulty, or a fixed layout
//
// Files merge like the D2-a tables (see gamedata.h): entries are keyed by "id"
// ("name" for companies), later files patch earlier ones field by field, and
// "remove": true deletes an entry. The format is documented in
// docs/reimagined/MODDING.md.
//
// All of this only runs when a new game world is generated, so existing saves
// never change. Hooks in WorldGenerator / RecordGenerator call the functions
// below.

#ifndef _included_reimagined_worlddata_h
#define _included_reimagined_worlddata_h

#include <string>

class Computer;

// Loads the four folders. Called from RiLoadModsAndGameData after the D2-a
// tables. Problems are warnings (debug.log, "DATA :") and skip the bad entry.
void RiWorldDataLoad ();

// A value from data/world/*.json ("world": { key: value }), or 'def'.
int  RiWorldSetting ( const char *key, int def );

// --- generation hooks ------------------------------------------------------

// Phase 2 (vanilla servers in data): called where WorldGenerator::GenerateSpecifics would call one
// of its hand-written Generate* functions. If data defines the company (may be NULL) and every
// listed server id with "vanilla": true, builds them now and returns true; otherwise returns false
// and the caller runs the C++ function. RI_VANILLA_FROM_CODE=1 forces false (tools/ci/vanilla-parity.sh).
bool RiWorldBuildVanilla ( const char *company, const char *const *serverIds );
// One line per call above in the last world: "vanilla[<company>]=data" or "=code" (bot "world vanilla").
std::string RiWorldVanillaReport ();

// End of WorldGenerator::GenerateSpecifics: data companies, then servers, then LANs.
void RiWorldGenerateSpecifics ();

// End of WorldGenerator::GenerateAll: links the player starts with, and the
// optional UPLINK_DUMP_WORLD report.
void RiWorldAfterGenerateAll ();

// From RecordGenerator::GenerateRecords / GenerateRecords_Player: adds the
// "person_records" of every data server that exists in this world.
void RiWorldGenerateRecordsForPerson ( const char *personname, bool isplayer );

// True for a data company with "mission_target": false. WorldGenerator::
// GetRandomCompany skips these, like it skips Government and Uplink.
bool RiWorldIsExcludedCompany ( const char *companyname );

// DNS-style host name of a computer, e.g. "internal.acme-systems.net" (B1/B8).
std::string RiWorldHostName ( Computer *comp );

// F-BEATS: the computer of the data server with this "id", created now if this world does
// not have it yet (a save from before the server existed, or a story server from
// data/story/servers/, which are never created at world generation). Idempotent.
// NULL if there is no such entry or it cannot be built.
Computer *RiWorldEnsureServer ( const char *id );
// The "name" of a data server entry ("" if unknown); does not create it.
std::string RiWorldServerName ( const char *id );

// Number of loaded entries, for tests and the dump.
int  RiWorldDataCount ( const char *kind );     // "companies", "servers", "lans"

#endif

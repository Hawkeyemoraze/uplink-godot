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
class ComputerScreen;
class RiJson;

// Loads the four folders. Called from RiLoadModsAndGameData after the D2-a
// tables. Problems are warnings (debug.log, "DATA :") and skip the bad entry.
void RiWorldDataLoad ();

// A value from data/world/*.json ("world": { key: value }), or 'def'.
int  RiWorldSetting ( const char *key, int def );

// --- generation hooks ------------------------------------------------------

// Phase 2 (vanilla servers in data): called where WorldGenerator::GenerateSpecifics would call one
// of its hand-written Generate* functions. If data defines the company (may be NULL) and every
// listed server id with "vanilla": true, builds them now and returns true; otherwise returns false
// and the caller runs the C++ function. RI_VANILLA_FROM_CODE=1 forces false (tools/ci/vanilla-parity.sh);
// RI_VANILLA_ONLY=<group>,... forces false for every other group (group: the company, else the first id).
bool RiWorldBuildVanilla ( const char *company, const char *const *serverIds );
// One line per call above in the last world: "vanilla[<company>]=data" or "=code" (bot "world vanilla").
// PlotGenerator::Initialise calls it too, for the story companies (data/companies/vanilla-story.json).
std::string RiWorldVanillaReport ();
// RI_VANILLA_PROBE=1 (tools/ci/vanilla-parity.sh): each group above starts from a fixed srand and the
// next rand () after it is added to the report as "rand_after[<group>]=N". This takes it for the last
// group so far and a snapshot of the world; PlotGenerator::Initialise calls it after the story companies.
// Does nothing otherwise.
void RiWorldVanillaProbe ();
// The world as it was at that last RiWorldVanillaProbe call (world describe-all, describe-fixed and every
// person), before the game ran (bot "world vanilla-snapshot"). Empty without RI_VANILLA_PROBE=1.
std::string RiWorldVanillaSnapshot ();

// Phase 2 (server templates in data): data/servertemplates/*.json holds the random-server templates
// that WorldGenerator::GeneratePublicAccessServer, GenerateComputer (access terminal),
// GenerateInternalServicesMachine, GenerateCentralMainframe, GeneratePublicBankServer,
// GenerateEmptyFileServer, GeneratePersonalComputer and GenerateVoicePhoneSystem used to build in C++.
// Each of those calls this first with its kind ("publicaccess", "terminal", "internal", "mainframe",
// "bank", "fileserver", "personal", "voicephone") and the company (or person) name, and returns its
// result when it is not NULL. NULL: the data has no such template (or a mod removed or disabled it),
// RI_TEMPLATES_FROM_CODE=1 is set, or the template cannot be built for this owner. Draws random
// numbers in exactly the order the C++ did, so a world is the same either way (tools/ci/template-parity.sh).
Computer *RiWorldBuildTemplate ( const char *kind, const char *owner );
// The same without the RI_TEMPLATES_FROM_CODE switch (a mod's own template kinds, which have no C++).
Computer *RiWorldBuildTemplateFromData ( const char *kind, const char *owner );
bool RiWorldHasTemplate ( const char *kind );            // loaded and enabled
// Parity check (bot "world template-parity"): 1 forces the C++ path, 0 the data path, -1 normal.
void RiWorldTemplateForce ( int mode );
// "templates=N from_code=0|1" then one line per template: "template[<id>] data=<built> code=<fell back>".
std::string RiWorldTemplateReport ();
// Phase 2 (random LANs, landata.cpp): builds a computer from a template object that is not in
// data/servertemplates/ (the LAN computer of data/lantemplates/). For "type": "lan" the computer is a
// LanComputer and LanGenerator::GenerateLANCluster ( comp, lanDifficulty ) makes its systems and screens.
Computer *RiWorldBuildTemplateJson ( const RiJson &j, const std::string &source, const char *kind, const char *owner, int lanDifficulty );
// One screen in the format of data/servers/ "screens" (BuildScreen). Screen numbers ("next": 2) count from
// 'base'; 'title' is the default main title. NULL for an unknown screen type (warned).
ComputerScreen *RiWorldBuildScreenJson ( const RiJson &s, int base, const std::string &title, const std::string &source );
// Bot "world template-parity [seeds=N] [kind ...]" (templateparity.cpp).
std::string RiWorldTemplateParity ( const std::string &args );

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
int  RiWorldDataCount ( const char *kind );     // "companies", "servers", "lans", "templates"

#endif

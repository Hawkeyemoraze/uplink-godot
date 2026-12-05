// ReImagined (D2-a): game content loaded from data files at start-up.
//
// Replaces the tables that used to be compiled into game/data/data.cpp:
//
//   data/software/*.json            SOFTWARE_UPGRADES            (software shop, GiveAllSoftware)
//   data/hardware/*.json            HARDWARE_UPGRADES            (hardware shop, gateway stats)
//   data/gatewaylocations/*.json    PHYSICALGATEWAYLOCATIONS     (+ _DEFCON, gateway location picker)
//
// data.h maps the old names onto the functions below, so existing code keeps
// working unchanged. Files are read through redshirt, so the base files next
// to the exe, the .dat archives and every mounted mod all take part. Files
// load in layer order (base game first, then mods in load order), and inside
// a layer in alphabetical order. Later files patch earlier ones: an entry
// with the same name/city replaces fields, adds versions, or removes it
// ("remove": true). A mod can also replace a whole base file by shipping a
// file with the same path. Full format: docs/reimagined/MODDING.md.
//
// Later D2 steps (servers, companies, LANs, missions, security systems) use
// the same pattern: one folder under data/, files merged by key in layer
// order, through RiForEachDataFile.

#ifndef _included_reimagined_gamedata_h
#define _included_reimagined_gamedata_h

#include <string>
#include <vector>

#include "reimagined/data/gametables.h"     // the table accessors

class RiJson;

// Loads all content. Returns false (with a message in 'error') if the base
// game data is missing or unusable; problems in mod files only produce
// warnings and skip the bad entry or file.
bool RiGameDataLoad ( std::string &error );

// Warnings found by the last RiGameDataLoad (also printed when found).
const std::vector<std::string> &RiGameDataWarnings ();


// ---- helpers for content loaders -----------------------------------------

// Calls fn for every *.json file under 'directory' (game-relative, ending in
// '/', e.g. "data/software/"), in layer order then name order. 'layer' is 0
// for the base game and N for mod overlay N; 'source' names the file and the
// mod it came from, for messages. Files that don't parse are reported and
// skipped. Returns the number of files handed to fn.
typedef void (*RiDataFileFn) ( const RiJson &root, const std::string &source, int layer, void *context );
int RiForEachDataFile ( const char *directory, RiDataFileFn fn, void *context );

// Converts UTF-8 text from a data file to the game's 8-bit (Latin-1) text.
// Bytes that are not valid UTF-8 are kept as they are (so Latin-1 files work);
// characters above U+00FF become '?'.
std::string RiUtf8ToLatin1 ( const std::string &utf8 );

#endif

// ReImagined (D2-a): mods/ folder convention and mounting.
//
// Where mods live (all are scanned; a mod found in a later place replaces a
// mod with the same id from an earlier one):
//   1. <exe folder>/mods/                 mods shipped with the game
//   2. <user data folder>/mods/           mods the player installs
//                                         (Windows: %APPDATA%\UplinkReImagined\mods\)
//   3. $UPLINK_MODS_DIR                   optional extra folder (testing, CI)
//
// A mod is either a folder or a .zip file with a mod.json at its top level:
//
//   mods/my-mod/mod.json
//   mods/my-mod/data/software/my-mod.json
//   mods/my-mod/graphics/...            (any game file can be replaced)
//
// mod.json:
//   {
//     "format": 1,
//     "id": "my-mod",                    required; a-z 0-9 . _ -
//     "name": "My Mod",
//     "version": "1.0",
//     "author": "...",
//     "description": "...",
//     "enabled": true,                   default true
//     "priority": 0                      higher loads later and wins conflicts
//   }
//
// Mods load in (priority, id) order. Each one becomes a redshirt overlay, so its
// files shadow the game's own files and the files of earlier mods, and are
// listed by ListDirectory (so data/gateways/*.txt and data/lans/*.txt in a mod
// are picked up by the existing loaders too).
//
// Set UPLINK_NO_MODS=1 to start without any mods.
//
// See docs/reimagined/MODDING.md for the full format.

#ifndef _included_reimagined_modloader_h
#define _included_reimagined_modloader_h

#include <string>
#include <vector>

struct RiModInfo
{
    std::string id;
    std::string name;
    std::string version;
    std::string author;
    std::string description;
    std::string path;          // folder (ending in a separator) or .zip file
    bool        archive;
    bool        enabled;
    int         priority;
    int         layer;         // redshirt overlay layer once mounted, 0 if not mounted
};

// Finds and mounts all enabled mods. Call once, after the base .dat archives
// are loaded and before any game data is read. Returns the number mounted.
int RiModsMountAll ( const char *apppath, const char *userpath );

// Every mod found (enabled or not), in load order.
const std::vector<RiModInfo> &RiModsFound ();

// Number of mods mounted by RiModsMountAll.
int RiModsMountedCount ();

// Checks a mod id: 1 to 64 characters from a-z 0-9 . _ -
bool RiModIdValid ( const std::string &id );

#endif

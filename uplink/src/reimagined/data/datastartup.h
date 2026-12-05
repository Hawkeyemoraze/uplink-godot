// ReImagined (D2-a): start-up entry point for mods and data-driven content.

#ifndef _included_reimagined_datastartup_h
#define _included_reimagined_datastartup_h

// Mounts mods (reimagined/mods/modloader.h) and loads the game data tables
// (reimagined/data/gamedata.h). Call from Load_Data after the .dat archives.
// On failure shows an error (message box on Windows) and returns false.
bool RiLoadModsAndGameData ( const char *apppath, const char *userpath );

#endif

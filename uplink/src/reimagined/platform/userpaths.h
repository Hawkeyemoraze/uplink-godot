// ReImagined: per-user data location (F0-2).
//
// Windows 11 does not let normal users write next to an exe in Program Files,
// so saves, options, debug.log, screenshots and crash reports live in
//   Windows: %APPDATA%\UplinkReImagined\
//   Linux:   $XDG_DATA_HOME/uplink-reimagined/  (default ~/.local/share/uplink-reimagined/)
//
// Overrides, checked first:
//   UPLINK_USER_DIR=<dir>         environment variable (tests, CI, custom setups)
//   a file named "portable.txt"   next to the exe: keep the original <exe dir>/users/
//
// Old data (Windows <exe dir>/users/ and its VirtualStore copy, Linux ~/.uplink/)
// is COPIED into the new folder once. Nothing is ever moved, overwritten or deleted.

#ifndef _included_reimagined_userpaths_h
#define _included_reimagined_userpaths_h

#include <stddef.h>

// Fills 'out' with the user data folder, ending in a path separator.
// Returns false (and leaves 'out' empty) if no usable folder was found; the caller
// then falls back to the original <apppath>users/.
bool RiResolveUserDataDir ( const char *apppath, char *out, size_t outsize );

// Creates 'dir' and any missing parent folders. Returns true if it exists afterwards.
bool RiMakeDirectories ( const char *dir );

// One-time copy of saves and options from the old locations into 'userdir'.
// Safe to call on every start: it does nothing once userdir/migration.txt exists,
// never overwrites a file already in userdir, and never deletes anything.
// Returns the number of files copied (0 if there was nothing to do).
int RiMigrateLegacyUserData ( const char *apppath, const char *userdir );

// Folder for ERRORLOG.TXT / CRASH.DMP. Set by RiSetCrashReportDir at start-up;
// empty string until then (the crash handler then uses the exe folder).
void RiSetCrashReportDir ( const char *dir );
const char *RiGetCrashReportDir ();

#endif

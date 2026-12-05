/*

  ReImagined: save slot and backup files (task A3)

  Pure file logic, no game or UI dependencies (unit tested in tests/reimagined).

  Layout under the user data folder (ends in a path separator):

      <userdir>/<handle>.usr                   the live save, written by App::SaveGame
      <userdir>/slots/<handle>/<name>.usr      named slots (copies of a live save)
      <userdir>/backups/<handle>/auto-<epoch>.usr   rotating automatic backups
      <userdir>/trash/<handle>-<name>-<epoch>.usr   "deleted" slots

  Nothing is ever deleted outright: removing a slot moves it to trash/, and
  restoring a slot or backup first copies the live save into backups/. Only
  the oldest *automatic* backups beyond the keep limit are pruned.

  Slot files are byte-for-byte copies of a live save (already encrypted by
  RsEncryptFile), so restoring one is just a file copy.

  */

#ifndef _included_reimagined_slotfiles_h
#define _included_reimagined_slotfiles_h

#include <string>
#include <vector>
#include <ctime>

struct RiSlotInfo
{
    std::string name;       // slot name, or "auto-<epoch>" for backups
    std::time_t mtime;
    long long   size;
};

enum RiSlotKind { RI_SLOTS_NAMED = 0, RI_SLOTS_BACKUPS = 1 };

#define RI_SLOT_NAME_MAX    24
#define RI_BACKUP_KEEP      8       // automatic backups kept per agent
#define RI_BACKUP_INTERVAL  600     // seconds between automatic backups

// Cleans a user-typed slot name: keeps letters, digits, space, '-' and '_',
// trims, truncates to RI_SLOT_NAME_MAX. Returns false if nothing usable is left.
bool RiSlotSanitizeName ( const char *in, std::string &out );

// True if handle is safe to use as a folder name (no separators, dots, wildcards).
bool RiSlotHandleOk ( const char *handle );

std::string RiSlotDir ( const char *userdir, const char *handle, RiSlotKind kind );

// Newest first. Empty if the folder does not exist.
std::vector<RiSlotInfo> RiSlotList ( const char *userdir, const char *handle, RiSlotKind kind );

bool RiSlotExists ( const char *userdir, const char *handle, RiSlotKind kind, const char *name );

// Copies the live save into a named slot (overwrites a slot of the same name,
// keeping the old copy in trash/). Atomic: written to a temp file then renamed.
bool RiSlotSave ( const char *userdir, const char *handle, const char *name );

// Copies the live save into backups/ unless the newest backup is younger than
// minIntervalSeconds, then prunes to 'keep'. 'now' is injectable for tests.
// Returns true if a backup was made.
bool RiBackupMaybe ( const char *userdir, const char *handle, int minIntervalSeconds, int keep, std::time_t now );

// Replaces the live save with a slot or backup. The previous live save is first
// copied into backups/ (always, ignoring the interval), so a restore can be undone.
bool RiSlotRestore ( const char *userdir, const char *handle, RiSlotKind kind, const char *name );

// Moves a slot to trash/. Never deletes. Returns false if the slot is missing.
bool RiSlotTrash ( const char *userdir, const char *handle, const char *name );

// Hardcore marker for a profile (so the menu knows without loading the save).
void RiHardcoreMarkWrite ( const char *userdir, const char *handle, bool hardcore );
bool RiHardcoreMarkRead  ( const char *userdir, const char *handle );

#endif

/*

  ReImagined: per-profile A3 state (Hardcore mode) + the App::SaveGame / death hooks.

  Hardcore is a property of a profile, chosen when the agent is created (option
  "game_hardcore" on the login screen is latched at the profile's first save)
  and stored in the save's extension chunk ("A3.profile").

  Normal mode: being disavowed / arrested no longer overwrites the live save.
  The last autosave stays on file, so the agent can simply log in again.
  Hardcore mode: the original behaviour, the game-over state is saved and the
  agent is gone (it can still be retired to usersold/, with confirmation).

  */

#ifndef _included_reimagined_profile_h
#define _included_reimagined_profile_h

bool RiProfileIsHardcore ();                    // the running game's profile
void RiProfileSetHardcore ( bool hardcore );

// Hooks used by App (app/app.cpp). userdir ends in a path separator.
void RiSaveGameBefore ( const char *userdir, const char *handle );  // before the live save is overwritten
void RiSaveGameAfter  ( const char *userdir, const char *handle );  // after a successful live save

// True if a game-over should NOT overwrite the live save (normal mode death).
bool RiDeathIsSoft ();
void RiNoteDeath   ( bool soft );               // bump lifetime counters
bool RiLastDeathWasSoft ();                     // for the disavowed screen text

#endif

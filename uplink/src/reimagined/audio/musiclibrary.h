// ReImagined (D4 / A9): music library, custom tracks and music preferences.
//
// The original soundtrack (music.dat, MikMod .uni modules) stays the default
// "main" playlist. On top of it we add the player's own tracks: drop files into
//     <user data folder>/music/        (Windows: %APPDATA%\UplinkReImagined\music\)
// and they join the rotation (ogg, mp3, flac, wav, opus, mod, xm, it, s3m).
//
// Preferences:
//   options file   sound_musicvolume, sound_effectsvolume   0-100 (100 = Dev CD level)
//                  sound_shuffle                            0/1
//   musicprefs.txt <user data folder>/musicprefs.txt, one "off <song>" line per
//                  track the player switched off (own file: no save-format change)

#ifndef _included_reimagined_musiclibrary_h
#define _included_reimagined_musiclibrary_h

#include <stddef.h>

#define RI_MUSIC_PLAYLIST "main"

// Call from Init_Music after the original songs were added to "main".
// Scans the custom folder, loads preferences and applies volumes/shuffle.
void RiMusic_Initialise ();

// Re-reads the custom folder (new/removed files). Keeps per-track on/off choices.
// Returns the number of custom tracks found.
int RiMusic_RescanCustom ();

// Folder the player drops music into (always ends with a separator). Created on demand.
const char *RiMusic_GetCustomDir ();

// Volume sliders, 0-100. Applied immediately and stored in the options.
void RiMusic_SetMusicVolume ( int percent );
void RiMusic_SetEffectsVolume ( int percent );
int  RiMusic_GetMusicVolume ();
int  RiMusic_GetEffectsVolume ();

void RiMusic_SetShuffle ( bool enable );
bool RiMusic_GetShuffle ();

// Switches a track in or out of the rotation (and remembers it).
void RiMusic_SetTrackEnabled ( int index, bool enable );

// Starts the soundtrack if music is enabled and nothing plays yet.
void RiMusic_EnsurePlaying ();

// Pause/resume. Returns the new paused state.
bool RiMusic_TogglePause ();

// Human readable track name ("bluevalley", "My Song") into out.
void RiMusic_DisplayName ( const char *song, char *out, size_t outsize );
bool RiMusic_IsCustom ( const char *song );

// Pure helpers, exposed for tests.
bool RiMusic_IsSupportedExtension ( const char *filename );

#endif

// ReImagined (core API): a small C interface over the whole game, so a host such as the
// Godot front end (godot/) can run it in-process, one frame at a time, and drive it with
// the same bot commands the file-based bot uses (docs/reimagined/GODOT.md).
#pragma once

#if defined(_WIN32)
#  define UC_API extern "C" __declspec(dllexport)
#else
#  define UC_API extern "C" __attribute__((visibility("default")))
#endif

// Starts the game (the process changes into gameDir): options, data archives, a (hidden when UPLINK_HIDDEN_WINDOW is set)
// GL window, the main menu. gameDir is the folder holding the .dat archives.
// Extra arguments are the usual command line (+opt / -opt / --smoketest=...). 1 on success.
UC_API int uc_init ( const char *gameDir, int argc, const char **argv );

// One frame: input, timers, game update, redraw. Safe to call after the game closed.
UC_API void uc_step ( void );

// 1 once the game has quit (Exit, window closed, a smoke mode finished).
UC_API int uc_finished ( void );

// Runs one bot command (docs/reimagined/BOT.md) and returns its reply. The pointer stays
// valid until the next call.
UC_API const char *uc_execute ( const char *line );

// The sim/UI command layer (docs/reimagined/COMMANDS.md). request is one JSON object
// {"cmd":"<name>","args":{...},"id":<optional, echoed>}; the reply is the envelope
// {"ok":true,"cmd":...,"result":{...}} or {"ok":false,"cmd":...,"error":{"code":...,"message":...}}.
// Works before the game runs too (cmd.list, game.state). The pointer stays valid until the next call.
UC_API const char *uc_command ( const char *request );

// Events after cursor 'since' (0 = everything still kept), at most 'max' (<= 0: 256), as
// {"next":<cursor for the next call>,"dropped":<missed>,"events":[{"seq":..,"type":..,"date":..,"data":{..}}]}.
// The pointer stays valid until the next call.
UC_API const char *uc_events ( long long since, int max );

// Frame capture. Off by default; when on, each drawn frame is kept as RGBA, top row first.
UC_API void uc_set_capture ( int on );
UC_API const unsigned char *uc_frame ( int *width, int *height );

// Input in the game's logical pixels. button: 1 left, 2 right, 3 middle (as Godot numbers them);
// state: 1 down, 0 up (gucci's GCI_DOWN / GCI_UP).
UC_API void uc_mouse ( int button, int state, int x, int y );
UC_API void uc_mouse_move ( int x, int y );
UC_API void uc_key ( unsigned char ascii );
UC_API void uc_special_key ( int key );

UC_API void uc_shutdown ( void );

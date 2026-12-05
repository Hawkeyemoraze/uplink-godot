# Audio (D4 modern pipeline + A9 music controls)

**Pipeline.** `lib/soundgarden/soundgarden_sdlmixer.cpp` opens SDL2_mixer at 44.1 kHz
(the Dev CD used 22.05 kHz) with OGG/MP3/FLAC/MOD decoders. The original soundtrack
(`music.dat`, MikMod `.uni`) is still rendered by libmikmod through `Mix_HookMusic`.

**Volumes.** `SgSetMusicGain` / `SgSetSfxGain` take 0-100 where 100 is the exact Dev CD
level. They multiply the old internal levels, so the playlist fade-out still works.
Stored in the options file as `sound_musicvolume`, `sound_effectsvolume` (hidden from the
generic option list) and `sound_shuffle`.

**Playlist manager.** `SgPlaylist_*` additions: per-song enabled flag, shuffle,
previous/next/play-index, pause (`SgPauseMod`). Disabled tracks live in
`<user data>/musicprefs.txt` (`off <song>` lines), not in the save format.

**Custom tracks.** Drop `ogg mp3 flac wav opus mod xm it s3m` files into
`<user data>/music/` (Windows: `%APPDATA%\UplinkReImagined\music\`). They are appended to
the `main` playlist as `custom:<path>` songs; "Rescan" on the screen picks up changes.
A track that fails to load is skipped after a 1 s pause so a bad file cannot spin the CPU.

**UI.** Options > sound icon opens `MusicOptionsInterface`
(`uplink/src/reimagined/audio/`): two volume sliders, music on/off, shuffle,
previous/pause/next, scrollable track list (box = in rotation, name = play now), rescan.
New strings use `UT()` (falls back to plain English until D1-core is merged).

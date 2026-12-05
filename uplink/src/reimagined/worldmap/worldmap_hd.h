/*

  ReImagined (D3): optional hi-res world map textures

  The game ships worldmapsmall.tif / worldmaplarge.tif (and the _defcon pair).
  If a mod (or a loose file under graphics/) provides the same name with "_hd"
  before the extension, e.g. graphics/worldmaplarge_hd.tif, that file is used
  instead. Nothing is shipped here: the user drops their own map into a mod:

      mods/hd-map/mod.json
      mods/hd-map/graphics/worldmaplarge_hd.tif
      mods/hd-map/graphics/worldmapsmall_hd.tif    (optional)

  Server positions are stored as logical map coordinates, so any pixel size
  works and old saves stay valid. Without the file, the original map is used.

  */

#ifndef _included_reimagined_worldmap_hd_h
#define _included_reimagined_worldmap_hd_h

// Maps "worldmaplarge.tif" to "worldmaplarge_hd.tif" (into out) when a mod or
// loose file provides it, and returns true. Otherwise copies the original name
// into out and returns false. The returned name has no "graphics/" prefix.
bool RiMapTextureName ( const char *standard, char *out, int outsize );

// Pure helper (unit testable): inserts "_hd" before the last '.' of name.
bool RiMapHdName ( const char *name, char *out, int outsize );

#endif

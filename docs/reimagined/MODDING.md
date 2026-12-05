# Modding Uplink ReImagined

Status: **D2-a**. Mods can replace any game file (graphics, sounds, music, fonts,
text data) and add or change **software**, **hardware** and **gateway locations**
through JSON data files. They can also add gateway models and LAN layouts, because
the existing loaders for `data/gateways/*.txt` and `data/lans/*.txt` now see mod files.
Later steps add servers, companies and LANs (D2-b), missions (D2-c) and security
systems, all in the same format.

## Where mods go

| Folder | Who it is for |
|---|---|
| `%APPDATA%\UplinkReImagined\mods\` (Windows)<br>`~/.local/share/uplink-reimagined/mods/` (Linux) | **Players.** The game creates this folder on first start. |
| `<game folder>\mods\` | Mods bundled with an installation. Loaded for everyone. |
| the folder named by `UPLINK_MODS_DIR` | Testing and CI. |

If two places hold a mod with the same `id`, the later row wins, so a player can
override a bundled mod. To start without any mods, set the environment variable
`UPLINK_NO_MODS=1`.

A mod is **a folder or a `.zip` file** with `mod.json` at its top level:

```
mods/
  my-mod/
    mod.json
    data/software/my-mod.json
    data/hardware/my-mod.json
    data/gatewaylocations/my-mod.json
    graphics/...            (replace any game file by using its path)
  another-mod.zip           (same layout inside; Deflate or Store compression)
```

Mod files shadow the game's own files by path, and later mods shadow earlier
ones. That works for every file the game opens through its archive layer
(images, sounds, music, fonts, `data/*.txt`).

## mod.json

```json
{
    "format": 1,
    "id": "my-mod",
    "name": "My Mod",
    "version": "1.0",
    "author": "you",
    "description": "What it does.",
    "enabled": true,
    "priority": 0
}
```

| Field | Meaning |
|---|---|
| `id` | Required. 1 to 64 characters from `a-z 0-9 . _ -`. |
| `enabled` | `false` keeps the mod installed but not loaded. |
| `priority` | Load order. Higher numbers load later and win conflicts. Ties load in `id` order. |
| `format` | Manifest format, currently 1. |

## Data files

All data files are JSON. Two additions make hand-editing easier: `//` and
`/* */` comments, and a trailing comma before `]` or `}`. Text is UTF-8. It is
converted to the game's 8-bit Latin-1 text, so characters outside Latin-1 show as
`?` until the localization text path lands. Long text such as a description can
be a single string with `\n` or an **array of lines**.

Each kind of content has a folder under `data/`. The game reads every `*.json` in
that folder: first the base game's files, then each mod's in load order, and
inside one source in alphabetical order. Later files **patch** earlier ones:

* An entry with a new name is **added**. New items go at the end of the shop
  list, or right after another item with `"after": "Other_Name"`.
* An entry with an existing name **changes only the fields it gives**.
* `"remove": true` **removes** the entry (or a single version of it).
* `"replace": true` on an item drops its existing versions before applying yours.
* A file with the same path as a base file (for example
  `data/software/base.json`) **replaces that whole file**. Use this only for
  total conversions; patching keeps your mod compatible with other mods.

Errors in mod files never stop the game. A file that does not parse is skipped,
and a bad entry is skipped. Each problem is written to `debug.log` with the file,
the mod and the line, starting with `DATA :` or `MODS :`.

To see the final merged tables, start the game with
`UPLINK_DUMP_GAMEDATA=<file>`. It writes one line per row.

### Software: `data/software/*.json`

```json
{
    "format": 1,
    "software": [
        {
            "name": "Decrypter",
            "type": "cracker",
            "versions": [
                { "version": 1, "cost": 800, "size": 2,
                  "description": [ "DECRYPTER V1.0", "TYPE: software.Cracker", "", "Decrypts ..." ] }
            ]
        }
    ]
}
```

| Field | Meaning |
|---|---|
| `name` | Key. The task manager starts programs by this name, so a **new** program only does something when code registers a tool under that name (F0-3 tool registry). Changing costs, sizes, descriptions and versions of existing programs works with data alone. Max 63 characters. |
| `type` | `fileutil`, `hwdriver`, `security`, `cracker`, `bypasser`, `lantool`, `hudupgrade`, `other`, `none` (or the number). Required for new items. |
| `versions[]` | `version` (number), `cost`, `size` (memory, Gq), `description`. A new version needs `cost` and `description`. Versions are kept sorted by number. |

An item without `versions` may give `version`/`cost`/`size`/`description`
directly. That is one version.

### Hardware: `data/hardware/*.json`

```json
{
    "format": 1,
    "hardware": [
        { "name": "CPU ( 175 Ghz )", "type": "cpu", "value": 175, "cost": 10000, "size": 0,
          "after": "CPU ( 150 Ghz )", "description": [ "CPU ( 175 Ghz )", "", "..." ] }
    ]
}
```

| Field | Meaning |
|---|---|
| `type` | `cpu`, `modem`, `memory`, `security`, `cooling`, `power` (or the number). |
| `value` | CPU speed (Ghz), modem speed (Gq/s), memory size (Gq). The gateway uses it directly, so new CPUs, modems and memory work without code. |

Hardware may also use `versions` like software. In that case `value` plays the part of `version`.

### Gateway locations: `data/gatewaylocations/*.json`

The cities offered when the player picks where their gateway is.

```json
{
    "format": 1,
    "locations": [
        { "city": "Berlin", "country": "Germany", "x": 302, "y": 66, "defcon_x": 318, "defcon_y": 70 }
    ]
}
```

`x`/`y` are coordinates on the standard world map. `defcon_x`/`defcon_y` are
coordinates on the alternative (DEFCON-style) map. If they are left out, the
standard coordinates are used. Entries are matched by `city`.

### Gateway models and LANs (existing text formats)

`data/gateways/<name>.txt` adds a gateway model. It needs the pictures
`gateway/<name>.tif` and `gateway/<name>_t.tif` in the same mod.
`data/lans/<name>.txt` adds a LAN layout. Both use the original Uplink text
formats.

### Security systems: `data/security/*.json`

Non-password puzzles (VDPIN lattice, progression lock) and where they appear.
Full format: [SECURITY_V2.md](SECURITY_V2.md).

## Saves

* The **software shop** is rebuilt from the data every time a save loads, so
  software changes reach existing agents.
* The **hardware shop** is copied into a profile when it is created, so new or
  changed hardware items show up for **new agents**. Hardware stats (CPU speed
  and so on) are looked up by name while playing.
* **Gateway locations** are only used when the player picks a location.
* Programs and hardware the player already owns stay in the save. If a mod that
  added them is removed, they keep working only as far as the game still knows
  their name.

## The example mod

`mods-examples/reimagined-example/` (next to the game exe; in the repo under
`uplink/content/`) adds a CPU, makes Defrag cheaper and adds Berlin as a gateway
location. To try it, copy the folder into your user mods folder (or zip it), then
create a new agent.

## For developers: adding a new content type (D2-b, D2-c, ...)

1. Pick a folder, for example `data/companies/`, and write the base file
   `uplink/content/data/companies/base.json`. Generate it from the old tables, as
   was done for software (see the D2-a PR) so behaviour does not change.
2. Load it with `RiForEachDataFile ( "data/companies/", fn, context )`
   (`reimagined/data/gamedata.h`). It gives you parsed JSON in the right order
   and reports parse errors. Apply the same rules: a key per entry, then add,
   patch, `remove`, `replace`.
3. Skip and warn on bad entries. Never assert on mod data.
4. Document the format in this file.

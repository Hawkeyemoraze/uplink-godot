# Modding Uplink ReImagined

> **TL;DR** Mods are folders under `mods/` with a `mod.json`; they can replace any game file and add software, hardware, gateways, companies, servers, LANs, missions and security via JSON in `data/`. Start with *Where mods go* and *mod.json*, then only the data type you need. *The example mod* is the quickest template. Developers adding a content type: *For developers*.

Contents: [Where mods go](#where-mods-go) · [mod.json](#modjson) · [Data files](#data-files) · [World content (D2-b)](#world-content-d2-b) · [Missions (D2-c)](#missions-d2-c) · [Saves](#saves) · [The example mod](#the-example-mod) · [For developers: adding a new content type (D2-c, ...)](#for-developers-adding-a-new-content-type-d2-c-) · [Hi-res world map (D3)](#hi-res-world-map-d3) · [World map controls (A12)](#world-map-controls-a12)

Status: **D2-b**. Mods can replace any game file (graphics, sounds, music, fonts,
text data) and add or change **software**, **hardware** and **gateway locations**
through JSON data files (D2-a). They can also define **companies**, **servers**,
**LANs**, **records for every person** in the world and the size of a new world
(D2-b). Gateway models and LAN layouts in the original text formats
(`data/gateways/*.txt`, `data/lans/*.txt`) also work from mods. Later steps add
missions (D2-c) and security systems in the same format.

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
        { "name": "Kestrel K7 2790 Grey", "type": "cpu", "value": 233, "cost": 12500, "size": 0,
          "after": "Kestrel K7 2750",
          "spec": { "socket": "KS4", "cores": 8, "threads": 16, "ghz": 4.6, "ipc": 1.15 },
          "description": [ "Kestrel K7 2790 Grey", "", "..." ] }
    ]
}
```

| Field | Meaning |
|---|---|
| `type` | `cpu`, `gpu`, `ram`, `modem`, `memory`, `security`, `cooling`, `power`, `taskmgr` (or the number). `taskmgr` rows are Task Manager Scheduler tiers, `value` = tier (see TASKMANAGER.md). |
| `value` | CPU rating, GPU cracking power, GB of one RAM stick, modem speed (Gq/s), memory size (Gq), watts a `cooling` row removes or a `power` row delivers. |
| `spec` | CPUs: `socket`, `cores`, `threads`, `ghz`, `ipc`. RAM: `gen` (3, 4, 5) and `mts`. GPUs: `vram`. CPUs and GPUs: `watts` (draw at full load). Cooling: `upkeep` (credits a day). A CPU without a `spec` fits every gateway and counts as four cores. Rules, tool classes and gateway platforms are in `data/hwmodel/*.json`. See HARDWARE.md. |
| `legacy` | `true` hides the row from the shop; an installed one is replaced with the closest modern CPU. Used for the original `CPU ( n Ghz )` rows so old saves load. |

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

## World content (D2-b)

These four folders only take part when a **new game** is created (a new agent).
Existing saves never change. Entries are keyed by `id` (companies by `name`) and
merge like the tables above: a later file with the same key replaces the fields
it gives (a whole field at a time: giving `screens` replaces all screens),
`"remove": true` deletes the entry, and `"enabled": false` keeps it but skips it.

Text fields accept a string or an array of lines. Most numbers can also be
`[min, max]` for a random number in that range.

### World settings: `data/world/*.json`

```json
{ "format": 1, "world": { "random_companies": 30, "random_banks": 7, "people": 50, "agents": 30, "missions": 20 } }
```

How many random companies, banks, people, agents and starting missions a new
world gets. Values merge key by key, so a mod can change just one.
`people` is at least 10 and `random_companies` at least 1.

### Companies: `data/companies/*.json`

```json
{
    "format": 1,
    "companies": [
        { "name": "Halcyon Archives", "type": "commercial", "size": 12, "growth": 5, "alignment": 10,
          "mission_target": true,
          "servers": [ "publicaccess", "internal", { "template": "terminal", "count": 2 }, { "template": "lan", "difficulty": 2 } ] }
    ]
}
```

| Field | Meaning |
|---|---|
| `name` | Key, and the company name in the game (max 63 characters). A name that already exists is skipped. |
| `type` | `commercial` (default), `industrial`, `financial`, `academic`, `government`, `unknown`. |
| `size`, `growth`, `alignment` | As for random companies. Left out: random like a random company. |
| `servers` | Left out: the vanilla set (public access server, internal services machine, central mainframe, LAN, access terminals, contact address). Given: only these templates: `publicaccess`, `internal`, `mainframe`, `bank`, `terminal`, `lan` (with optional `difficulty` 0 to 4, or `"by_size"`: 4 above size 40, else size / 10, as the vanilla companies), or the id of any other server template (`fileserver`, or a mod's own, see *Server templates*), each a string or `{ "template": ..., "count": N }`. An object may also change what it built: `"targetable": false`, `"add_systems": [{ "screen": 0, "name": ..., "page": 7 }]` (entries of the high-security screen at that index), `"add_screens": [{ "index": 7, "type": "cypher", ... }]` (screens as in *Servers*, at a free index). `{ "staff": "random" }` in the list picks the CEO and then the administrator from the generated people at that point (`"targetable": false` hides both from missions). Add fixed servers with `data/servers/`. |
| `exact_rand` | `true`: no random `size`, `growth` or `alignment` is drawn when the entry gives them. Without it three random numbers are drawn and thrown away, as in every world made so far (the story companies set it, so a world is the same as from their C++). |
| `mission_target` | `false` keeps random missions away from the company, like Government and Uplink. |
| `industry` | Id from `data/industries/*.json` (below). Optional. Drives the company's contracts, news and market sector. |

The company gets a CEO and an administrator from the generated people, like
every other company.

### Industries: `data/industries/*.json`

The game's companies are parodies of well-known real ones (Novidia Graphics, Fizzer
Pharmaceuticals, Bitumen Petroleum, ...). Names are altered and all text is satire; none of
it is a claim about a real company. A company's `industry` decides what it does in the game.

```json
{ "format": 1, "industries": [
    { "id": "chips", "name": "Semiconductors", "sector": "technology",
      "bias":   { "stealfile": 2.5, "changedata": 0.6 },
      "assets": [ { "file": "GPU_DieLayouts", "text": "unreleased graphics chip die layouts" } ],
      "client": [ "Our rival has been bragging about their new chip again." ],
      "about":  "Designs very small, very hot things.",
      "news":   [ { "headline": "{company} chip runs hot", "body": "..." } ] } ] }
```

| Field | Meaning |
|---|---|
| `sector` | Market sector the company trades in: technology, finance, biotech, industrial, defence, media, energy, consumer. |
| `bias` | Weight multiplier per contract id (`data/missions/*.json`) when a company of this industry is the **employer**: a chipmaker posts more `stealfile`, a bank more `changeaccount`. Missing = 1. |
| `assets` | What the company's servers hold that rivals want. A steal/destroy contract against it is titled "Steal <text> from <company>" and the file gets the themed name. |
| `client` | Lines in the employer's voice added to its contracts. |
| `news` | Satirical news items; `{company}` and `{industry}` are filled in. |
| `scandals` | Multi-day stories about the company's (generated, fictional) chief executive: `[{ "shock": 0.5, "stages": [{ "headline", "body" }, ...] }]`. One stage every 2 to 5 days; early stages knock the share price, the last one recovers a little. Tokens: `{company}`, `{ceo}`, `{industry}`. |
| `aftermath` | Stories posted a day or two after the player completes a contract against the company, keyed by contract kind (`stealfile`, `destroyfile`, `changedata`, `finddata`, `removecomputer`, `changeaccount`, `frameuser`, `default`). `{asset}` is what was taken. |

A top-level `"common": { "scandals": [...], "aftermath": {...} }` holds stories any company can get.
About every third game day one company makes everyday satire, and about every eight days a scandal starts (two at most at once).
Stories still waiting are saved in the `IND.news` extension block.

Text is translatable: keys are `industry.<id>.client.<n>`, `.asset.<n>`, `.news.headline.<n>`, `.news.body.<n>`, `.name.0`, `.about.0`.
Nothing is saved: a company's industry is looked up by name in the data, so old saves work.
Code: `uplink/src/reimagined/industry/`. Other features ask `RiIndustryOf ( company )` / `RiIndustrySectorOf ( company )`.

### Servers: `data/servers/*.json`

A fixed server, built from screens. Servers are created after the vanilla fixed
servers and after the data companies, so `company` can name either.

```json
{
    "format": 1,
    "servers": [
        {
            "id": "halcyon-vault",
            "name": "Halcyon Archives Vault",
            "company": "Halcyon Archives",
            "x": 300, "y": 120,
            "trace_speed": 30,
            "trace_action": [ "disconnect", "warningmail" ],
            "security": [ { "type": "monitor", "level": 1 } ],
            "player_link": true,
            "accounts": [ { "name": "admin", "password": "complex", "security": 1 } ],
            "screens": [
                { "id": "welcome", "type": "message", "text": "Authorised staff only.", "button": "Log in", "next": "login" },
                { "id": "login", "type": "userid", "difficulty": 60, "next": "menu" },
                { "id": "menu", "type": "menu", "subtitle": "Main Menu", "options": [
                    { "caption": "File Server", "next": "files" },
                    { "caption": "View Logs", "next": "logs", "security": 1 } ] },
                { "id": "files", "type": "files", "next": "menu" },
                { "id": "logs",  "type": "logs",  "next": "menu" }
            ],
            "random_files": [ 3, 6 ]
        }
    ]
}
```

| Field | Meaning |
|---|---|
| `id` | Key. |
| `name` | The computer's name (unique, max 63 characters). Missions and other code find servers by name. |
| `company` | Owner; must exist. Default `Government`. |
| `ip` | Fixed IP. Left out (or already taken): random. |
| `location` | `"generated"`: address and position from `WorldGenerator::GenerateLocation` (position first; the address may repeat one already used), as the story's Andromeda server. Leave it out otherwise. |
| `x`, `y` | Position on the standard world map (594 x 315). Left out: random, on land. |
| `listed` | Shown in the InterNIC listing. Default `true`. |
| `title` | Default main title of every screen. Default: `name`. |
| `type` | `unknown` (default), `publicaccess`, `internal`, `mainframe`, `bank`, `personal`, `voicephone`, `lan`. Missions pick targets by type, so leave fixed servers at `unknown` unless they should be mission targets. |
| `trace_speed` | Seconds for a full trace; -1 never traces. Default 15. |
| `trace_action` | Any of `disconnect`, `warningmail`, `fine`, `legal`, `tactical`, `covert`. Default `disconnect`. |
| `targetable` | Can random events and missions pick it. Default `false`. |
| `externally_open` | Default `true`. |
| `security` | `[{ "type": "proxy" \| "firewall" \| "encryption" \| "monitor", "level": 1-5 }]`. |
| `player_link` | The new agent starts with a link to it. |
| `accounts` | `[{ "name", "password", "security", "fields" }]`. `password`: `random` (dictionary word, default), `complex` (needs the Password Breaker), `@name` (same as an earlier account) or the literal password. `security` 1 is admin; lower is more access. `fields`: extra record fields. |
| `screens` | See below. Screen *N* of the array is screen index *N*. |
| `records` | Fixed records: `[{ "Name": "...", "Field": "value", ... }]` (values may be generated, see below). |
| `files`, `random_files`, `databank_size` | `files`: `[{ "title", "size", "type": "data" \| "program", "encrypted", "compressed", "count" }]`; a file without `title` gets a random company file name. `random_files`: number of random files like a LAN has. The databank grows to fit. |
| `random_logs` | Number of old "Accessed File" logs from random IPs. |
| `person_records` | A record for people in the world, see below. |
| `computer_records` | A record for computers in the world, see below. |

#### Screens

Every screen has `type`, and may have `id` (used by `next` and the other page
fields; a number also works and means a screen index), `title` and `subtitle`.

| `type` | Fields |
|---|---|
| `message` | `text`, `button`, `next`, `mail_to_me` |
| `password` | `password` (as for accounts; `@admin` uses the admin account's), `difficulty`, `next` |
| `userid` | `difficulty`, `next` |
| `cypher` | `difficulty`, `next` |
| `highsecurity` | `systems: [{ "name", "page" }]`, `next` |
| `menu` | `options: [{ "caption", "tooltip", "next", "security" }]` (`security` default 10: anyone logged in) |
| `dialog` | `widgets: [{ "name", "type", "x", "y", "width", "height", "caption", "tooltip", "next", "script", "data1", "data2", "string1", "string2" }]`, `return_key`, `escape_key`. Widget types: `basic`, `caption`, `textbox`, `passwordbox`, `nextpage`, `image`, `imagebutton`, `scriptbutton`, `fieldvalue`. |
| `logs` | `target`: `access` (default) or `account` (bank), `next` |
| `links` | `links`: `local` (default), `all`, `player`; `next` |
| `bbs` | `next`, `contact` |
| `shares` | `shares`: `all` or `user`; `next`, `view` |
| `files`, `records`, `security`, `console`, `news`, `companyinfo`, `contact`, `swsales`, `hwsales`, `rankings`, `accounts`, `loans`, `voiceanalysis`, `voicephone`, `faith`, `nearestgateway`, `changegateway`, `codecard`, `radiotransmitter`, `sharesview`, `criminal`, `socialsecurity`, `academic` | `next`. These are the game's own screens; some only make sense on the server they were made for. |
| `generic` | `screen_type` (number) for screen types added by code (see `reimagined/core/ids.h`), `next` |

`difficulty` is the hacking difficulty (password breaker time); it varies by
15% like vanilla unless `"vary": false`. Vanilla values: internal services 45,
mainframe 80, Global Criminal Database 180.

#### Records for every person: `person_records`

```json
"person_records": {
    "who": "people",
    "chance": 40,
    "sort_by": "Name",
    "fields": {
        "Born": "{dob}",
        "Family seat": [ "Old Rectory", "Mill House", { "text": "Harbour Cottage", "weight": 3 } ],
        "Papers held": { "some_of": [ "Letters", "Deeds", "Diaries" ], "min": 1, "max": 2, "separator": ", " },
        "Notes": { "chance": 10, "value": "Owes {person} a favour", "else": "None" }
    },
    "player_fields": { "Born": "24 - 3 - 1989" }
}
```

Every person the world generates (at the start and later) gets one record on
this server. (The records screen lists a record's fields in alphabetical order,
whatever their order in the file.) `who`: `everyone`
(default), `people` (not Uplink agents) or `agents`. `chance`: percent of them
(default 100). The player always gets one unless `"player": false`, made from
`player_fields` if given.

#### Records for every computer: `computer_records`

```json
"computer_records": {
    "types": [ "publicaccess", "internal", "mainframe", "bank", "lan", "unknown" ],
    "listed_only": true,
    "chance": 100,
    "name": "{host}",
    "fields": { "Address": "{computerip}", "System": "{computer}", "Owner": "{owner}" }
}
```

When the new world is complete, every computer that matches gets one record
(the DNS root servers use this). `types` default: everything except personal
computers and phones (`unknown` covers access terminals and fixed servers).
`listed_only`: only computers shown in the InterNIC listing. `name` (default
`{host}`) is the record's Name. The player's own gateway is never included,
and computers created later in the game are not added.

Extra tokens here: `{computer}` (name), `{computerip}`, `{owner}` (its
company) and `{host}`, a stable host name: `www.`, `internal.`, `mainframe.`,
`bank.` or `lan.` + company + `.net`; `<name>.<company>.net` for other
company systems; `<name>.gov` for Government systems.

#### Generated values

Wherever a record value, file title or account field is expected:

| Form | Result |
|---|---|
| `"text with {tokens}"` | The text. Tokens: `{name}`, `{age}`, `{birthyear}`, `{dob}` (one random date per record), `{phone}`, `{ip}` (the person's), `{person}` (another random person), `{company}` (a random company), `{random:MIN:MAX}`, `{lb}` / `{rb}` for literal braces. |
| `[ a, b, ... ]` | One of them at random. An entry `{ "text": ..., "weight": N }` is N times as likely. |
| `{ "one_of": [ ... ] }` | Same as an array. |
| `{ "some_of": [ ... ], "min", "max", "separator", "none" }` | Several different entries (default separator: new line); `none` when none are picked. |
| `{ "chance": P, "value": a, "else": b }` | `a` with P percent, otherwise `b`. |
| `{ "number": [min, max] }` | A random number. |
| `{ "join": [ a, b ], "separator": "" }` | All of them, joined. |
| `{ "player": a, "other": b }` | `a` for the player's record, `b` for everyone else. |

### LANs: `data/lans/*.json`

```json
{
    "format": 1,
    "lans": [
        { "id": "halcyon-random-lan", "company": "Halcyon Archives", "difficulty": 1 },
        {
            "id": "halcyon-basement",
            "name": "Halcyon Basement Network",
            "company": "Halcyon Archives",
            "systems": [
                { "id": "router", "type": "router",     "x": 20,  "y": 150, "security": 1 },
                { "id": "hub",    "type": "hub",        "x": 140, "y": 150, "security": 1 },
                { "id": "main",   "type": "mainserver", "x": 260, "y": 200, "security": 2, "hide": "The key is 7731" }
            ],
            "links": [
                { "from": "router", "to": "hub", "from_x": 1.0, "from_y": 0.5, "to_x": 0.0, "to_y": 0.5 },
                { "from": "hub",    "to": "main", "from_x": 1.0, "from_y": 0.5, "to_x": 0.0, "to_y": 0.5 }
            ]
        }
    ]
}
```

Without `systems`, the LAN is a random cluster like every company's, with
`difficulty` 0 to 4 (random if left out); its shape comes from `data/lantemplates/` (*Random LANs* below). With `systems`, it is that layout
(the same building blocks as the `.txt` LAN files):

| Field | Meaning |
|---|---|
| `company` | Owner. If it does not exist, a commercial company with the vanilla server set is created. |
| `name`, `ip`, `x`, `y`, `listed` (default `false`), `trace_speed` (default 5), `trace_action` (default disconnect + legal), `security` (default proxy 5 + monitor 5), `accounts`, `files`, `random_files` (default about 10), `random_logs` | As for servers. |
| `systems[]` | `type`: `router` (put it first: it is the way in), `hub`, `terminal`, `mainserver`, `authentication`, `lock`, `isolationbridge`, `sessionkeyserver`, `radiotransmitter`, `radioreceiver`, `faxprinter`, `modem` (`phone`), `logserver`. `id`, `x`, `y`, `security`, `data` (up to three numbers, the `.txt` format's data1-3), `subnets` (ids of systems this one may reach), `hide` (text hidden in the system for the player to find). |
| `links[]` | `from`, `to` (system ids or indices), `from_x`/`from_y`/`to_x`/`to_y` (where on each box the line attaches, 0 to 1), `security`. |

### Checking a world

`UPLINK_DUMP_WORLD=<file>` writes one line per data company, server and LAN
when a new world is generated: whether it was created, its IP and how many
screens, records, files and logs it got. Problems are in `debug.log`, starting
with `DATA :`.

### Base game servers (B1)

The base game's own new servers are data too, one file per feature in
`uplink/content/data/servers/` and `data/companies/`. A mod can patch them by
`id` (for example make one easier) or remove them with `"remove": true`.

| File | Adds |
|---|---|
| `law-enforcement.json` | International Bureau of Investigation (government agency, not a mission target) and the **IBI Case Files Database**: high-security login (user ID + elliptic-curve cypher, difficulty 260), proxy/firewall/monitor 3, 8 s trace with legal action. A case file on every person and agent (status, case officer, associates, surveillance), an evidence file store. |
| `dns.json` | Global Name Registry (government, not a mission target) and two **DNS root servers** holding a host record (host name, address, system, owner) for computers in the world. **Root A**: public systems only, operator password (difficulty 90). **Root B**: user ID login (difficulty 200), proxy/firewall/monitor, 12 s trace, and it also knows unlisted systems such as LANs. |
| `telecom.json` | **Meridian Telecom**, a phone company with the normal company servers (it can be a mission target) and two special systems. **Subscriber Database**: user ID login (difficulty 100), a subscriber record for every person (phone number, address, plan, account status, handset), billing files. **Call Records**: high-security gate (user ID + cypher, difficulty 180), 10 s trace with legal action, call detail records per person (recent calls to other real people, last cell location and time, intercept warrant). C3 device tracking builds on these. |
| `secret.json` | **B7 hidden systems**, none listed in the InterNIC and none a starting link: **Night Owl Exchange** (214.171.9.4, an open hobby board; its posts give the Halcyon address and the operator password as a riddle, and it mails the player an odd welcome note), **HALCYON-7 Simulation Cluster** (17.88.141.7, operator word `lantern-nine`, proxy/firewall/monitor, scenario runs, operator notes, archive) and **Perihelion Cold Store** (93.5.220.18, admin only, sealed files). Clues: DNS Root Server B lists them (Root A does not), and Meridian Call Records has an "Unregistered line 0411" that names the Night Owl data line. Original content. |
| `easter.json` | **B7-2 easter eggs**, also unlisted (Root B knows them), also not mission targets: **Kettle and Cable Terminal Room** (206.58.3.19, a cafe pinboard that hints at the other two and at the back market's mailed address; the Night Owl board points at it), **Mabel, the Polite Program** (203.77.12.6, a chat program with riddling small talk, never traces) and **Pixel Palace Back Office** (190.12.88.5, manager code `uuddlrlrba`, high scores, "Cabinet 13"). Original content. |

**Adding your own hidden server (the B7 pattern).** Give the server `"listed": false` and no `player_link`; DNS Root Server B then records it automatically (Root A does not). Pick a fixed `ip`, then lay the trail with plain data: a record or board post on another server that names the address, and, if you want a puzzle, an operator word hidden as a riddle (`"password": "<word>"` on an account and a `password` screen using `@account`). Put the owning company in a `companies/*.json` row with `"mission_target": false`. `servers/easter.json` is a small worked example.
| `medical.json` | The **Central Medical Database** (content cut from the original game; its generator was never called), rebuilt as data at its original IP 432.543.12.544. User ID login (difficulty 120), proxy and monitor 1, 25 s trace with a fine. A medical record for every person: date of birth, blood type, allergies, history, prescriptions, physician. New agents start with a link to it. |


### Vanilla servers in data (phase 2)

The original game's hand-made companies and servers are moving out of `WorldGenerator` into
`data/companies/vanilla.json` and `data/servers/vanilla.json`, one group per PR. An entry with
`"vanilla": true` is built at the exact place in `WorldGenerator::GenerateSpecifics` where its C++
function used to run (so later code that looks it up still finds it), never in the normal loop.
If a mod removes or disables any entry of a group, that whole group falls back to the C++ function.

| Group (company) | Server ids | Moved in |
|---|---|---|
| Protovision | `vanilla-protovision` | phase 2 step 1 |
| OCP | `vanilla-ocp` | phase 2 step 1 |
| Steve Jackson Games | `vanilla-sjgames` | phase 2 step 1 |
| Introversion Software | `vanilla-introversion` | phase 2 step 1 |
| (Government) | `vanilla-criminal`, `vanilla-socialsecurity`, `vanilla-academic` | phase 2 step 2 |
| (Government) | `vanilla-internic`, `vanilla-stockmarket` | phase 2 step 3 |
| (Uplink) | `vanilla-uplink-publicaccess`, `vanilla-uplink-internal`, `vanilla-uplink-test`, `vanilla-uplink-credits` (one group) | phase 2 step 4 |
| ARC | (company only; `PlotGenerator::Initialise_ARC`) | phase 2, story companies |
| (ARC) | `vanilla-andromeda` (`Initialise_Andromeda`) | phase 2, story companies |
| Arunmor | (company only; `Initialise_ARUNMOR`) | phase 2, story companies |
| Darwin Research Associates | (company only; `Initialise_DARWIN`) | phase 2, story companies |
| Government | (company only; `GenerateCompanyGovernment`, `exact_rand`) | phase 2, last step |
| (Player) | `vanilla-localmachine` (`GenerateLocalMachine`, the gateway's own screens 0 to 10, none at 4) | phase 2, last step |

Fields added for this: on a company, `boss` and `"contact": false` (no `internal@<name>.net` on its
public access server); on a server, `"contact": true` (put that address on this server); screen
types `protovision` and `nuclearwar`; a menu option with `"testgame": true` only exists in TESTGAME
builds (the vanilla debug options); a screen `{ "type": "none" }` leaves its index empty (the vanilla
stock market has no screen 6); a dialog widget's `"string1": ""` is kept as an empty string, while a
missing one is none; a widget's `x_from_right` / `y_from_bottom` place it from the screen edge (screen
size from the options when the world is made), and `script_testgame` replaces `script` in TESTGAME builds;
a file's `version` (default 1.0) and `software_type` (number, default 0) are as vanilla's `Data::SetDetails`.

**Story companies.** `data/companies/vanilla-story.json` and `data/servers/vanilla-story.json` hold the
companies and the server the plot needs from the start. `PlotGenerator::Initialise` builds each group
through `RiWorldBuildVanilla` where it called `Initialise_ARC`, `_Andromeda`, `_ARUNMOR` and `_DARWIN`
(after the world, before scene 1.1), and falls back to that function like any group. Both files are
written from `plotgenerator.cpp` by `tools/dev/extract-story-companies.py` (`--write`; `--check` runs in
vanilla-parity): never edit them by hand, patch entries from a mod instead. The companies use templates
(`publicaccess`, `internal`, `mainframe`, `lan` by size, `terminal`), the cypher screen on the central
mainframe (`add_systems`, `add_screens`), a `staff` step and `exact_rand`; they draw exactly the random
numbers the C++ did, so a world is the same either way and the plot finds the same names
(`ARC Central Mainframe`, `Andromeda Access Terminal`, `internal@ARC.net`, ...). A mod that changes the
order or the number of random draws (a different size, another server) changes the rest of the world,
which is fine for new profiles.

The local machine keeps vanilla's screen numbers (the game jumps to them by index: 1 and 2 when a
connection ends, 3 and 5 to 7 at log-in, 8 to 10 for errors and a new gateway), so a mod may change its
texts but not move or remove screens. A screen's `"title": null` keeps the screen's own default title
(vanilla sets none on two of its dialogs); screen type `disconnected` is the "connection terminated" screen.
`GenerateGlobalIntelligenceAgency` builds nothing in vanilla and `GenerateCentralMedicalDatabase` is never
called, so neither has data.

Still in C++ on purpose: the Uplink company object with
its software and hardware sales (already from `data/software` and `data/hardware`) and the Uplink bank.
The per-company template servers (`GeneratePublicAccessServer` and friends) are data too, see
*Server templates* below. A group with no company (the Government databases) is reported by
its first server id.

**Checking a move.** `tools/ci/vanilla-parity.sh` (CI, Linux job) makes three worlds with the groups
from data and three with `RI_VANILLA_FROM_CODE=1` (the C++ functions), describes every hand-made
company with the bot command `world describe-fixed`, and fails on any line that differs. Lines that
change from seed to seed (passwords, positions, random LANs) are skipped. `world vanilla` tells
which groups the last world built from data; the script also fails if a group silently fell back
to code. Bot commands: `world describe <computer>`, `world describe-company <name>`,
`world describe-fixed`, `world vanilla`, `world vanilla-snapshot` (`BOT.md`).

The story groups are checked exactly: three more pairs of worlds where only they come from data
(`RI_VANILLA_ONLY=<group>,...`; the other groups still draw other random numbers than their C++, so
the rest of a data world differs) against all from code, with `RI_VANILLA_PROBE=1`: each group starts
from a fixed `srand` and `world vanilla` adds `rand_after[<group>]=N`, the next `rand ()` after it.
`world vanilla-snapshot` is every company, computer and person right after the story companies,
before the game runs. Per seed, the snapshots and the `rand_after` lines must be the same.

### Server templates (phase 2): `data/servertemplates/*.json`

The random servers the world makes for every company and person: one entry per template `id`,
built wherever the game calls the matching `WorldGenerator` function (every random company, the
plot, missions, scripts, data companies' `servers` lists).

| `id` | C++ function | Who gets one |
|---|---|---|
| `publicaccess` | `GeneratePublicAccessServer` | every company |
| `terminal` | `GenerateComputer` (access terminal) | companies, one per 20 size |
| `internal` | `GenerateInternalServicesMachine` | every company |
| `mainframe` | `GenerateCentralMainframe` | every company |
| `bank` | `GeneratePublicBankServer` | banks |
| `fileserver` | `GenerateEmptyFileServer` | employers of steal-file missions (reused if it exists) |
| `personal` | `GeneratePersonalComputer` | people (makes a company named after the person) |
| `voicephone` | `GenerateVoicePhoneSystem` | people |

`uplink/content/data/servertemplates/vanilla.json` is written from `worldgenerator.cpp` by
`tools/dev/extract-server-templates.py` (texts copied by script, never retyped; `--check` in CI).
A mod patches an entry field by field (`{ "id": "internal", "screens": [...] }`), removes it
(`"remove": true`) or disables it (`"enabled": false`); a missing or disabled template falls back to
its C++ function. A mod may add templates with new ids and list them in a data company's `servers`.
`RI_TEMPLATES_FROM_CODE=1` uses the C++ functions for the eight vanilla ids.

```json
{ "format": 1, "templates": [
    { "id": "internal",
      "name": "{company} Internal Services Machine",
      "title": "{company}",
      "type": "internal",
      "trace_speed": { "normal": 15, "variance": 0.1 },
      "security_by_size": [ { "type": "monitor", "size_above": 1, "size_minus": 1, "divide": 3, "min": 1, "max": 5 } ],
      "trace_action_by_size": [ { "size_below": 5, "action": [ "disconnect", "warningmail" ] }, { "action": [ "disconnect", "legal" ] } ],
      "untargetable_companies": [ "Government" ],
      "screens": [ { "type": "userid", "subtitle": "Log in", "difficulty": 45, "next": 1 }, ... ],
      "databank_size": { "normal": 100, "range": 40 },
      "random_files": { "count": { "normal": 10, "range": 5 }, "size": { "normal": 6, "range": 6 }, "encrypted": 5, "compressed": 5 },
      "random_logs": [ 0, 9 ],
      "accounts": [ { "name": "admin", "password": "random", "security": 1 } ] } ] }
```

| Field | Meaning |
|---|---|
| `name` | The computer's name. **Other code finds these servers by this name** (`<company> Public Access Server`, ...): change it only in a template of your own. Cut at 127 characters. |
| `title` | Default main title of every screen. |
| `type` | As for servers; `bank` makes a bank computer (accounts, transfers). |
| `reuse_existing` | Return the computer if one with this name exists (the file server). |
| `location` | Left out: a random address and map position. `"phone"`: a phone number, like the voice phone system. |
| `listed`, `externally_open`, `targetable` | Left out: `true` (the engine default). |
| `create_owner_company` | Make a company named after the owner (the personal computer). |
| `trace_speed` | A number, `[min, max]`, or `{ "normal": mean, "range": r }` / `{ "normal": mean, "variance": v }` (range = mean x v). Left out: 0. |
| `trace_action` | As for servers. Left out: none. |
| `trace_action_by_size` | The first rule whose `size_below` is above the company size (a rule without it always matches) sets `action`. |
| `security` | Fixed systems, as for servers. |
| `security_by_size` | Per rule: added if the company size is above `size_above` (left out: always), level `(size - size_minus) / divide` clamped to `min`..`max`. |
| `untargetable_companies` | Owners whose copy random events and missions never pick. |
| `screens` | As for servers. A message screen with `next` but no `button` gets an "OK" button. |
| `databank_size` | A number or a `normal` value. |
| `random_files` | `count` and `size` (number or `normal`), `encrypted` / `compressed`: the levels are 0 to this minus 1 for files that are encrypted or compressed (half of them). Titles are random company file names. |
| `random_logs` | Number (or `[min, max]`) of old "Accessed File" logs from random addresses. |
| `accounts` | As for servers; made last, so screens cannot use `@account` passwords. |

Tokens in every text (no token draws a random number): `{company}`, `{person}` and `{owner}` (the
name the template was called with), `{computer}` (the new computer's name), `{ip}` (its address),
`{lb}` / `{rb}` (braces). Game constants appear as plain numbers (`data/data.h`: `TRACESPEED_*`,
`HACKDIFFICULTY_*`, `MINCOMPANYSIZE_*`, `MAXCOMPANYSIZE_*`).

The builder draws random numbers in this fixed order, which is the order of the C++ functions:
name, location, trace speed, screens (difficulties, passwords), databank size, files (per file: type,
size, encrypted, compressed, title, levels), logs, accounts. So a world is the same whether its
servers come from data or from C++.

**Checking a move.** `tools/ci/template-parity.sh` (CI, Linux job) runs the bot command
`world template-parity seeds=3` in two worlds: for every template, 18 company sizes (both sides of
every threshold) and each seed it builds the computer with the C++ function and from data from the
same random state, describes it (`world describe` lines plus every log, the computers, locations and
companies created, and the next random number), undoes it, and compares; a third C++ run checks the
undo. `world templates` shows how many servers of each template the last world built from data.
`world describe-all` describes every company and computer (comparing whole worlds by hand).

### Random LANs (phase 2): `data/lantemplates/*.json`

The random LAN every company gets (and the plot's, missions', and `data/lans/` entries without
`systems`): the LAN computer, the screens of each LAN system type and the cluster layouts. Each part
replaces one C++ function of `LanGenerator` (`langenerator.cpp`), which asks the data first:

| Part | `id` | C++ function |
|---|---|---|
| `computers` | `random` | `GenerateLAN` (and the size rule of `WorldGenerator::GenerateLAN`) |
| `systems` | `router`, `hub`, `terminal`, `lock`, `authentication`, `mainserver`, `logserver`, `isolationbridge`, `sessionkeyserver`, `modem`, `radiotransmitter`, `radioreceiver`, `faxprinter` | `Generate<System>` (also used by `.txt` LANs and `data/lans/` layouts) |
| `layouts` | `level0` ... `level4` | `GenerateLAN_Level<N>Cluster` |
| `layouts` | `difficulty0` ... `difficulty4` | `GenerateLANCluster` for that difficulty |

`uplink/content/data/lantemplates/vanilla.json` is written from `langenerator.cpp` by
`tools/dev/extract-lan-templates.py` (statement by statement; texts and numbers copied by script,
never retyped; `--check` in CI). A mod patches an entry field by field, removes it (`"remove": true`)
or disables it (`"enabled": false`); a missing or disabled entry falls back to its C++ function with
one `DATA :` warning. `RI_LANS_FROM_CODE=1` uses the C++ for everything. A mod may add systems and
layouts with new ids and use them from its own layouts (they have no C++ to fall back to).
The texts were never translated (they are saved into the world), so they are plain English here too.

**Computer** (`computers`, id `random`): the fields of a server template (*Server templates* above:
`name`, `type` `"lan"`, `listed`, `trace_speed`, `trace_action`, `security`, `databank_size`,
`random_files`, `random_logs`, `accounts`; no `screens`, they come from the systems) plus
`difficulty_by_size`: `{ "divide": 10, "max": 4 }` gives a company of size `s` the difficulty
`s / divide`, at most `max`.

**Systems** (`systems`):

```json
{ "id": "terminal", "type": "terminal",
  "screens": [
    { "type": "message", "subtitle": "Local Area Network", "text": ["TERMINAL ACCESSED", "", "..."], "button": "OK", "next": 1 },
    { "type": "password", "title": "LAN Terminal", "subtitle": "Password verification required",
      "password": { "by_security": { "1": "easy", "2": "random" }, "other": "complex" },
      "difficulty": 75, "vary": false, "next": 2 },
    { "type": "message", "subtitle": "ACCESS GRANTED", "text": ["..."] } ],
  "entry": 0, "data_screen": 2 }
```

| Field | Meaning |
|---|---|
| `type` | The LAN system type (the `systems[]` types of *LANs* above). Left out: the `id`. |
| `screens` | As for servers (*Screens*). Screen numbers (`next`, `page`, a dialog button's `next`) count from this system's first screen; the screens are added to the LAN one after the other. Main title left out: the company name. `text` may be an array of lines. Tokens: `{company}`, `{phone}` (the dial-up number), `{lb}` / `{rb}`. |
| `password` | On a password screen, also `{ "by_security": { "<security>": spec }, "other": spec }`: the spec (`easy`, `random`, `complex` or a fixed password) for the system's security level. |
| `entry` | The screen you arrive at (number, default 0). |
| `data_screen` | The message screen hidden data is added to (left out: none). |
| `data` | Up to three numbers: the system's data1-3 (a lock starts with `[1]`, locked). |
| `dialup` | `{ "number": "0####-######", "screen": 1 }`: the system is also reached by phone (a modem): a location with a random number (`#` = a digit), unless a layout or `.txt` LAN gives one, that opens `screen`. |

**Layouts** (`layouts`): `steps`, run in order. A `cluster` step runs another layout with its own ids
and variables `x`, `y`, `width`, `height` (from `at`); `difficulty<N>` runs on a new cluster that is
then merged into the LAN computer.

| Step | Does |
|---|---|
| `{ "system": "hub", "id": "hub1", "x": expr, "y": expr, "security": 1 }` | Adds a system (from `systems`). `id` names it in later steps. A modem's number is `{<id>.phone}`. |
| `{ "link": [from, from_x, from_y, to, to_x, to_y, security] }` | A link; the four numbers 0 to 1 say where on each box it attaches. |
| `{ "set": ref, "data1": ref or number }` (`data2`, `data3`) | Wires a system: an authentication server's lock, an isolation bridge's two locks, a main server's locks. |
| `{ "subnets": ref, "add": [refs] }` | Systems this one accepts connections from. |
| `{ "input": ref }`, `{ "output": ref }` | The cluster's way in and way out (what the layout that called it links to). |
| `{ "pick": [ { "weight": 2, "steps": [...] }, ... ] }` | One variant at random (weight left out: 1). |
| `{ "radio": ref, "range": [140, 180], "fraction": 10 }` | A radio receiver's frequency: a whole number in the range not used by another receiver of the LAN, then a fraction. |
| `{ "hide": ref, "text": "..." }` | Adds the text to the system's `data_screen`. Tokens: `{<id>.data1}` (and `.data2`, `.data3`, `.x`, `.y`), `{<id>.phone}`, `{company}`. |
| `{ "cluster": "level0", "at": [x, y, width, height] }` | Runs that layout into this cluster. |
| `{ "capture": { "input1": "input", "output1": "output" } }` | Remembers the cluster's input / output (after a `cluster` step) under a name. |
| `{ "group": [steps], "rotate": 3, "capture": {...} }` | Builds the steps as a cluster of their own, turns it by 90 degrees x `rotate`, merges it into this one; `capture` reads its input / output. |
| `{ "rotate": n }` or `{ "rotate": { "random": 4 } }` | Turns the cluster (about its centre) by 90 degrees x n. |
| `{ "centre": [expr, expr] }` | The centre to turn about. |
| `{ "let": { "x1": "x + width / 4 * 1" } }` | Variables. |

A `ref` is a system `id`, a captured name, `"input"` / `"output"` (the cluster's), or `{ "pick": [refs] }`
(one at random). An `expr` is a number or a string with `+ - * / ( )`, whole numbers (C++ integer
arithmetic), the variables and `<ref>.x` / `.y` / `.data1`...

The builder draws random numbers in the order of the C++: per system its dial-up location (map
position, then the number), its screens (passwords), then the system itself (subnet); per link its
port; picks, frequencies and rotations where their step is; merging a group re-adds its links (a port
each). So a world is the same whether its LANs come from data or from C++.

**Checking a move.** `tools/ci/lan-parity.sh` (CI, Linux job) runs the bot command
`world lan-parity seeds=3` in two worlds: whole LANs for 12 company sizes (around every difficulty
step), every layout (with seeds that make every variant of its first pick, plus three more) and each
difficulty, and each system type at security 0 to 3 (the modem also with a given number), each from the
same random state with the C++, from data and with the C++ again (the undo check), describing the
computer, every LAN system and link, the locations and companies created, and the next random number.
It also checks that every variant of `level0`, `level1`, `level2` and `level4` was built from data,
that `RI_LANS_FROM_CODE=1` builds nothing from data, and that a mod removing `level1` and disabling
`hub` falls back to the C++ with one warning each. `world lans` shows what the last world built from
data or code.

### People and agents (phase 2): `data/people/*.json`

The tables and texts of `WorldGenerator::GeneratePerson` / `GenerateAgent` and the records every person
gets (`RecordGenerator`): name lists and the name format, age, photo, voice and Uplink rating ranges, the
social security, criminal, academic and financial records, and the player's own records.
`uplink/content/data/people/vanilla.json` is written from the C++ by `tools/dev/extract-people.py`
(`--check` in CI). The code keeps all logic and draws the same random numbers in the same order, so a
world is the same whether its people come from data or from C++. Only the words and numbers come from data.

One `"people"` object, merged section by section and, inside a section, field by field (a field replaces
the same field of the base file). `"criminal": null` or `{ "remove": true }` removes a section; a removed,
missing or invalid section falls back to the C++ for that section only, with one `DATA : people:` line in
`debug.log`. `RI_PEOPLE_FROM_CODE=1` uses the C++ everywhere.

```json
{ "format": 1, "people": {
    "names": { "format": "{forename} {surname}",
               "forenames": { "file": "data/fornames.txt", "add": [ "Ada" ] },
               "surnames": { "file": "data/surnames.txt" },
               "agent_handles": { "list": [ "Neon", "Nyx" ] } },
    "person": { "age": { "normal": 30, "range": 20 }, "photo": { "count": 21 }, "voice": { "count": 4, "first": 1 } },
    "agent": { "age": { "normal": 30, "range": 10 }, "photo": { "count": 21 }, "voice": { "count": 4, "first": 1 },
               "uplink_rating": { "normal": 7, "range": 7 } },
    "criminal": { "agent": { "chance": 40, "count": { "rating": 1, "random": 2 }, "roll": { "normal": 6, "range": 6 },
                             "convictions": [ "High tech fraud", "...", "", "", "", "", "..." ] } } } }
```

| Section | Fields |
|---|---|
| `names` | `format` (tokens `{forename}`, `{surname}`); `forenames`, `surnames`, `agent_handles`: `file` (read like the 2001 loader: one word per line, and that loader drops the final entry) or `list` (inline), plus optional `add`. The vanilla lists stay in the game's `data/*.txt` files (a mod can also ship its own copy of those). Surnames and handles are used up and the list is reloaded when empty, as before. A list left out uses the C++ loader. |
| `person`, `agent` | `age`: `{ "normal", "range" }` (a normal number clamped to normal +- range); `photo.count` (photo index 0 to count - 1); `voice.count`, `voice.first`; agents: `uplink_rating`. |
| `social_security` | `dob` (tokens `{day}`, `{month}`, `{year}`), `dob_day` / `dob_month` (random 1..n), `dob_year` (minus the age), `number` `{ "base", "random" }`, `marital_status`, `personal_status` (one entry is picked). |
| `criminal` | `none` (no convictions); `person` (Uplink rating 0) and `agent` tables: `chance` (percent), `count` (`age_divide`: age / n, `rating`: times the rating, `random`: plus 0..n - 1), `roll` (a normal number per conviction), `convictions` (by roll; `""` = that roll gives none). |
| `academic` | `none`, `brains` (IQ is brains + `iq_offset`); `college`: `min_age`, `per_brains` (up to brains / n subjects), `subjects`, `grades`, `line` (`{subject}`, `{grade}`); `university`: `min_age`, `brains_above`, `subjects`, `text` (`{subject}`, `{class}`); `other`: `min_age`, `brains_above`, `qualifications`. |
| `financial` | `situation` (credit rating; balance, loan and transfers follow from it in the code). |
| `player` | `social_security`, `criminal`, `academic`: the player's record fields and values. |

* Lists can be shorter or longer than vanilla's: the code still draws one random number per pick (the
  pick is spread over the list), so a modded list changes values, not the number of draws.
* Record field names (`Social Security`, `Convictions`, `College`, ...) stay in the code: missions, the record
  screens and the bot look records up by them. The grade, degree class, balance, loan and transfer formulas
  stay in the code too.
* `{{` and `}}` are literal braces; an unknown token makes the section invalid (back to the C++).
* These texts never went through `UT()`; they stay untranslated, as before.
* Quirk kept on purpose: the C++ agent generator draws its name and handle twice and keeps the second
  (`UplinkStrncpy` is a macro that evaluates its source twice), so each agent uses up two surnames and two
  handles. The data path does the same.

**Checking.** `tools/ci/people-parity.sh` (CI, Linux job) runs the extractor's `--check`, then the bot
command `world people-parity seeds=3` in two worlds: people, agents, records for each age threshold and
rating, and the player's records are generated with the C++ and from data from the same random state and
must give the same person, records, bank accounts and logs, computers and name lists (`BOT.md`). It also
checks that the world built its people from data, that `RI_PEOPLE_FROM_CODE=1` builds nothing from data,
and that a world with no people data falls back to the C++ with one warning. `world describe-people`
lists every person, record and bank account (comparing whole worlds by hand, with `world describe-all`).

## Missions (D2-c)

`data/missions/*.json` decides which contracts appear on the Uplink BBS. Base file:
`uplink/content/data/missions/base.json` (it holds the vanilla `PROB_MISSION_*` tables).
A file has up to three lists, each merged by `id` with the usual rules (patch fields,
`"remove": true`). Per-rating tables are 17 numbers, Uplink rating 0 first; a single
number or a shorter list repeats its last value.

```json
{
    "format": 1,
    "missions": [
        { "id": "stealfile", "kind": "stealfile", "weight": [ 30, 40, 30, 15, 5 ], "payment_scale": 1.0 },
        { "id": "investigation", "kind": "trace_investigation", "weight": [ 0, 0, 0, 0, 5, 8, 10 ],
          "params": { "hops": [ 3, 6 ], "wipe": 0.25, "hours": [ 24, 72 ] } }
    ],
    "twists": [
        { "id": "timed", "kind": "timed", "chance": [ 0, 0, 8, 10, 12 ],
          "applies_to": [ "stealfile", "destroyfile" ], "hours": [ 12, 48 ], "payment_scale": 1.4 }
    ],
    "chains": [
        { "id": "takedown", "target": "internal", "stages": [ "steal_single", "destroy_all" ],
          "weight": [ 0, 0, 0, 5 ], "bonus": 0.25, "hours_per_stage": 0 }
    ]
}
```

| List | Field | Meaning |
|---|---|---|
| `missions` | `kind` | Generator in code (table below). Required for a new entry. |
| | `weight` | Relative chance per rating. All entries and chains compete together. |
| | `payment_scale` | Multiplies the generated payment (0 to 100). |
| | `hub` | `"legal"` or `"black_market"`: which contract hub posts it (default: the kind's; see `HUBS.md`). |
| | `params` | Kind settings, merged member by member. `"hours": [min, max]` gives any entry a time limit from acceptance. |
| | `enabled` | `false` keeps the row but never posts it. |
| | `when`, `react` | World-state conditions and weight reactions (list below). |
| `twists` | `kind` | `"timed"` (time limit) or `"premium"` (bonus pay). |
| | `group` | Twists of one group exclude each other, others stack (default: the kind). |
| | `when` | Only employers in this state can get the twist. |
| | `chance` | Percent per rating that a matching contract gets the twist. |
| | `applies_to` | Mission ids; leave out for every entry. |
| | `hours`, `payment_scale` | Time allowed after acceptance (1 to 720), pay multiplier. |
| `chains` | `stages` | 2 to 5 kinds, all against one target. Every kind must accept a shared target (column "target" below). |
| | `target` | `internal`, `mainframe`, `bank` or `any`. |
| | `bonus` | Paid after the last stage, as a fraction of (first stage pay x stages). |
| | `hours_per_stage` | Time limit for each stage, 0 = none. |

`when` (on missions, twists and chains) and `react` (missions and chains: `[ { "when": {...}, "weight": 2 } ]`) read the
employer's state: `stress` (`flush`/`tight`/`crunch`), `life` (`stable`, `expanding`, `defensive`, `ruthless`,
`distressed`, `investigated`), `sector` (`boom`/`slump`/`steady`), `state` (`breach`/`scandal`/`takeover`),
`budget_min`/`budget_max`, `runway_min`/`runway_max`. Details in `MISSIONS.md`.

Kinds in this build:

| Kind | Contract | Shared target |
|---|---|---|
| `stealfile`, `destroyfile`, `finddata`, `changedata` | vanilla mixes (single file or all files, record type chosen at random) | no |
| `change_academic`, `change_social`, `change_criminal` | one record type | no |
| `steal_single`, `destroy_single` | one file | internal |
| `steal_all`, `destroy_all` | all files | internal, mainframe, LAN |
| `find_financial` | find a bank record | bank |
| `changeaccount`, `frameuser`, `removeuser` | vanilla | no |
| `removecomputer` | destroy a mainframe | mainframe |
| `traceuser` | vanilla (never generated at random) | no |
| `trace_investigation` | B6: trace an intruder across several systems (`hops`, `wipe` params) | no |
| `dns_steal`, `dns_destroy` | B8: target given by host name only | no |
| `dns_redirect`, `dns_blackout` | B8: edit a host record on a DNS root server (`root_b`: chance of Root B, default 0.3) | no |

A row with an unknown kind is reported (`DATA :` in `debug.log`) and never posted. Twists,
chains and the investigation kind only appear in profiles created with B6 or later; older
profiles keep the vanilla contract mix (data weights still apply). Code-side guide for new
kinds and the market hooks: `docs/reimagined/MISSIONS.md`.

### Mission texts (phase 2)

`data/missiontexts/*.json` holds the contract text of the vanilla mission kinds. Base file:
`uplink/content/data/missiontexts/vanilla.json`, generated from `missiongenerator.cpp` by
`tools/dev/extract-mission-texts.py` (`--check` fails when the two disagree; `--list "<generator signature>"`
numbers a generator's text statements). The code still decides everything else: the target, payment,
difficulty, files and accounts, and every random choice (with the same `rand ()` calls as before, so worlds
stay the same). Only the words come from data.

```json
{
    "format": 1,
    "texts": {
        "steal_single": {
            "description": [ "Steal important data from a rival company's file server", "...", "..." ],
            "details": "Payment for this job is {payment} credits.\n...",
            "fulldetails": "Thankyou for working for {employer}.\n...{encryption}{compression}\nReturn the file via email to\n{contact}\n\nEND",
            "encryption": [ "\nThe file will be encrypted.\n", "\nThe file will be heavily encrypted.\n" ],
            "whysomuchmoney": "The files contain sensitive data."
        },
        "removeuser": { "remove": true }
    }
}
```

| Key in a kind | Meaning |
|---|---|
| `description`, `details`, `fulldetails` | The BBS line, the BBS details, the briefing after acceptance. |
| `whysomuchmoney`, `howsecure`, `whoisthetarget` | Answers to the employer questions; only used where the code asks them (some only above a difficulty). |
| any other name | A **part**, used inside a field or another part as `{name}` (for example `story`, `lan`, `encryption`). |

* A value is a string, or an **array of strings when the code chooses one** (`description` of most kinds, `story`,
  `whysomuchmoney` of `change_academic`...). The code picks the entry by its own random number or condition, so a mod
  can reword entries but not add any: an array with fewer entries than the code needs falls back to the code's text for
  that pick; a plain string is used for every choice. A part the code leaves out (no LAN, an unencrypted file) is empty.
* `{token}` inserts a value the code computed. `{{` and `}}` are literal braces. The tokens of each kind are the ones
  in `vanilla.json`: `payment`, `difficulty`, `rating`, `employer`, `contact` (the reply address), `target_name`,
  `target_ip`, `target_company`, `filename`, `filesize`, `space`, `dump_name`, `dump_ip`, `username`, `password`,
  `account_name`, `account_number`, `account_password`, `source_name`, `source_ip`, `source_account`,
  `source_account_name`, `target_account`, `person`, `person_ip`, `bank_name`, `bank_ip`, `subject`, `class`,
  `qualification`, `amount`, `date`, `due_date`, `reason`.
* Merging: kinds merge by name, fields and parts replace one by one. `"remove": true` on a kind and `null` on a
  field give that kind or field back to the code's text. So does a field that names an unknown token (reported once
  as `DATA : missiontexts: ...` in `debug.log`).
* `RI_MISSIONTEXT_FROM_CODE=1` ignores the files and uses the code's text everywhere.
* Text is UTF-8 in the file and converted to Latin-1 like other data text. The vanilla strings are plain ASCII (the
  extractor notes any other byte), so `vanilla.json` holds exactly the bytes of the C++ literals.
* Kinds: `steal_single`, `steal_all`, `destroy_single`, `destroy_all`, `find_financial`, `change_academic`,
  `change_social`, `change_criminal`, `frameuser`, `traceuser`, `payfine`, `tracehacker`, `changeaccount`,
  `removecomputer`, `removeuser`. Data kinds of later features (B6, B8 DNS) keep their own text.
* Translation: each piece goes through `UT ( "missions.text.<kind>.<name>", text )` (a list entry adds `.<n>`, 0 first)
  before the tokens are filled in, so a locale file translates whole fields and keeps the `{tokens}`. Under a locale
  other than English, a field whose pieces are all unchanged base text and have no such key keeps the code's text,
  which is translated piece by piece (`missions.gen.*`, `LOCALIZATION.md`). A mod's own words stay English unless a
  locale has their key.
* Like the rest of the generators, changes show in contracts made after the change; contracts already in a save keep
  their text.

**Checking.** `tools/ci/missiontext-parity.sh` (CI, Linux job) runs the extractor's `--check`, then the bot
command `mission text-parity seeds=10` in two worlds: every kind is generated with the code's text and with the data
text from the same seed and must give the same contract, field by field (`BOT.md`). A third world with
`RI_MISSIONTEXT_FROM_CODE=1` must take nothing from data.

### News texts (phase 2)

`data/newstexts/*.json` holds the text of the news stories the game writes on the Uplink news server when
something happens in the world: a government database or a bank is hacked, a computer is destroyed, a company's
files are stolen or deleted, someone is arrested. Base file: `uplink/content/data/newstexts/vanilla.json`, generated
from `newsgenerator.cpp` by `tools/dev/extract-news-texts.py` (`--check` fails when the two disagree; `--list
"<function signature>"` numbers a function's text statements). The code still decides which story is written and
which variant (by the number of recent hacks, the file type, the person's rating and its own random numbers, with the
same `rand ()` calls as before). Only the words come from data. Stories of the plot and of later features (market,
industries, `story` actions) keep their own text.

```json
{
    "format": 1,
    "texts": {
        "destroyed": {
            "headline": [ "Hackers take down major computer system", "...", "..." ],
            "details": "{intro}\n\n{damage}{recovery}\n\n{consequences}\n\n{action}",
            "intro": [ "{company} have taken a major blow to their operations today ...", "...", "..." ],
            "recovery": [ "\nThe company stated in their press release that all files had been totally destroyed.", "\n..." ]
        },
        "arrested": { "remove": true }
    }
}
```

| Kind | Story | Lists (the entry the code picks) | Tokens |
|---|---|---|---|
| `hacked_socialsecurity`, `hacked_academic`, `hacked_criminal`, `hacked_bank` | a government database or a bank was hacked (noticed by its owner) | `headline`, `intro`, `history`, `effects`, `action`: 6 entries, first hack, second, third, then the three random variants of the fourth and later (an empty entry: the code writes nothing there) | `computer`, `company`, `date` (of the hack; part `when`) |
| `destroyed` | a computer was shut down or destroyed | `headline`, `intro`, `damage`, `consequences`, `action`: 3 random variants; `recovery`: files deleted, data salvaged | `computer`, `company` |
| `stolen` | all files of a computer copied | `headline`, `data`, `consequences`: by file type (scientific, corporate, customer, software); `intro`: first hack, second, third, more | `computer`, `company`, `filesize` |
| `deleted` | all files of a computer deleted | as `stolen`; `intro`: first hack, second, more | `computer`, `company` |
| `arrested` | someone arrested | `headline`: 12 (rating tier x 3 random variants: civilian, amateur, experienced, demi-god); `background`: by tier; `outcome`: civilian (two random variants), amateur, experienced, demi-god | `reason`, `person`, `handle` (not for a civilian) |

* `headline` and `details` are the fields; any other name is a **part**, used in a field or another part as
  `{name}`. `details` joins the parts the way the code does (with blank lines).
* A value is a string, or an **array of strings when the code chooses one**. A mod can reword entries but not add
  any: an array with fewer entries than the code needs falls back to the code's text for that pick; a plain string is
  used for every choice.
* `{token}` inserts a value the code computed; `{{` and `}}` are literal braces.
* Merging as for mission texts: kinds merge by name, fields and parts replace one by one; `null` on a field gives it
  back to the code's text. A field that names an unknown token, or a kind with no data at all (`"remove": true`, the
  file missing), keeps the code's text and is reported once as `DATA : newstexts: ...` in `debug.log`.
* `RI_NEWSTEXT_FROM_CODE=1` ignores the files and uses the code's text everywhere.
* Text is UTF-8 in the file and converted to Latin-1 like other data text; the vanilla strings are plain ASCII.
* Translation: each piece goes through `UT ( "news.text.<kind>.<name>", text )` (a list entry adds `.<n>`, 0 first)
  before the tokens are filled in. Under a locale other than English, a field whose pieces are all unchanged base text
  and have no such key keeps the code's text, which is translated piece by piece (`world.news.*`, `LOCALIZATION.md`).
* Stories already on the news server (and in saves) keep their text; a change shows in stories written after it.

**Checking.** `tools/ci/newstext-parity.sh` (CI, Linux job) runs the extractor's `--check`, then the bot command
`news text-parity seeds=12` in two worlds: every kind, every variant the code picks without a random number, and twelve
seeds, written with the code's text and with the data text from the same seed, must give the same story, field by
field (`BOT.md`). It also fails when a list entry of the data was never used by any story (so the check reaches every
text) or a kind has no data. A third world with `RI_NEWSTEXT_FROM_CODE=1` must take nothing from data.

## Saves

* The **software shop** is rebuilt from the data every time a save loads, so
  software changes reach existing agents.
* The **hardware shop** is copied into a profile when it is created, so new or
  changed hardware items show up for **new agents**. Hardware stats (CPU speed
  and so on) are looked up by name while playing.
* **Gateway locations** are only used when the player picks a location.
* **Companies, servers, LANs, person records and world settings** are only used
  when a new world is generated. An existing agent keeps the world it was
  created with.
* Programs and hardware the player already owns stay in the save. If a mod that
  added them is removed, they keep working only as far as the game still knows
  their name.

## The example mod

`mods-examples/reimagined-example/` (next to the game exe; in the repo under
`uplink/content/`) adds a CPU, makes Defrag cheaper and adds Berlin as a gateway
location. Its world part adds a company (Halcyon Archives) with a chosen server
set, a fixed server built from screens with a record for some of the world's
people, a random LAN and a LAN with a fixed layout. It also shows the newer data files: a fixer job, a lower bill delay and fewer front companies (`data/economy/`), a "What's new" entry (`data/changelog/`), an achievement keyed to a lifetime stat (`data/achievements/`) and market tuning (`data/market/`). To try it, copy the folder into your user mods folder (or zip it), then
create a new agent.

### Newer data files

Besides the content types above, these folders are read from every mod and merged key by key (later files win):

| Folder | What a mod can do | Details |
|---|---|---|
| `data/economy/` | Bill timing, line plans, the fixer's offers (merge by `id`), front companies, employer chains | `ECONOMY.md` |
| `data/market/` | Market and trading tuning | `MARKET.md` |
| `data/changelog/` | Entries for the main menu's What's new list | `POLISH.md` |
| `data/achievements/` | Achievements keyed to lifetime stats, plus place counters | `ACHIEVEMENTS.md` |
| `data/contacts/` | Named contacts with phone dialogues and mail replies | `STORY.md` |
| `data/rivals/`, `data/endgame/`, `data/difficulty/`, `data/ngplus/`, `data/opening/` | Roster, titles, presets, perks, backgrounds | the matching `.md` |

Text in these files is English. The game looks it up in the locale file by id (for example
`reimagined.econ.offer.<id>.pitch`, `rivals.data.<id>.taunt`), so a locale file can translate a mod's
text and a mod without translations keeps its own words. `LOCALIZATION.md` lists the key patterns.

## For developers: adding a new content type (D2-c, ...)

1. Pick a folder, for example `data/companies/`, and write the base file
   `uplink/content/data/companies/base.json`. Generate it from the old tables, as
   was done for software (see the D2-a PR) so behaviour does not change.
2. Load it with `RiForEachDataFile ( "data/companies/", fn, context )`
   (`reimagined/data/gamedata.h`). It gives you parsed JSON in the right order
   and reports parse errors. Apply the same rules: a key per entry, then add,
   patch, `remove`, `replace`.
3. Skip and warn on bad entries. Never assert on mod data.
4. Document the format in this file.

World content (D2-b) lives in `reimagined/world/worlddata.cpp`. The generator
hooks are one line each in `WorldGenerator::GenerateSpecifics`, `GenerateAll`,
`GenerateRandomWorld`, `GetRandomCompany` and `RecordGenerator::GenerateRecords`
(+ `_Player`). New server types (B1) should be data in `uplink/content/data/servers/`
wherever the screens above are enough; a server that needs a new screen
registers it with the F0-3 screen registry and uses it as `"type": "generic"`.

## Hi-res world map (D3)

The game never ships a hi-res map (the UplinkHD map has no redistribution terms).
To use one, put your own TIFF files in a mod's `graphics/` folder:

    mods/hd-map/mod.json
    mods/hd-map/graphics/worldmaplarge_hd.tif     large map (what zooming samples)
    mods/hd-map/graphics/worldmapsmall_hd.tif     optional, small HUD map
    (DEFCON-style maps: worldmaplarge_defcon_hd.tif, worldmapsmall_defcon_hd.tif)

Any pixel size works: server positions are logical map coordinates, so old saves
stay valid. A missing `_hd` file falls back to the original map. Replacing
`worldmaplarge.tif` itself in a mod also still works. Generator masks only matter
for new profiles.

## World map controls (A12)

Mouse wheel zooms towards the cursor (up to 8x), dragging the bare map with the
left or middle button pans, and the old edge scrolling and +/- buttons still work.
The "Overlay" button toggles faint coloured lines for every saved route (A4) and an
amber line for the last route, drawn under the live white route.

## Panel layout anchors (layout system)

`data/layout/*.json` decides how the buttons of a sidebar panel follow it when the player resizes it
(drag a corner grip or an edge). Each rule names a button, or a name prefix ending in `*`; later rules
win, so a mod can override the base file with its own.

```json
{ "format": 1, "layout": { "anchors": [
    { "button": "memory*", "v": "top" },
    { "button": "hw_hardware", "h": "stretch", "v": "stretch" }
] } }
```

- `h` (across): `auto`, `left`, `right`, `stretch`, `center`, `scale`.
- `v` (down): `auto`, `top`, `bottom`, `stretch`, `center`, `scale`.
- `auto` across: buttons near an edge keep their size and follow it; the middle stretches.
- `auto` down: tall parts (40 px or more: lists, text areas, scroll bars) take the extra height and
  everything below them moves down, so rows of text keep their spacing. A panel with no tall part puts
  the extra space into its largest empty gap. `stretch` makes a button take part in that even when short.

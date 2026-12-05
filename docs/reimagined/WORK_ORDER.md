# Recommended work order

The brief suggests D1+D2 → A → B1/B2/B8 → C → B3–B7 → C6 → A10/A12. That order is
optional, and following it literally would hurt: D1 (touching every string in
every file) and D2 (rewriting the generators) would sit on top of every other
feature's files for a long time, nothing visible would ship for weeks, and every
parallel thread would collide with them.

This plan optimizes for three things instead:
1. **Defuse the hotspots first** (see `ARCHITECTURE.md` §7) with small plumbing
   tasks, so later features mostly add new files plus a few registration lines.
2. **One owner per hotspot at a time.** Parallel threads are grouped into tracks
   that don't share hot files.
3. **Build data-driven systems at the moment the first feature needs them**, so
   D2 is shaped by real use instead of guessed up front.

IDs below (F0-x) are new plumbing tasks that aren't in the brief.

---

## Wave 0: Foundation (sequential, short)

| # | Task | Why first | Size |
|---|---|---|---|
| **F0-1** | **First Windows 11 build** with the new CMake/vcpkg setup; fix any MSVC errors; run the game; new agent → save → quit → reload round trip (64-bit save check). | Nothing else can be tested on the target platform until this works. Needs the user's PC (Remote Control session or the user runs the commands). | S |
| **F0-2** | Platform hygiene: user data to `%APPDATA%\UplinkReImagined` (migrate existing `users\`), start windowed by default, add borderless "desktop fullscreen". | Program Files isn't writable on Windows 11; A1 and A3 build on this. | S |
| **F0-3** | **Extension plumbing**: (a) save-file *extension chunk* (tagged, versioned blocks appended after the core save; unknown tags skipped) and bump to `SAV63`; (b) **reserved id ranges** per feature for `OID_*`, local/remote `SCREEN_*`, event types; (c) small registries replacing `strcmp`/`switch` chains: tool registry (`RunSoftware`), remote-screen factory, local-screen + HUD-button registry; (d) `uplink/src/reimagined/` folder for new subsystems. | Removes the top merge conflicts (serialise.h, taskmanager.cpp, remoteinterface.cpp, localinterface.cpp, hud). Every later feature gets cheaper. | M |
| **F0-4** | **Smoke-test harness + CI** on the private repo: GitHub Actions Windows (MSVC + vcpkg cache) and Linux build; headless Linux run (Xvfb) that boots to the menu and takes a screenshot; save/load round trip test. | Parallel threads need a fast "did I break it" signal. | S–M |
| **D1-core** | Localization *mechanism only*: string lookup `UT("key", "English default")` with JSON/XML locale files, UTF-8 text path in gucci, runtime/config locale switch. No bulk conversion yet. | From here on, all **new** strings use it, so no feature creates D1 debt. Bulk extraction comes later in quiet windows. | M |

F0-1 blocks everything. F0-2, F0-3, F0-4 and D1-core can run in parallel once F0-1
passes (they touch different files; F0-3 and D1-core both add to `uplink/src/reimagined/`,
which is fine).

---

## Wave 1: Platform, persistence, audio (4 parallel tracks)

| Track | Sequence (one thread per track, in order) | Owns these hot files |
|---|---|---|
| **T1 Platform & UI** | **A1** UI scaling → **A2** copy/paste + editing → **A8** window behaviour → **A6** legibility | `lib/gucci`, `lib/eclipse`, `app/opengl*.cpp` |
| **T2 Persistence & profile** | **A3** save slots + Hardcore mode → **A4** routes & passwords → **A5** notepad + mission tracker | `app/app.cpp`, `mainmenu/login*`, `world/connection.cpp`, `world/agent.cpp` |
| **T3 Audio** | **D4** modern audio pipeline + **A9** music controls (one task: they share all files) | `lib/soundgarden`, `Init_Music` in `uplink.cpp` |
| **T4 Data-driven core** | **D2-a**: `mods/` folder convention + archive/folder mounting in bungle/redshirt; **software & hardware tables** out of `data.cpp` into data files; **gateway defs**; minimal example mod | `game/data/data.*`, `bungle`, `redshirt` |

Why these are safe together: T1 is renderer/input, T2 is save/profile/connection,
T3 is audio, T4 is data tables and archive loading. The only shared touch points
are append-only (`options.cpp` defaults, `uplink.cpp` init lines) and F0-3's
registries/extension chunk.

T1 must go in that order: A2 and A8 change Eclipse hit-testing and text widgets
that A1 rescales. Do A1 at the *renderer* level (render at the logical
resolution, present scaled with integer/linear filtering, map mouse back), not by
hooking GL calls like UplinkUIScale does, since we own the source. Optional
"sharp" mode later: scale fonts/images natively.

---

## Wave 2: Tools and content systems (up to 5 parallel threads)

Start when T4 has landed D2-a (software/hardware tables in data) and F0-3 is in.

| Thread | Task | Depends on | Notes |
|---|---|---|---|
| W2-1 | **A7** Task manager v2 (CPU floor/ceiling, instance limits, starvation highlight, hardware tier) → then **A11** dead-weight software rework | D2-a (hardware/software rows), F0-3 tool registry | Owns `lib/vanbakel`, `interface/taskmanager/taskmanager.cpp` |
| W2-2 | **D2-b** servers/companies/LANs from data (`worldgenerator`, `langenerator`) → **B1** new server types (FBI, medical DB: re-enable `GenerateCentralMedicalDatabase`, DNS, telecom) | D2-a | Owns `worldgenerator.cpp`, `langenerator.cpp` |
| W2-3 | **B2** Security v2 framework + first two minigames (lights-out bank PIN, pattern lock), data-driven | F0-3 screen factory + OIDs | New files + `world/computer/security*` |
| W2-4 | **A12** zoomable map + route overlay, together with **D3** hi-res map texture | T1 done (A1 scaling) | Owns `worldmap/*` |
| W2-5 | **D1-bulk part 1**: convert UI strings in `mainmenu/`, `interface/localinterface/`, `interface/taskmanager/` to `UT()` | T1 done; run when no other thread is editing those dirs | Mechanical, big, low risk |

Then, inside Wave 2 after B1 lands: **B8** DNS mechanics (lookup tool + missions +
GCD tweaks). It needs B1's DNS servers and touches `missiongenerator.cpp`, so it
also takes ownership of that file (see Wave 3).

---

## Wave 3: Mechanics (3 to 4 parallel threads)

| Thread | Task | Depends on | Owns |
|---|---|---|---|
| W3-1 | **D2-c** mission-type registry from data → **B6** mission template twists (multi-stage, timed, investigation) | B8 done with `missiongenerator.cpp` | `missiongenerator.cpp`, `world/company/mission.*` |
| W3-2 | **B4** random events framework (scheduler event types, news/email seeding) → **B5** reactive world (news reacts, stock collapse, bankruptcy) | F0-3 event ids | `world/scheduler/*`, `newsgenerator.cpp`, `consequencegenerator.cpp`, `world/company/company.cpp` |
| W3-3 | **C3** modern-fiction toolset (social engineering, device tracking, MITM) | A7 (tool registry, CPU model), A4 (routes) | new `taskmanager/*` tools, `connection.cpp` (coordinate with T2's finished A4) |
| W3-4 | **C3-AI Script Daemon**: chat panel + command executor + tiered vocabulary | A4 (reconnect route), A7 (maintain CPU split), A5 (notes), B4 hooks optional | new `uplink/src/reimagined/daemon/` |

After W3-2 lands B4/B5: **C1** defensive gameplay (rival backtraces, gateway
attacks, hardening, repair, counter-hack). It needs B4's event framework and B5's
notoriety/world state, and it reuses C3's tools. Run it as soon as W3-2 finishes.

---

## Wave 4: Story and content volume (parallel, owner per generator)

| Thread | Task | Owns |
|---|---|---|
| W4-1 | **B3** story extension + second mutually exclusive storyline + NG+ | `plotgenerator.cpp`, `scriptlibrary.cpp` |
| W4-2 | **C5** one-off puzzle hacks for key story missions (new screens; coordinate scene hooks with W4-1) | new remote screens |
| W4-3 | **B7** easter eggs & secret servers (data-driven via D2-b) | data files, few new screens |
| W4-4 | **D1-bulk part 2**: generators' text (missions, news, plot, emails) moved to locale/data files | after W4-1 and W3-1 settle those files |

---

## Wave 5: Balance and polish

| Task | Why last |
|---|---|
| **C6** difficulty selection + rewritten interactive tutorial | Difficulty multipliers touch trace, payments and AI aggression from many features; the tutorial must describe the final UI and tools. |
| **A10** achievements (the 12 special awards + new ones) & lifetime stats page | Needs the final set of missions/storylines to define awards; the stats counters can be added earlier (in T2) cheaply. |
| Final D1 sweep, mod example update, full playthrough | |

---

## Dependency summary

```
F0-1 ─┬─ F0-2 ───────────────┐
      ├─ F0-3 ──┬────────────┼──────────────────────────────┐
      ├─ F0-4   │            │                              │
      └─ D1-core│            │                              │
                ▼            ▼                              ▼
 T1: A1 → A2 → A8 → A6   T2: A3 → A4 → A5     T3: D4+A9    T4: D2-a
        │                         │                         │
        ├─ A12+D3                 │            ┌────────────┤
        └─ D1-bulk-1              │            ▼            ▼
                                  │      A7 → A11      D2-b → B1 → B8 → D2-c → B6
                                  │       │                          
                                  ├───────┴─► C3 ─┐                   
                                  └──────────► C3-AI                   
 B2 (after F0-3)                     B4 → B5 ─► C1 ◄─ C3
                                                                       
 B3 ⇄ C5,  B7,  D1-bulk-2   →   C6, A10, polish
```

## Maximum safe parallelism

| Wave | Parallel threads | Limiting factor |
|---|---|---|
| 0 | 1, then 4 | F0-1 needs the real Windows machine |
| 1 | 4 | Tracks own disjoint hot files |
| 2 | 5 | `missiongenerator.cpp` (B8) and `worldgenerator.cpp` (B1) single owners |
| 3 | 4, then C1 | B4/B5 must precede C1 |
| 4 | 3–4 | `plotgenerator.cpp` single owner |
| 5 | 2 | Balance work wants a stable feature set |

## Working agreements for every thread

1. Branch per feature, small PRs into `main` of the **private** repo; rebase often.
2. Before editing a hotspot file, check no other open branch owns it this wave.
3. New saved data → extension chunk; new ids → your reserved range; new strings →
   `UT()`; new content → data files where the D2 loader exists.
4. Keep the era look: monospace/retro styling, original palette and sounds.
5. CI green (Windows + Linux build, smoke boot, save/load) before merge.
6. Mark original-file edits with `ReImagined:`; keep CRLF files CRLF.

---

Implementation-ready specs for C1, B3 (+ NG+), C5, C6 and the shared frameworks they need are in
[`design/`](design/README.md).

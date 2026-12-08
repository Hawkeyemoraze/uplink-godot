# Cheat / debug / test menu

Code: `uplink/src/reimagined/cheats/`. Smoke mode: `cheats`.

- **Off by default.** Enable with the Options toggle `game_cheat_menu`, or start with `RI_CHEATS=1` in the environment.
- **Open** with F1 in game, or the `Cheats` entry of the Ops menu (only listed while enabled).
- **Flag:** the first action marks the agent (`CHEAT.used` save block, never cleared). `RiAchievementsCheck` then does nothing for that agent: no achievements and no derived lifetime stats.
- **Pages:** Player (credits, rating, hardware, software, reveal map), Heat (fed/corp tiers, clear), World (speed, skip days, market crash/lift, C1 strike), Missions (open this computer, gateway map, security screen, link LANs, spawn contracts, fill/clear inbox). `gatewaymap`: on the Uplink Public Access Server, opens the local gateway map that only registration shows (tests of `nearestgateway.*`); `secscreen`: opens the connected computer's security systems screen (behind a cypher on Uplink Internal Services; tests of `security.*`); `lanlinks`: adds only every LAN and the Uplink Test Machine to your links (console and LAN tests, which share one game with suites that expect most servers unknown).
- **Command layer:** actions are a table with stable ids; `RiCheatRunById ( id, result )` runs one and is the entry point for scripted callers (the bot control mode can wrap it).
- **Add an action:** append a row to `kActions` in `cheats.cpp` and a function that fills the one-line result.
- Bot control (`UPLINK_BOT_DIR`): `cheat list` and `cheat <id>` (refused unless cheats are enabled).
- Not yet covered: ransomware case, story stage jump, starting background, complete mission.

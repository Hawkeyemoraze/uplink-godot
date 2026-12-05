# Design specs: progress note (paused for usage limit)

Status: research done, no specs written yet. Resume by writing one file per feature here.

Planned files: FRAMEWORKS.md (shared contact/email/phone-call system, notoriety, world-event
hooks), C1_DEFENSE.md, C3_TOOLSET.md, B8_DNS.md, B3_STORY_NGPLUS.md, C5_PUZZLES.md,
B7_EASTER_EGGS.md, C6_DIFFICULTY_TUTORIAL.md, A10_ACHIEVEMENTS.md.

Facts gathered (for the resume):
- Slots in reimagined/core/ids.h: B3=15 B7=19 B8=20 C1=21 C3=22 C5=24 C6=25 A10=10. Save ext via
  RI_REGISTER_SAVE_EXTENSION ("C1.defense", ver, ...). Tools via RI_REGISTER_TOOL. Remote screens via
  RI_REGISTER_REMOTE_SCREEN_TYPE/OID. Notify-type dispatch not built yet (use UplinkEvent subclasses + OID).
- Special awards: plotgenerator.h SPECIALMISSION_* 0..11 (Backfire, Tracer, TakeMeToYourLeader,
  ARCInfiltration, CounterAttack, MaidenFlight, Darwin, SaveItForTheJury, ShinyHammer, GrandTour, Mole,
  Wargames), bitfield specialmissionscompleted, set at plotgenerator.cpp ~525/731/2930/4636,
  missiongenerator.cpp 3946 (Mole), nuclearwarscreen_interface.cpp 231 (Wargames). Obituary shows
  awards/award%d.tif. Lifetime counters: reimagined/stats/lifestats.h RiStatAdd.
- Messaging: world/message.h (to/from/subject/body/data/links/codes). PhoneDialler is UI only
  (finance_interface). Person has phonenumber, STATUS (INJAIL/DEAD) for B8 "dead don't answer".
- Connection: vlocations list, traceprogress (connection.h). Gateway: nuked, proximity, hardware list.
- Consequence/News generator static hooks: CaughtHacking, Arrested, ComputerHacked, MissionCompleted_*.
- D2-b (PR 11, open) servers JSON: screens types incl. "generic" with screen_type; person_records;
  trace_action list. B1/B2/B4/B5/D2-c/Script Daemon not yet on any branch.
- Endings: GameOver at plotgenerator.cpp 2897 (ARC) and 2934 (Revelation) -> NG+ hook point.

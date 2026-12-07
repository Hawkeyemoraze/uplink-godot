# UTF-8 text fields (strings phase)

**TL;DR** The engine kept its text in fixed `char name [SIZE_...]` fields, and text that did not fit was cut or,
before #197, crashed the game (`BUG_PATTERNS.md`, section 2). This phase replaces those fields with `RiString`
(`reimagined/text/ristring.h`), a growable UTF-8 string, one group of fields per pull request. Every converted
field has a **text probe** that the bot and the `text` smoke mode run, so a field that cuts text again fails CI.

## RiString

```cpp
#include "reimagined/text/ristring.h"

RiString name;                         // was: char name [SIZE_PERSON_NAME];
name = newname;                        // was: UplinkStrncpy ( name, newname, sizeof ( name ) );
strcmp ( name, "PLAYER" );             // reads like the old array (converts to const char *)
printf ( "%s", name.c_str () );        // never pass the object itself through "..."
SaveDynamicString ( name, file );      // same bytes on disk as before, no length limit
LoadDynamicStringPtr ( name, file );   // (LoadDynamicStringStatic with any maxsize also works)
```

- It converts to `const char *` only. Code that wrote into the old array (`strcpy`, `UplinkStrncpy`, `sprintf`,
  `name [0] = 0`) no longer compiles, so every write is changed on purpose to `name = ...`.
- A function that receives the field must take `const char *`. Make the parameter const (mark it
  `// ReImagined: const`); do not cast the const away.
- `sizeof ( name )` is now the size of the object, not of the text. `tools/dev/check-text-fields.sh` finds it.
- Saves: the field is written with the same length-prefixed format as before, so no new save block is needed.
  Old saves are not kept compatible (a fresh game is started after the rebuild), so the old fixed-size branches
  (`SAV58` and earlier) can be removed when a field is converted.

## Checks

| Check | What it catches | Where it runs |
|---|---|---|
| GCC without `-fpermissive` for all game sources | an RiString (const) passed to a `char *` parameter; MSVC rejects it too | every build |
| `tools/dev/check-varargs.sh` | an RiString or `std::string` passed through `printf`-style `...` (clang `-Wnon-pod-varargs`); it found two real ones in `MenuScreenOption::Print` | CI Linux job |
| `tools/dev/check-text-fields.sh` | `sizeof` of an RiString field | CI Checks |
| text probes (`text roundtrip`, smoke mode `text`, core API test, Godot `test_desktop.gd`) | a converted field that cuts or changes long UTF-8 through its own Save/Load | CI Linux job, Godot job, Windows smoke |
| cut counter (`text cuts`) | every place that still cut text (`UplinkStrncpy`, `UplinkTextFits`), with file, line, length and room | bot, logged by the `text` smoke mode |

## Adding a probe

Each group of converted fields registers probes in `reimagined/text/probes_<group>.cpp`:

```cpp
std::string Probe_RatingOwner ( const std::string &text )
{
    Rating a, b;
    a.SetOwner ( text.c_str () );
    if ( !RiTextSaveLoad ( a, b ) ) return "";
    return b.owner.str ();
}
RI_REGISTER_TEXT_PROBE ( "rating.owner", Probe_RatingOwner );
```

The probe text is 640 bytes (419 characters) of 2-, 3- and 4-byte UTF-8 ending in `END` (`text sample`).

## Bot

| Command | Effect |
|---|---|
| `text probes` | every registered probe, then `probes=<n>` |
| `text roundtrip [name]` | runs the probes: `probe\|<name>\|ok or CHANGED\|got=<bytes>\|want=<bytes>`, then `probes=<n> ok=<k>` |
| `text cuts [reset]` | `cuts=<n> sites=<m>`, then `site\|<file>:<line>\|<longest>\|<room>\|<count>\|cut or check` |
| `text sample` | the probe text (front ends check that it decodes as UTF-8) |

Scenario: `tools\bot\scenarios\text.ps1`.

## Progress

| Group | Fields | PR |
|---|---|---|
| infrastructure, people (part) | `Rating::owner`, `Connection::owner` | #11 |
| people | `Person` name/localhost/remotehost/phonenumber, `Agent::handle`, `Message` to/from, `AccessLog` fromip/fromname, `BankAccount` name/password, `GameObituary::name`, scheduler events (seize gateway, attempt mission, shot by feds, arrest names; bank robbery IPs and account numbers), plot generator names and IPs, `DemoPlotGenerator::arcmissiontarget` (not saved, no probe) | | strings PR 2 |
| companies and missions | `Company` name/boss/administrator, `Mission` employer/contact/description/completionA-E, `News` headline/data1/data2, `Sale::title`, `SharesViewScreenInterface::companyname` (+ mission description/completion builders in the generators now `std::string`) | | strings PR 2 |
| computers and screens | `Computer` name/companyname/ip, `VLocation` ip/computer, `ComputerScreen` maintitle/subtitle/computer, `PasswordScreen::password`, `Data::title`, `Gateway::modemtype` (now a length-prefixed string on disk), `GatewayDef` name/description/filename/thumbnail, tool targets (`LanScan`, `SecurityBypass`, `ProxyDisable`, `FirewallDisable` ip, `VoiceAnalyser` personname/personip, `LanInterface::ip`); 15 probes. `AccessLog` and `BankAccount` go with the people group. Calls into still non-const `Person`/`BankAccount`/`TaskManager::RunSoftware` use `RiTextCopy` (`reimagined/text/ritextcopy.h`), `LogBank::TraceLog` a marked `const_cast`: drop them when those take `const char *` | | strings PR 2 |
| interface | `Options` themeName/themeAuthor/themeTitle/themeDescription, `Option::name` (a name that fits keeps the old 64-byte slot in the options file; a longer one writes a marker slot plus a length-prefixed string), `OptionChange::name`, `GraphicOptionsInterface`/`GenericOptionsInterface::optionTYPE`, `RemoteInterface::security_name`, `ScrollBox::name` (scroll callbacks take `const char *`), `LanInterfaceHighlight::text`, `ConsoleScreenInterface::currentdir`, `ClientStatusInterface` hardware/hudupgrades/connection/ratings/criminal/financial, `ClientConnection` convictions/ip, smoke test `WorldFacts` handle/date; 1 probe (`option.name`; the rest are not saved, or `RemoteInterface::Load` builds the live remote screen). `App` paths and build constants stay fixed buffers (filled by OS calls) | | strings PR 2 |

When every group is done, the `text` smoke mode will also require `text cuts` to stay at 0 in a world made with
the `qps` pseudo-locale (+30% length).
